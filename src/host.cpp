// CanvasAPI host. Keeps HUD parts of different mods, and the game's own pop-ups, apart.
// layout.hpp decides, capture.hpp handles mods that do not ask, ui.hpp sees the game's interface.
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <vise.h>
#include "layout.hpp"
#include "canvasapi.h"
#include "version.h"
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace {
using namespace std;
using namespace ss;
namespace fs = filesystem;
constexpr const char *Version = CANVASAPI_VERSION_TEXT;
vise_host_api_v1 api{};
vise_str_view_t view(const char *s) { return {s, strlen(s)}; }
vise_str_view_t view(const string &s) { return {s.data(), s.size()}; }
double seconds() {
  static LARGE_INTEGER f = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f;
  }();
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return double(t.QuadPart) / f.QuadPart;
}
double clockNow() { return seconds(); }
double now = 0; // of the frame or call being handled, under the lock
string lower(string s) {
  for (auto &c : s)
    if (c >= 'A' && c <= 'Z')
      c += 32;
  return s;
}
int said = 0;
void say(const string &s) {
  if (api.log && said++ < 400)
    api.log(api.ctx, VISE_LOG_INFO, view("CanvasAPI: " + s));
}
fs::path pathOf(HMODULE m) {
  wchar_t p[1024];
  DWORD n = GetModuleFileNameW(m, p, 1024);
  return wstring(p, n);
}

recursive_mutex gate; // everything below
Layout layout;
bool popups = true, updates = true, toasts = true, scripts = false, caught = false, stopped = false;
int menuKey = 122;
uint64_t gameBase = 0;
#include "capture.hpp"
FARPROC(WINAPI *realProc)(HMODULE, LPCSTR) = GetProcAddress;
#include "ui.hpp"
ui::Finder finder;

// ---- settings ------------------------------------------------------------------
fs::path ini;
double saveAt = 0;
void saveIn(double wait) { // never later than already planned, or a stream of new things would put it off for good
  const double at = clockNow() + wait;
  if (!saveAt || at < saveAt)
    saveAt = at;
}
void changed() { layout.dirty = true, saveIn(.5); }
// Whether this element belongs to a mod the player ignores. One known only from the settings has no file yet, but
// the key of a recognised one starts with it.
bool ignores(const Element &e) {
  if (capture::ignored.empty())
    return false;
  return capture::ignored.count(e.file.empty() ? lower(e.key.substr(0, e.key.rfind('@'))) : e.file) != 0;
}
string cell(string s) {
  for (auto &c : s)
    if (uint8_t(c) < 32 || c == '|' || c == ';' || c == '"' || c == '\\')
      c = ' ';
  return s.substr(0, 90);
}
void save() {
  saveAt = 0;
  ostringstream o;
  o << "[General]\n; Opens the CanvasAPI menu: a Windows key code, 122 is F11\nMenuKey = " << menuKey
    << "\n; 0 move things only when they overlap / 1 always line them up\nLineUp = " << int(layout.mode)
    << "\n; 1 what stays on the screen is closest to the edge, messages after it / 0 the other way "
       "round\nPersistentFirst = "
    << int(layout.persistentFirst) << "\n; 1 make way for what the game shows\nPopups = " << int(popups)
    << "\n; 1 also arrange mods that do not use CanvasAPI\nCapture = " << int(capture::on)
    << "\n; 1 ask GitHub at the start whether there are new versions\nUpdates = " << int(updates)
    << "\n; 1 show ready-made messages of mods / 0 only keep them in the history\nToasts = " << int(toasts)
    << "\n; Space between things, and to the screen's edge when lined up. Pixels at 1080 lines\nGap = " << layout.gap
    << "\nMargin = " << layout.margin
    << "\n\n[Ignored]\n; files of mods that are not moved, and that nothing makes way for\n";
  for (auto &f : capture::ignored)
    o << f << "\n";
  o << "\n[Elements]\n; key | name | place in the order, -1 none | corner, -1 automatic | 0 arrange 1 leave alone 2 "
       "hide 3 moved | how far right | and down | the part that moves, of a recognised mod\n";
  int n = 0;
  for (auto &e : layout.all) {
    bool chosen = e->corner != Auto || e->manage != Arrange || (e->rank >= 0 && !e->toast);
    if ((chosen || (!e->toast && e->source != Captured)) && n++ < 300)
      o << e->key << " | " << cell(e->label) << " | " << e->rank << " | " << e->corner << " | " << e->manage;
    else
      continue;
    if (e->manage == ByHand) {
      o << " | " << e->putX << " | " << e->putY;
      for (float v : {e->home.x, e->home.y, e->home.w, e->home.h})
        o << " | " << v;
    }
    o << "\n";
  }
  auto tmp = ini;
  tmp += L".tmp";
  {
    ofstream f(tmp, ios::binary | ios::trunc);
    f << o.str();
    if (!f.good())
      return;
  }
  if (!MoveFileExW(tmp.c_str(), ini.c_str(), MOVEFILE_REPLACE_EXISTING))
    say("cannot save CanvasAPI.ini");
}
void load() {
  ifstream f(ini, ios::binary);
  if (!f)
    return save();
  bool elements = false, ignored = false;
  auto trim = [](string s) {
    while (!s.empty() && isspace(uint8_t(s.back())))
      s.pop_back();
    while (!s.empty() && isspace(uint8_t(s[0])))
      s.erase(0, 1);
    return s;
  };
  for (string row; getline(f, row);) {
    row = trim(row);
    if (row.empty() || row[0] == ';')
      continue;
    if (row[0] == '[' && row.back() == ']') { // an element's key may start with [ too
      elements = row == "[Elements]", ignored = row == "[Ignored]";
      continue;
    }
    if (ignored) {
      if (capture::ignored.size() < 300)
        capture::ignored.insert(lower(row));
      continue;
    }
    if (elements) {
      vector<string> c;
      stringstream in(row);
      for (string s; getline(in, s, '|');)
        c.push_back(trim(s));
      const bool put = c.size() == 11;
      if ((c.size() != 5 && !put) || c[0].empty() || layout.all.size() >= 300)
        continue;
      auto &e = layout.get(c[0]);
      e.label = c[1];
      e.rank = clamp(atoi(c[2].c_str()), -1, 9999);
      e.corner = clamp(atoi(c[3].c_str()), -1, Corners - 1);
      e.manage = clamp(atoi(c[4].c_str()), 0, put ? 3 : 2);
      if (put) {
        float v[6];
        for (int i = 0; i < 6; i++)
          v[i] = float(atof(c[5 + i].c_str()));
        if (!isfinite(v[0]) || !isfinite(v[1]) || fabs(v[0]) > 1e4 || fabs(v[1]) > 1e4)
          e.manage = Arrange;
        else
          e.putX = v[0], e.putY = v[1];
        if (const Rect home{v[2], v[3], v[4], v[5]}; home.ok()) {
          e.home = home;
          e.source = Captured;
          e.file = lower(e.key.substr(0, e.key.rfind('@')));
        }
      }
      e.ignored = ignores(e);
      continue;
    }
    auto eq = row.find('=');
    if (eq == string::npos)
      continue;
    string k = trim(row.substr(0, eq));
    double v = atof(row.c_str() + eq + 1);
    if (!isfinite(v))
      continue;
    if (k == "MenuKey")
      menuKey = clamp(int(v), 1, 254);
    else if (k == "LineUp")
      layout.mode = v ? AlwaysLineUp : WhenOverlapping;
    else if (k == "PersistentFirst")
      layout.persistentFirst = v != 0;
    else if (k == "Popups")
      popups = v != 0;
    else if (k == "Capture")
      capture::on = v != 0;
    else if (k == "Updates")
      updates = v != 0;
    else if (k == "Toasts")
      toasts = v != 0;
    else if (k == "Gap")
      layout.gap = float(clamp(v, 0., 100.));
    else if (k == "Margin")
      layout.margin = float(clamp(v, 0., 200.));
  }
}

// ---- scripts, over VISE's events ---------------------------------------------------
// In:  <script file>;p|key|x|y|w|h|toast|priority|max_w|max_h|label;h|key;a|key;hello
// Out: <W>|<H>;key|dx|dy|shown;...
map<Element *, uint32_t> sent;
double told = -9;
// The text is made under the lock and sent after it: delivering an event enters the script
// runtime, which may itself be drawing and waiting for the lock.
string answer(bool anyway) {
  if (layout.W <= 0)
    return {};
  string s;
  char row[160];
  for (auto &p : layout.all) {
    auto &e = *p;
    if (e.source != Script || !e.on || e.fresh)
      continue;
    auto &v = sent[&e];
    if (v == e.version)
      continue;
    v = e.version;
    snprintf(row, sizeof row, "|%.1f|%.1f|%d", e.dx, e.dy, int(e.shown));
    s += ";" + e.key + row;
  }
  if (s.empty() && !anyway && now - told < 1)
    return {};
  told = now;
  snprintf(row, sizeof row, "\"%.0f|%.0f", layout.W, layout.H);
  s = row + s + "\"";
  return s;
}
void tell(const string &s) {
  if (!s.empty() && s.size() <= VISE_EVENT_MAX_PAYLOAD_BYTES)
    api.emit_event(api.ctx, view("canvasapi.v1.out"), view(s), 0);
}
string handle(vise_str_view_t p);
void VISE_CALL hear(void *, vise_str_view_t, vise_str_view_t p) { tell(handle(p)); }
string handle(vise_str_view_t p) {
  lock_guard<recursive_mutex> lock(gate);
  now = clockNow();
  if (stopped || p.len < 2 || p.data[0] != '"')
    return {};
  string_view all(p.data + 1, p.len - 2);
  auto part = [](string_view &s, char by) {
    auto at = s.find(by);
    auto a = s.substr(0, at);
    s = at == string_view::npos ? string_view{} : s.substr(at + 1);
    return a;
  };
  auto num = [](string_view s) { return float(atof(string(s).c_str())); };
  string file(part(all, ';'));
  bool hello = false;
  while (!all.empty()) {
    auto row = part(all, ';');
    auto op = part(row, '|');
    if (op == "hello") {
      hello = true;
      continue;
    }
    string key(part(row, '|').substr(0, 90));
    if (key.empty())
      continue;
    if (op == "p") {
      capture::claim(file);
      if (layout.all.size() >= 600 && !layout.find(key))
        continue;
      auto &e = layout.get(key);
      Rect r{num(part(row, '|')), num(part(row, '|')), num(part(row, '|')), num(part(row, '|'))};
      e.source = Script;
      e.file = lower(file);
      e.ignored = ignores(e);
      e.toast = part(row, '|') == "1";
      e.priority = int(num(part(row, '|')));
      e.maxW = num(part(row, '|')), e.maxH = num(part(row, '|'));
      if (!row.empty())
        e.label = cell(string(row));
      sent.erase(&e);        // always answered: after a reload the script starts knowing nothing
      if (!e.on && !e.toast) // messages are not remembered
        saveIn(5);
      layout.ask(e, r, now);
    } else if (auto e = layout.find(key); e && e->source == Script) {
      if (op == "h")
        layout.hide(*e, now);
      else if (op == "a") // still there, also after a pause so long that it was given up
        layout.ask(*e, e->want, now);
    }
  }
  layout.run(now);
  return answer(hello);
}

// ---- plugins, by direct call ----------------------------------------------------
struct Opened {
  string key, label, file;
  Element *e; // null once forgotten, as old messages are
};
vector<Opened> opened; // by the number the plugin has
map<string, int32_t> numbers;
// A key as it can be saved. One that has to be changed for that gets a number, to stay apart from others.
string usable(const string &key) {
  string s = cell(key);
  if (s != key || isspace(uint8_t(s[0])) || isspace(uint8_t(s.back()))) {
    uint32_t sum = 5381;
    for (uint8_t c : key)
      sum = sum * 33 + c;
    s = "_" + s.substr(0, 70) + "_" + to_string(sum);
  }
  return s;
}
Element &element(Opened &o) {
  if (!o.e) {
    o.e = &layout.get(o.key);
    o.e->source = Plugin;
    o.e->file = o.file;
    o.e->ignored = ignores(*o.e);
    if (!o.label.empty())
      o.e->label = o.label;
  }
  return *o.e;
}
void forget(Element *e) {
  for (auto &o : opened)
    if (o.e == e)
      o.e = nullptr;
}
int32_t __cdecl open(const char *key, const char *label, const void *module) {
  if (!key || !*key)
    return -1;
  lock_guard<recursive_mutex> lock(gate);
  Opened o{usable(key), label && *label ? cell(label) : ""};
  HMODULE m = nullptr;
  auto inside = [&](const void *p) {
    return p &&
           GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              (LPCWSTR)p, &m);
  };
  if (inside(module) || inside(_ReturnAddress())) { // the second when a mod keeps its Spot in allocated memory
    o.file = lower(pathOf(m).filename().u8string());
    capture::claim(o.file);
  }
  const auto [at, added] = numbers.emplace(o.key, int32_t(opened.size()));
  if (added)
    opened.push_back(o);
  else // the same key again: the last one counts
    o.e = nullptr, opened[at->second] = o;
  element(opened[at->second]);
  saveIn(5);
  return at->second;
}
void __cdecl place(int32_t id, float x, float y, float w, float h, const canvasapi_options *o, float out[3]) {
  out[0] = out[1] = 0, out[2] = 1;
  lock_guard<recursive_mutex> lock(gate);
  if (stopped || id < 0 || size_t(id) >= opened.size())
    return;
  auto &e = element(opened[id]);
  now = clockNow();
  if (o && o->size >= sizeof(canvasapi_options))
    e.toast = o->toast != 0, e.priority = o->priority, e.maxW = o->max_w, e.maxH = o->max_h;
  layout.ask(e, {x, y, w, h}, now);
  if (layout.dirty)
    layout.run(now);
  if (!e.on || e.fresh)
    return;
  auto s = Layout::at(e, now);
  out[0] = s.dx, out[1] = s.dy, out[2] = s.alpha;
}
void __cdecl hide(int32_t id) {
  lock_guard<recursive_mutex> lock(gate);
  if (id >= 0 && size_t(id) < opened.size())
    layout.hide(element(opened[id]), clockNow());
}
void fill(canvasapi_element &o, const Element &e, double t) {
  o = {};
  strncpy_s(o.key, e.key.c_str(), _TRUNCATE);
  strncpy_s(o.label, e.label.c_str(), _TRUNCATE);
  o.source = e.source, o.toast = e.toast, o.corner = e.corner, o.manage = e.manage, o.on = e.on, o.shown = e.shown;
  const auto s = Layout::at(e, t);
  o.x = e.held.x + s.dx, o.y = e.held.y + s.dy, o.w = e.held.w, o.h = e.held.h;
}
int32_t __cdecl list(canvasapi_element *out, int32_t room) {
  lock_guard<recursive_mutex> lock(gate);
  int32_t n = 0;
  double t = clockNow();
  for (auto e : layout.ordered()) {
    if (n >= room || e->ignored || (e->toast && !e->on))
      continue;
    fill(out[n++], *e, t);
  }
  return n;
}
// Everything that can be moved by hand: elements, and whatever else is drawn. Those have a passing name, "#" and a
// number.
int32_t __cdecl things(canvasapi_element *out, int32_t room) {
  lock_guard<recursive_mutex> lock(gate);
  now = capture::watched = clockNow();
  int32_t n = 0;
  for (auto &e : layout.all)
    if (n < room && e->on && !e->toast && !e->ignored && (e->source != Captured || e->manage == ByHand))
      fill(out[n++], *e, now);
  vector<const capture::Track *> rest;
  for (auto &t : capture::tracks)
    if (capture::movable(t))
      rest.push_back(&t);
  sort(rest.begin(), rest.end(), [](auto *a, auto *b) { return a->id < b->id; });
  for (auto *t : rest) {
    if (n >= room)
      break;
    auto &o = out[n++];
    o = {};
    strncpy_s(o.key, ("#" + to_string(t->id)).c_str(), _TRUNCATE);
    strncpy_s(o.label, t->owner->name.substr(0, t->owner->name.rfind('.')).c_str(), _TRUNCATE);
    o.source = Captured, o.corner = -1, o.on = o.shown = 1;
    o.x = t->box.x + t->at.dx, o.y = t->box.y + t->at.dy, o.w = t->box.w, o.h = t->box.h;
  }
  return n;
}
// Moves one of them, by pixels at 1080 lines. The key changes when the passing name becomes a lasting one.
void __cdecl nudge(char key[96], float dx, float dy) {
  lock_guard<recursive_mutex> lock(gate);
  if (layout.W <= 0 || !isfinite(dx + dy))
    return;
  now = clockNow();
  const float u = layout.unit();
  auto *e = layout.find(key);
  if (!e) {
    auto *t = capture::track(key);
    if (!t || t->claims || t->owner->ignored)
      return;
    e = &capture::pick(*t);
    strncpy_s(key, 96, e->key.c_str(), _TRUNCATE);
  } else if (e->manage != ByHand) {
    if (!e->on || e->toast || e->source == Captured)
      return;
    const auto s = Layout::at(*e, now);
    e->putX = s.alpha > 0 ? s.dx / u : 0, e->putY = s.alpha > 0 ? s.dy / u : 0;
    e->manage = ByHand;
  }
  // Not off the screen. What the mod itself has partly outside may stay so.
  auto inside = [](float put, float by, float at, float size, float end) {
    const float low = min(put, -at), high = max(put, end - at - size);
    return clamp(put + by, low, max(low, high));
  };
  e->putX = inside(e->putX, dx, e->held.x / u, e->held.w / u, layout.W / u);
  e->putY = inside(e->putY, dy, e->held.y / u, e->held.h / u, layout.H / u);
  changed();
}
void __cdecl move(const char *key, int32_t by) {
  lock_guard<recursive_mutex> lock(gate);
  if (auto e = layout.find(key))
    layout.move(*e, by), changed();
}
void __cdecl set_(const char *key, int32_t corner, int32_t manage) {
  lock_guard<recursive_mutex> lock(gate);
  if (auto e = layout.find(key)) {
    e->corner = clamp(corner, -1, Corners - 1);
    const bool was = e->manage == ByHand;
    e->manage = clamp(manage, 0, was ? 3 : 2);
    if (was && e->manage != ByHand && e->source == Captured)
      e->on = false; // to be recognised anew, if it is of the kind that is arranged
    capture::findPlaced();
    changed();
  }
}
float __cdecl option(const char *name, float v, int32_t write) {
  lock_guard<recursive_mutex> lock(gate);
  string n = name;
  if (write) {
    if (n == "LineUp")
      layout.mode = v ? AlwaysLineUp : WhenOverlapping;
    if (n == "PersistentFirst")
      layout.persistentFirst = v != 0;
    if (n == "Popups")
      popups = v != 0;
    if (n == "Capture")
      capture::on = v != 0;
    if (n == "Updates")
      updates = v != 0;
    if (n == "Toasts")
      toasts = v != 0;
    if (n == "Gap")
      layout.gap = clamp(v, 0.f, 100.f);
    if (n == "Margin")
      layout.margin = clamp(v, 0.f, 200.f);
    changed();
  }
  return n == "LineUp"            ? float(layout.mode)
         : n == "PersistentFirst" ? layout.persistentFirst
         : n == "Popups"          ? popups
         : n == "Capture"         ? capture::on
         : n == "Updates"         ? updates
         : n == "Toasts"          ? toasts
         : n == "Gap"             ? layout.gap
         : n == "Margin"          ? layout.margin
         : n == "MenuKey"         ? menuKey
         : n == "Moved"
             ? int(count_if(layout.all.begin(), layout.all.end(), [](auto &e) { return e->manage == ByHand; }))
         : n == "Ignored" ? int(capture::ignored.size())
                          : 0;
}
#include "mods.hpp"
const canvasapi_api_v1 table{
    sizeof(canvasapi_api_v1), 1, open, place, hide, list, move, set_, option, mods::list, mods::ignore, things, nudge};

// ---- every frame, every tick --------------------------------------------------------
struct Cost { // development builds only: logged now and then, so the price is known from real play
  double sum = 0, most = 0;
  int n = 0;
  void add(double t) { sum += t, most = max(most, t), n++; }
  string text() const {
    char b[64];
    snprintf(b, 64, "%.1f us, at most %.0f", n ? sum / n * 1e6 : 0, most * 1e6);
    return b;
  }
} frameCost, tickCost, scanCost;
void VISE_CALL onHud(void *, const vise_draw_api_v1 *d) {
  const double t0 = Dev ? seconds() : 0;
  lock_guard<recursive_mutex> lock(gate);
  if (stopped)
    return;
  now = clockNow();
  layout.screen(d->viewport_width, d->viewport_height);
  capture::frame();
  layout.pass(now);
  layout.run(now);
  capture::settle();
  capture::enter(d);
  if constexpr (Dev)
    frameCost.add(seconds() - t0);
}
// Development builds: a line for everything that moves, and why.
map<Element *, uint32_t> logged;
void logMoves() {
  for (auto &p : layout.all)
    if (auto &e = *p; e.on && !e.fresh && !e.toast && said < 300 && logged[&e] != e.version) {
      logged[&e] = e.version;
      char b[200];
      snprintf(b, sizeof b, " %.0f %.0f size %.0f %.0f %s by %.0f %.0f", e.held.x, e.held.y, e.held.w, e.held.h,
               e.shown ? "moved" : "hidden,", e.dx, e.dy);
      string why;
      if (auto o = layout.obstacleOver(e.held)) {
        char c[100];
        snprintf(c, sizeof c, ", in its way %.0f %.0f size %.0f %.0f", o->x, o->y, o->w, o->h);
        why = c;
      }
      if (e.dx || e.dy)
        for (size_t i = 0; i < min<size_t>(layout.obstacleCount(), 8); ++i) {
          const Rect &r = layout.obstacle(i);
          char c[60];
          snprintf(c, sizeof c, "%s%.0f %.0f %.0fx%.0f", i ? ", " : "; all: ", r.x, r.y, r.w, r.h);
          why += c;
        }
      say(e.key + b + why);
    }
}
void logCost() {
  static double last = now;
  if (now - last <= 60)
    return;
  last = now;
  say("cost per frame " + frameCost.text() + "; per tick " + tickCost.text() + "; per look at the game " +
      scanCost.text() + ", " + to_string(finder.reader.reads) + " reads for " + to_string(finder.reader.places) +
      " elements");
  frameCost = tickCost = scanCost = {};
}
// Development builds: every ten seconds, does the quick look miss anything a full one sees?
void checkLook() {
  static double last = now;
  static int looks = 0, wrong = 0;
  if (!gameBase || now - last < 10)
    return;
  last = now;
  static vector<ui::Item> full;
  ui::Reader().showing(gameBase, full);
  set<uint64_t> a, b;
  for (auto &i : finder.items)
    a.insert(i.at);
  for (auto &i : full)
    b.insert(i.at);
  int missed = 0, extra = 0;
  for (auto i : b)
    missed += !a.count(i);
  for (auto i : a)
    extra += !b.count(i);
  looks++, wrong += missed || extra;
  if (missed || extra || looks % 6 == 0)
    say("full look: " + to_string(b.size()) + " showing, " + to_string(missed) + " missed, " + to_string(extra) +
        " too many; differed " + to_string(wrong) + " of " + to_string(looks) + " times");
}
string everyTick() {
  const double t0 = Dev ? seconds() : 0;
  lock_guard<recursive_mutex> lock(gate);
  if (stopped)
    return {};
  now = clockNow();
  bool any = false;
  for (auto &p : layout.all) {
    auto &e = *p;
    if (!e.on)
      continue;
    any = true;
    if (e.source == Plugin && now - e.seen > .25 || e.source == Script && now - e.seen > 3)
      layout.hide(e, now);
  }
  static double scanned = -9;
  if (any && popups && layout.W > 0 && now - scanned >= .05) {
    scanned = now;
    static vector<Obstacle> found;
    const double t = Dev ? seconds() : 0;
    int was = ui::ready;
    found.clear();
    if (gameBase)
      finder.find(gameBase, layout.W, layout.H, now, found);
    if (was < 0 && gameBase)
      say(ui::ready ? "sees the game's interface" : "this game build is not known, so pop-ups are not seen");
    layout.obstacles(found, now);
    if constexpr (Dev) {
      scanCost.add(seconds() - t);
      checkLook();
    }
  }
  layout.pass(now);
  layout.run(now);
  string out = answer(false);
  if constexpr (Dev)
    logMoves();
  // Messages often have a new key each: forget old ones.
  for (size_t i = 0; i < layout.all.size();) {
    auto &e = *layout.all[i];
    if (e.toast && !e.on && e.source != Captured && now - e.seen > 10 && e.corner == Auto && e.manage == Arrange) {
      logged.erase(&e), sent.erase(&e), forget(&e);
      layout.all.erase(layout.all.begin() + i);
    } else
      i++;
  }
  if (saveAt && now >= saveAt)
    save();
  if constexpr (Dev) {
    tickCost.add(seconds() - t0);
    logCost();
  }
  return out;
}
void VISE_CALL onTick(void *, double) { tell(everyTick()); }

// ---- standing in for one lookup, to see scripts draw --------------------------------
FARPROC WINAPI procWrap(HMODULE m, LPCSTR name) {
  auto p = realProc(m, name);
  if (p && uintptr_t(name) > 0xffff && !strcmp(name, "vise_luau_set_ui_bridge")) {
    capture::setBridge = (capture::SetBridge)p;
    return (FARPROC)capture::bridgeWrap;
  }
  return p;
}
bool swapImport(HMODULE module, const char *name, void *to, void **original) {
  auto b = (unsigned char *)module;
  auto nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
  auto &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if (!dir.VirtualAddress)
    return false;
  for (auto d = (IMAGE_IMPORT_DESCRIPTOR *)(b + dir.VirtualAddress); d->Name; d++) {
    if (!d->OriginalFirstThunk)
      continue;
    auto names = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk);
    auto calls = (void **)(b + d->FirstThunk);
    for (; names->u1.AddressOfData; names++, calls++) {
      if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) ||
          strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + names->u1.AddressOfData))->Name, name))
        continue;
      DWORD old;
      if (!VirtualProtect(calls, sizeof *calls, PAGE_READWRITE, &old))
        return false;
      *original = *calls;
      InterlockedExchangePointer(calls, to);
      VirtualProtect(calls, sizeof *calls, old, &old);
      return true;
    }
  }
  return false;
}
// Plugins already there when this one starts: their drawing goes past us.
string loadedEarlier() {
  string names;
  error_code bad;
  for (fs::directory_iterator it(ini.parent_path(), bad), end; !bad && it != end; it.increment(bad)) {
    const auto file = it->path().filename();
    if (lower(file.extension().u8string()) != ".asi")
      continue;
    HMODULE m = GetModuleHandleW(file.c_str());
    if (m && m != (HMODULE)&__ImageBase && realProc(m, "vise_plugin_init"))
      names += (names.empty() ? "" : ", ") + file.u8string();
  }
  return names;
}
vise_handle_t hHud{}, hTick{}, hEvent{};
} // namespace

extern "C" __declspec(dllexport) const canvasapi_api_v1 *__cdecl canvasapi_table(uint32_t version) {
  return version == 1 ? &table : nullptr;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, void *) {
  if (why == DLL_PROCESS_ATTACH)
    DisableThreadLibraryCalls(self);
  return TRUE;
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
  if (!info || !host || host->abi_major != 1 || host->abi_minor < 6 ||
      host->size < offsetof(vise_host_api_v1, unregister_hud) + sizeof(void *))
    return VISE_ERR_ABI_MISMATCH;
  memcpy(&api, host, min<size_t>(sizeof api, host->size));
  *info = {sizeof(*info), 1, 6, view("CanvasAPI host"), view(Version), view("CanvasAPI")};
  if (!api.register_hud || !api.register_tick || !api.subscribe_event || !api.emit_event)
    return VISE_ERR_NOT_SUPPORTED;
  HMODULE pinned; // our functions stay in VISE's tables and in other mods
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&__ImageBase,
                     &pinned);
  try {
    ini = pathOf((HMODULE)&__ImageBase).parent_path() / L"CanvasAPI.ini";
    load();
    capture::findPlaced();
  } catch (...) {
    return VISE_ERR_INTERNAL;
  }
  vise_target_image_info_v1 image{sizeof image};
  if (api.target_image && api.target_image(api.ctx, &image) == VISE_OK &&
      string(image.build.data, image.build.len) == "1.0.2.1")
    gameBase = image.base_address;
  if (api.register_hud(api.ctx, onHud, nullptr, &hHud) || api.register_tick(api.ctx, onTick, nullptr, &hTick) ||
      api.subscribe_event(api.ctx, view("canvasapi.v1.in"), hear, nullptr, &hEvent))
    return VISE_ERR_UNAVAILABLE;
  if (auto core = GetModuleHandleW(L"vise_core.dll"))
    caught = swapImport(core, "GetProcAddress", (void *)procWrap, (void **)&realProc);
  try {
    if (auto early = loadedEarlier(); !early.empty())
      say("loaded after " + early + ", so what they draw cannot be captured; keep the file name !!!CanvasAPI.asi");
  } catch (...) { // a file name that is not valid text: only the note is lost
  }
  say(string("ready ") + Version + (caught ? "" : "; scripts cannot be captured on this VISE version"));
  return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *) {
  {
    lock_guard<recursive_mutex> lock(gate);
    if (saveAt)
      save();
    stopped = true;
    capture::on = false;
  }
  if (vise_handle_valid(hEvent))
    api.unsubscribe_event(api.ctx, hEvent);
  if (vise_handle_valid(hTick))
    api.unregister_tick(api.ctx, hTick);
  if (vise_handle_valid(hHud))
    api.unregister_hud(api.ctx, hHud);
}
