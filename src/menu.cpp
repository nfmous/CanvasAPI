// CanvasAPI menu: the order, corner and handling of everything on the screen.
// A plugin of its own, so that a menu hub lists it like any other mod with a menu.
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <vise.h>
#include "canvasapi.h"
#include "version.h"
#include <intrin.h>
namespace {
using namespace std;
vise_host_api_v1 api{};
vise_str_view_t view(const char *s) { return {s, strlen(s)}; }
#include "toasts.hpp"
#include "updates.hpp"
mutex gate;
vector<uint32_t> pressed;
bool open = false;
int row = 0, top = 0;
enum Screen { Main, History, Mods, Things } page = Main;
int pastTop = 0;
uint64_t pastAt = 0; // the message chosen in it, 0 for the newest
string follow;       // stay on this element while it moves
vector<canvasapi_mod> mods;
int modRow = 0, modTop = 0;
uint64_t modsLooked = 0;
vector<canvasapi_element> things; // that can be moved by hand
string thing;                     // the chosen one
int thingTop = 0;
bool moving = false;
uint32_t held = 0;      // arrows, or the D-pad, that are down: up, down, left, right, and 16 for fast
uint64_t heldSince = 0; // to tell a tap from holding
int tapX = 0, tapY = 0;
vector<canvasapi_element> found(256);
int n = 0;
constexpr const char *corners[] = {"Automatic",   "Top left", "Top",         "Top right",
                                   "Bottom left", "Bottom",   "Bottom right"};
constexpr const char *manage[] = {"Arrange", "Leave alone", "Hide", "Moved"};
enum Kind { Choice, Checkbox, Number, Page };
struct Option {
  const char *name, *label, *about;
  Kind kind;
  float most, step; // of a number
};
constexpr const char *stacking[] = {"When overlapping", "Always line up"};
constexpr Option options[] = {
    {"LineUp", "Stack", "Only when something would overlap, or always in neat columns.", Choice},
    {"PersistentFirst", "Persistent on top",
     "What stays keeps the edge, top or bottom; messages come after it. Off: messages first.", Checkbox},
    {"Popups", "Make way for the game", "Notices and prompts push mods aside.", Checkbox},
    {"Capture", "Arrange other mods too",
     "Also moves small, steady parts of other mods, and clears the way for open menus.", Checkbox},
    {"Gap", "Space between", "Pixels at 1080 lines.", Number, 40, 2},
    {"Margin", "Distance from the edge", "Used when always lining up.", Number, 100, 4},
    {"Updates", "Check for updates", "Asks GitHub once at the start, for CanvasAPI and for mods that ask through it.",
     Checkbox},
    {"Toasts", "Messages through CanvasAPI", "Ready-made messages of mods. Off: they are only kept in the history.",
     Checkbox},
    {"Move", "Move things", "Enter: put anything that a mod draws where you want it.", Page},
    {"Mods", "Mods", "Enter: every mod that is loaded, and which ones to ignore.", Page},
    {"History", "Message history", "Enter: what mods said since the game started.", Page},
};
constexpr int Fixed = int(size(options));

void refresh() {
  auto *a = canvasapi::api();
  n = a ? a->list(found.data(), int(found.size())) : 0;
  // Our own messages have a setting instead: their keys belong to no mod.
  n = int(remove_if(found.begin(), found.begin() + n, [](auto &e) { return !strncmp(e.key, "canvasapi_toast_", 16); }) -
          found.begin());
  if (!follow.empty())
    for (int i = 0; i < n; i++)
      if (follow == found[i].key)
        row = Fixed + i;
  row = clamp(row, 0, Fixed + n - 1);
}
void pressReading(uint32_t vk) {
  if (vk == VK_ESCAPE || vk == VK_BACK || vk == VK_LEFT) {
    page = Main;
    return;
  }
  const int by = vk == VK_UP ? -1 : vk == VK_DOWN ? 1 : vk == VK_PRIOR ? -10 : vk == VK_NEXT ? 10 : 0;
  const auto past = toasts::history();
  if (!by || past.empty())
    return;
  int at = 0;
  for (size_t i = 0; i < past.size(); i++)
    if (past[i].number == pastAt)
      at = int(i);
  at = clamp(at + by, 0, int(past.size()) - 1);
  pastAt = at ? past[at].number : 0;
}
// The mods, in an order that stays the same while the list is open. Looking for them takes a moment, so not every
// frame.
void lookAtMods(bool anew) {
  auto *a = canvasapi::api();
  if (!a || a->size < sizeof(canvasapi_api_v1)) { // the other file is an older one
    mods.clear();
    return;
  }
  const uint64_t t = GetTickCount64();
  const bool look = anew || t - modsLooked > 5000;
  if (look)
    modsLooked = t;
  const string at = !anew && modRow < int(mods.size()) ? mods[modRow].file : "";
  mods.resize(500);
  mods.resize(a->mods(mods.data(), int(mods.size()), look));
  sort(mods.begin(), mods.end(), [](auto &a, auto &b) {
    const int by = _stricmp(a.file, b.file);
    return (a.kind == 2) != (b.kind == 2) ? b.kind == 2 : by ? by < 0 : a.kind < b.kind;
  });
  for (size_t i = 0; i < mods.size() && !at.empty(); i++)
    if (at == mods[i].file)
      modRow = int(i);
  modRow = clamp(modRow, 0, max(0, int(mods.size()) - 1));
}
void pressMods(uint32_t vk) {
  if (vk == VK_ESCAPE || vk == VK_BACK) {
    page = Main;
    return;
  }
  if (mods.empty())
    return;
  const int count = int(mods.size());
  if (vk == VK_UP || vk == VK_DOWN)
    modRow = (modRow + (vk == VK_UP ? -1 : 1) + count) % count;
  else if (vk == VK_PRIOR || vk == VK_NEXT)
    modRow = clamp(modRow + (vk == VK_PRIOR ? -10 : 10), 0, count - 1);
  else if (vk == VK_RETURN || vk == VK_LEFT || vk == VK_RIGHT) {
    canvasapi::api()->ignore(mods[modRow].file, !mods[modRow].ignored);
    lookAtMods(false);
  }
}
bool lookAtThings() {
  auto *a = canvasapi::api();
  if (!a || a->size < sizeof(canvasapi_api_v1)) {
    things.clear();
    return false;
  }
  things.resize(300);
  things.resize(a->things(things.data(), int(things.size())));
  return true;
}
int thingRow() {
  for (size_t i = 0; i < things.size(); i++)
    if (thing == things[i].key)
      return int(i);
  return -1;
}
void stopMoving() { moving = false, held = 0, tapX = tapY = 0; }
void pressThings(uint32_t vk) {
  if (moving) { // the arrows are handled every frame
    if (vk == VK_RETURN || vk == VK_ESCAPE || vk == VK_BACK)
      stopMoving();
    return;
  }
  if (vk == VK_ESCAPE || vk == VK_BACK) {
    page = Main;
    return;
  }
  if (!lookAtThings() || things.empty())
    return;
  const int count = int(things.size()), at = thingRow();
  if (vk == VK_UP || vk == VK_DOWN)
    thing = things[at < 0 ? 0 : (at + (vk == VK_UP ? -1 : 1) + count) % count].key;
  else if (at >= 0 && vk == VK_RETURN)
    stopMoving(), moving = true;
  else if (at >= 0 && (vk == VK_DELETE || vk == VK_LEFT) && things[at].manage == 3)
    canvasapi::api()->set(things[at].key, things[at].corner, 0);
}
// One pixel for a tap. Held, it goes on, faster with Shift.
void moveThing() {
  static uint64_t was = 0;
  const uint64_t t = GetTickCount64();
  const float dt = min<uint64_t>(t - was, 100) / 1000.f;
  was = t;
  float x, y;
  {
    lock_guard<mutex> lock(gate);
    x = float(tapX), y = float(tapY);
    tapX = tapY = 0;
    if (held & 15 && t - heldSince > 250) {
      const float way = dt * (held & 16 ? 1200 : 300);
      x += way * (int(held >> 3 & 1) - int(held >> 2 & 1)), y += way * (int(held >> 1 & 1) - int(held & 1));
    }
  }
  if (!x && !y)
    return;
  char key[96];
  strncpy_s(key, thing.c_str(), _TRUNCATE);
  canvasapi::api()->nudge(key, x, y);
  thing = key;
}
void press(uint32_t vk, bool shift) {
  if (page == History)
    return pressReading(vk);
  if (page == Mods)
    return pressMods(vk);
  if (page == Things)
    return pressThings(vk);
  auto *a = canvasapi::api();
  if (!a)
    return;
  if (vk == VK_ESCAPE || vk == VK_BACK) {
    open = false;
    return;
  }
  if (vk == VK_UP || vk == VK_DOWN) {
    int by = vk == VK_UP ? -1 : 1;
    if (shift && row >= Fixed) {
      follow = found[row - Fixed].key;
      a->move(follow.c_str(), by);
    } else {
      follow.clear();
      row = (row + by + Fixed + n) % (Fixed + n);
      if (row >= Fixed)
        follow = found[row - Fixed].key;
    }
  }
  int by = vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : 0;
  if (row < Fixed) {
    auto &o = options[row];
    float v = a->option(o.name, 0, 0);
    if (vk == VK_RETURN)
      by = 1;
    if (o.kind == Page) {
      if (by > 0 && !strcmp(o.name, "Mods"))
        page = Mods, modRow = modTop = 0, lookAtMods(true);
      else if (by > 0 && !strcmp(o.name, "Move"))
        page = Things, thing.clear(), thingTop = 0, stopMoving();
      else if (by > 0)
        page = History, pastAt = 0, pastTop = 0;
    } else if (by) {
      if (o.kind == Number)
        v = clamp(v + by * o.step, 0.f, o.most);
      else
        v = v ? 0.f : 1.f;
      a->option(o.name, v, 1);
    }
  } else if (auto &e = found[row - Fixed]; by)
    a->set(e.key, (e.corner + 1 + by + 7) % 7 - 1, e.manage);
  else if (vk == VK_RETURN)
    a->set(e.key, e.corner, e.manage == 3 ? 0 : (e.manage + 1) % 3);
  refresh();
}
// Under the lock. A key that was not down yet counts as a tap.
void hold(uint32_t now, bool fast) {
  now &= 15;
  const uint32_t fresh = now & ~held;
  if (fresh)
    heldSince = GetTickCount64();
  tapX += int(fresh >> 3 & 1) - int(fresh >> 2 & 1), tapY += int(fresh >> 1 & 1) - int(fresh & 1);
  held = now | (fast ? 16 : 0);
}
void VISE_CALL onKey(void *, uint32_t vk, int32_t down, uint32_t mods) {
  auto *a = canvasapi::api();
  if (!a)
    return;
  lock_guard<mutex> lock(gate);
  if (moving) {
    const uint32_t bit = vk == VK_UP ? 1 : vk == VK_DOWN ? 2 : vk == VK_LEFT ? 4 : vk == VK_RIGHT ? 8 : 0;
    hold(down ? held | bit : held & ~bit, mods & VISE_KEY_MOD_SHIFT);
    if (bit)
      return;
  }
  if (!down)
    return;
  if (vk == uint32_t(a->option("MenuKey", 0, 0)))
    pressed.push_back(0);
  else if (open)
    pressed.push_back(vk | (mods & VISE_KEY_MOD_SHIFT ? 0x10000 : 0));
}
// The controller, when another mod reports it: the held buttons as bits.
void VISE_CALL onPad(void *, vise_str_view_t, vise_str_view_t p) {
  static uint32_t was = ~0u;
  uint32_t bits = uint32_t(atof(string(p.data, p.len).c_str())), fresh = bits & ~was;
  was = bits;
  lock_guard<mutex> lock(gate);
  if (!open)
    return;
  const bool shift = bits & (1 << 8 | 1 << 9); // LB or RB held
  if (moving) {
    hold(bits, shift);
    fresh &= ~15u;
  }
  constexpr uint32_t keys[] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_ESCAPE};
  for (int i = 0; i < 6; i++)
    if (fresh >> i & 1)
      pressed.push_back(keys[i] | (shift ? 0x10000 : 0));
}
struct Pen {
  const vise_draw_api_v1 *d;
  float u, x, y;
  void rect(float X, float Y, float w, float h, float r, float g, float b, float a, float q = 0) {
    d->draw_rect(d->ctx, x + X * u, y + Y * u, w * u, h * u, r, g, b, a, q * u);
  }
  void line(float X, float Y, float X2, float Y2) {
    d->draw_line(d->ctx, x + X * u, y + Y * u, x + X2 * u, y + Y2 * u, 1, 1, 1, 1, 2.5f * u);
  }
  void checkbox(float X, float Y, bool on) {
    rect(X, Y, 20, 20, .55f, .6f, .75f, 1, 5);
    if (on) {
      rect(X + 1, Y + 1, 18, 18, .25f, .45f, .95f, 1, 4);
      line(X + 5, Y + 10, X + 9, Y + 14);
      line(X + 9, Y + 14, X + 15, Y + 6);
    } else
      rect(X + 2, Y + 2, 16, 16, .07f, .08f, .11f, 1, 3);
  }
  float text(float X, float Y, const char *s, float size, float bright = 1, int align = 0, bool bold = false) {
    float w = 0, h = 0;
    d->measure_text_px(d->ctx, view(s), size * u, bold, &w, &h);
    d->draw_text_px(d->ctx, x + X * u, y + Y * u, view(s), size * u, bold, .92f * bright, .93f * bright, .97f * bright,
                    1, align);
    return w / u;
  }
};
void drawHistory(const vise_draw_api_v1 *d) {
  constexpr float W = 720, line = 38, size = 17;
  constexpr int room = 14;
  constexpr int32_t plain = VISE_TEXT_WEIGHT_REGULAR;
  const float u = min(d->viewport_height / 1080, d->viewport_width / (W + 40)), H = 72 + room * line + 226;
  const auto past = toasts::history();
  const int count = int(past.size());
  int at = 0;
  for (int i = 0; i < count; i++)
    if (past[i].number == pastAt)
      at = i;
  pastTop = clamp(clamp(pastTop, at - room + 1, at), 0, max(0, count - room));
  Pen p{d, u, (d->viewport_width - W * u) / 2, (d->viewport_height - H * u) / 2};
  p.rect(0, 0, W, H, .07f, .08f, .11f, .96f, 16);
  p.text(28, 20, "Message history", 28, 1, 0, true);
  if (count) {
    char b[32];
    snprintf(b, sizeof b, "%d of %d", at + 1, count);
    p.text(W - 28, 30, b, 15, .55f, 2);
  } else
    p.text(28, 78, "Nothing yet", 19, .6f);
  float y = 72;
  for (int i = pastTop; i < min(count, pastTop + room); i++, y += line) {
    auto &m = past[i];
    if (i == at)
      p.rect(12, y, W - 24, line - 4, .23f, .27f, .42f, 1, 9);
    string said = m.title.empty() ? m.text : m.text.empty() ? m.title : m.title + "  -  " + m.text;
    replace(said.begin(), said.end(), '\n', ' ');
    p.text(28, y + 7, m.time.c_str(), size, .55f);
    p.text(84, y + 7, toasts::shorten(d, m.mod, size * u, plain, 150 * u).c_str(), size, .75f);
    p.text(246, y + 7, toasts::shorten(d, said, size * u, plain, (W - 28 - 246) * u).c_str(), size);
  }
  y = 72 + room * line + 10;
  p.rect(28, y - 4, W - 56, 1, .3f, .33f, .42f, 1);
  if (count) { // the chosen one in full
    y += 6;
    auto &m = past[at];
    for (auto &s : toasts::wrap(d, m.title, 18 * u, VISE_TEXT_WEIGHT_SEMIBOLD, (W - 56) * u, 2))
      p.text(28, y, s.c_str(), 18, 1, 0, true), y += 25;
    for (auto &s : toasts::wrap(d, m.text, 16 * u, plain, (W - 56) * u, 5))
      p.text(28, y, s.c_str(), 16, .8f), y += 22;
  }
  p.text(28, H - 32, "Up / Down: choose.  Page Up / Down: faster.  Esc: back.", 16, .5f);
}
void drawMods(const vise_draw_api_v1 *d) {
  constexpr float W = 720, line = 38;
  constexpr int room = 18;
  const float u = min(d->viewport_height / 1080, d->viewport_width / (W + 40)), H = 72 + room * line + 92;
  lookAtMods(false);
  const int count = int(mods.size());
  modTop = clamp(clamp(modTop, modRow - room + 1, modRow), 0, max(0, count - room));
  Pen p{d, u, (d->viewport_width - W * u) / 2, (d->viewport_height - H * u) / 2};
  p.rect(0, 0, W, H, .07f, .08f, .11f, .96f, 16);
  p.text(28, 20, "Mods", 28, 1, 0, true);
  if (count) {
    char b[32];
    snprintf(b, sizeof b, "%d of %d", modRow + 1, count);
    p.text(W - 28, 30, b, 15, .55f, 2);
  } else
    p.text(28, 78, "Nothing found", 19, .6f);
  float y = 72;
  for (int i = modTop; i < min(count, modTop + room); i++, y += line) {
    auto &m = mods[i];
    const bool me = i == modRow;
    if (me)
      p.rect(12, y, W - 24, line - 4, .23f, .27f, .42f, 1, 9);
    const char *state = m.state == CANVASAPI_MOD_ABSENT   ? "not loaded"
                        : m.state == CANVASAPI_MOD_ASKS   ? "asks for its place"
                        : m.state == CANVASAPI_MOD_DRAWS  ? "found on the screen"
                        : m.state == CANVASAPI_MOD_UNSEEN ? "draws its own way"
                                                          : "nothing seen yet";
    const char *does = m.ignored ? "Ignore" : m.state == CANVASAPI_MOD_UNSEEN ? "Never moved" : "Arrange";
    const float w = p.text(28, y + 6, toasts::shorten(d, m.file, 19 * u, VISE_TEXT_WEIGHT_REGULAR, 370 * u).c_str(), 19,
                           m.ignored ? .55f : 1.f);
    p.text(28 + w + 12, y + 8, state, 15, .55f);
    p.text(W - 28, y + 6, does, 19, me ? 1.f : .8f, 2);
  }
  p.text(28, H - 58, "Ignore: it stays where it draws, and nothing makes way for it.", 16, .7f);
  p.text(28, H - 32, "Up / Down: choose.  Enter: ignore or arrange.  Esc: back.", 16, .5f);
}
void drawThings(const vise_draw_api_v1 *d) {
  constexpr float W = 720, line = 38;
  constexpr int room = 14;
  const float u = min(d->viewport_height / 1080, d->viewport_width / (W + 40)), H = 72 + room * line + 92;
  if (moving && !canvasapi::api())
    stopMoving();
  if (moving)
    moveThing();
  lookAtThings();
  int at = thingRow();
  if (at < 0) {
    stopMoving(); // it is no longer drawn
    if (!things.empty())
      thing = things[at = 0].key;
  }
  auto outline = [&](const canvasapi_element &e, bool me) {
    d->draw_rect_outline(d->ctx, e.x - 3, e.y - 3, e.w + 6, e.h + 6, me ? 1.f : .5f, me ? .75f : .6f, me ? .2f : .9f,
                         me ? 1.f : .5f, 6 * u, me ? 3 * u : 1.5f * u);
  };
  if (moving) { // only a line of help, on the other half of the screen
    auto &e = things[at];
    outline(e, true);
    constexpr float w = 620, h = 74;
    const bool above = e.y + e.h / 2 > d->viewport_height / 2;
    Pen p{d, u, (d->viewport_width - w * u) / 2, above ? 60 * u : d->viewport_height - (60 + h) * u};
    p.rect(0, 0, w, h, .07f, .08f, .11f, .96f, 12);
    char b[160];
    snprintf(b, sizeof b, "%.40s   %.0f, %.0f", e.label, e.x, e.y);
    p.text(w / 2, 12, b, 19, 1, 1);
    p.text(w / 2, 44, "Arrows: move.  With Shift: faster.  Enter: done.", 16, .6f, 1);
    return;
  }
  for (auto &e : things)
    outline(e, false);
  const int count = int(things.size());
  thingTop = clamp(clamp(thingTop, at - room + 1, max(at, 0)), 0, max(0, count - room));
  Pen p{d, u, (d->viewport_width - W * u) / 2, (d->viewport_height - H * u) / 2};
  p.rect(0, 0, W, H, .07f, .08f, .11f, .96f, 16);
  p.text(28, 20, "Move things", 28, 1, 0, true);
  if (!count)
    p.text(28, 78, "No mod draws anything that can be moved right now", 19, .6f);
  float y = 72;
  for (int i = thingTop; i < min(count, thingTop + room); i++, y += line) {
    auto &e = things[i];
    const bool me = i == at;
    if (me)
      p.rect(12, y, W - 24, line - 4, .23f, .27f, .42f, 1, 9);
    const float w =
        p.text(28, y + 6, toasts::shorten(d, e.label, 19 * u, VISE_TEXT_WEIGHT_REGULAR, 380 * u).c_str(), 19);
    if (e.manage == 3)
      p.text(28 + w + 12, y + 8, "moved", 15, .55f);
    char b[64];
    snprintf(b, sizeof b, "%.0f, %.0f   size %.0f x %.0f", e.x, e.y, e.w, e.h);
    p.text(W - 28, y + 8, b, 16, me ? .9f : .6f, 2);
  }
  if (at >= 0)
    outline(things[at], true); // also over this list
  p.text(28, H - 58, "What you move stays there, and other mods make way for it.", 16, .7f);
  p.text(28, H - 32, "Up / Down: choose.  Enter: move.  Left: put it back.  Esc: back.", 16, .5f);
}
void VISE_CALL onHud(void *, const vise_draw_api_v1 *d) {
  {
    static vector<uint32_t> now;
    {
      lock_guard<mutex> lock(gate);
      now.swap(pressed);
      pressed.clear();
    }
    for (auto k : now)
      if (!k)
        open = !open, page = Main, stopMoving(), refresh();
      else if (open)
        press(k & 0xffff, k >> 16);
    now.clear();
  }
  if (d->size < offsetof(vise_draw_api_v1, measure_text_px) + sizeof(void *))
    return;
  updates::show();
  toasts::draw(d);
  if (!open)
    return;
  if (page == History)
    return drawHistory(d);
  if (page == Mods)
    return drawMods(d);
  if (page == Things)
    return drawThings(d);
  refresh();
  auto *a = canvasapi::api();
  if (!a)
    return;
  const float W = 720, line = 38, u = min(d->viewport_height / 1080, d->viewport_width / (W + 40));
  const int room = 10, shown = min(n, room);
  if (row >= Fixed)
    top = clamp(top, row - Fixed - room + 1, row - Fixed);
  top = clamp(top, 0, max(0, n - room));
  const float H = 84 + Fixed * line + 44 + max(shown, 1) * line + 78;
  // What is on the screen, so that a row can be matched with what it moves.
  for (int i = 0; i < n; i++) {
    auto &e = found[i];
    if (!e.on || !e.shown || e.manage == 2)
      continue;
    bool me = row == Fixed + i;
    d->draw_rect_outline(d->ctx, e.x - 3, e.y - 3, e.w + 6, e.h + 6, me ? 1.f : .5f, me ? .75f : .6f, me ? .2f : .9f,
                         me ? 1.f : .5f, 6 * u, me ? 3 * u : 1.5f * u);
  }
  Pen p{d, u, (d->viewport_width - W * u) / 2, (d->viewport_height - H * u) / 2};
  p.rect(0, 0, W, H, .07f, .08f, .11f, .96f, 16);
  p.text(28, 20, "CanvasAPI", 28, 1, 0, true);
  float y = 72;
  char b[64];
  for (int i = 0; i < Fixed; i++, y += line) {
    auto &o = options[i];
    if (row == i)
      p.rect(12, y, W - 24, line - 4, .23f, .27f, .42f, 1, 9);
    float v = a->option(o.name, 0, 0);
    p.text(28, y + 6, o.label, 19);
    if (o.kind == Checkbox) {
      p.checkbox(W - 48, y + 7, v != 0);
      continue;
    }
    if (o.kind == Page && !strcmp(o.name, "Move"))
      snprintf(b, sizeof b, "%d moved", int(a->option("Moved", 0, 0)));
    else if (o.kind == Page && !strcmp(o.name, "Mods"))
      snprintf(b, sizeof b, "%d ignored", int(a->option("Ignored", 0, 0)));
    else if (o.kind == Page)
      snprintf(b, sizeof b, "%d", int(toasts::remembered()));
    else
      snprintf(b, sizeof b, "%.0f px", v);
    p.text(W - 28, y + 6, o.kind == Choice ? stacking[v != 0] : b, 19, row == i ? 1.f : .8f, 2);
  }
  p.text(28, y + 14, "On the screen, closest to the edge first", 17, .65f);
  y += 44;
  if (!n)
    p.text(28, y + 6, "Nothing yet", 19, .6f);
  for (int i = top; i < top + shown; i++, y += line) {
    auto &e = found[i];
    bool me = row == Fixed + i;
    if (me)
      p.rect(12, y, W - 24, line - 4, .23f, .27f, .42f, 1, 9);
    string name = e.label;
    if (name.size() > 34)
      name = name.substr(0, 33) + "...";
    float w = p.text(28, y + 6, name.c_str(), 19, e.on ? 1.f : .55f);
    const char *state = !e.on                       ? "not showing"
                        : !e.shown && e.manage != 2 ? "no room"
                        : e.source == 2             ? "found"
                        : e.toast                   ? "message"
                                                    : "";
    p.text(28 + w + 12, y + 8, state, 15, .55f);
    p.text(W - 170, y + 6, corners[e.corner + 1], 19, me ? 1.f : .8f, 2);
    p.text(W - 28, y + 6, manage[e.manage], 19, me ? 1.f : .8f, 2);
  }
  if (n > room) {
    snprintf(b, sizeof b, "%d to %d of %d", top + 1, top + shown, n);
    p.text(W - 28, y + 2, b, 15, .55f, 2);
  }
  const char *help = row < Fixed
                         ? options[row].about
                         : "Left / Right: corner.  Enter: arrange, leave alone or hide.  Shift + Up / Down: order.";
  p.text(28, H - 58, help, 16, .7f);
  p.text(28, H - 32, "Esc: close.  Controller: D-pad, A, B, and LB or RB held for the order.", 16, .5f);
}
// From scripts: "name|version|address".
void VISE_CALL onUpdate(void *, vise_str_view_t, vise_str_view_t p) {
  if (p.len < 2 || p.data[0] != '"')
    return;
  const string s(p.data + 1, p.len - 2);
  const size_t a = s.find('|'), b = a == string::npos ? a : s.find('|', a + 1);
  if (b != string::npos)
    updates::ask(s.substr(0, a).c_str(), s.substr(a + 1, b - a - 1).c_str(), s.substr(b + 1).c_str());
}
void VISE_CALL onTick(void *, double) {
  toasts::ticked = GetTickCount64();
  updates::tick([](const string &s) {
    if (api.log)
      api.log(api.ctx, VISE_LOG_INFO, view(("CanvasAPI: " + s).c_str()));
  });
  if (!open)
    return;
  // Keys and controller are for the menu, so ask the input hook, if there is one, to keep them from the game.
  if (auto hook = GetModuleHandleW(L"ViceHook.dll"))
    if (auto block = (void(__cdecl *)(unsigned))GetProcAddress(hook, "blockGameInput"))
      block(1 | 2);
}
vise_handle_t hKey{}, hHud{}, hTick{}, hPad{}, hOldPad{}, hUpdate{}, hToast{};
} // namespace
// The whole of CanvasAPI in one call, for mods that want no header. It is here and not in
// the host because this file's name has no "!!!" in it and will not change.
// x and y go in as wanted and come out as given. Returns alpha: 0 means there is no room.
extern "C" __declspec(dllexport) float __cdecl canvasapi_place(const char *key, float *x, float *y, float w, float h,
                                                               int message) {
  auto *a = canvasapi::api();
  if (!a || !key || !*key || !x || !y)
    return 1;
  static mutex lock;
  static map<string, int32_t, less<>> ids;
  int32_t id;
  {
    lock_guard<mutex> l(lock);
    auto known = ids.find(string_view(key));
    if (known == ids.end())
      known = ids.emplace(key, a->open(key, nullptr, _ReturnAddress())).first;
    id = known->second;
  }
  canvasapi_options o{sizeof o};
  o.toast = message != 0;
  float out[3] = {0, 0, 1};
  a->place(id, *x, *y, w, h, &o, out);
  *x += out[0], *y += out[1];
  return out[2];
}
// Shows a notice when this project has a newer release than version, once per start. For any mod, from any
// thread; calling it every frame is fine. url is the project's address, https://github.com/owner/project.
extern "C" __declspec(dllexport) void __cdecl canvasapi_update(const char *name, const char *version, const char *url) {
  updates::ask(name, version, url);
}
// Shows a ready-made message and keeps it in the history. For any mod, from any thread, once for each message.
// title or text may be empty. seconds: 0 for as long as it takes to read, below 0 only for the history.
extern "C" __declspec(dllexport) void __cdecl canvasapi_toast(const char *mod, const char *title, const char *text,
                                                              float seconds) {
  toasts::add(mod, title, text, seconds);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
  if (!host || !info || host->abi_major != 1 ||
      host->size < offsetof(vise_host_api_v1, unregister_key) + sizeof(void *))
    return VISE_ERR_ABI_MISMATCH;
  memcpy(&api, host, min<size_t>(sizeof api, host->size));
  *info = {sizeof *info, 1, 6, view("CanvasAPI"), view(CANVASAPI_VERSION_TEXT), view("CanvasAPI")};
  if (!api.register_key || !api.register_hud || api.register_key(api.ctx, onKey, nullptr, &hKey) ||
      api.register_hud(api.ctx, onHud, nullptr, &hHud) || api.register_tick(api.ctx, onTick, nullptr, &hTick))
    return VISE_ERR_UNAVAILABLE;
  api.subscribe_event(api.ctx, view("onebind.v1.pad"), onPad, nullptr, &hPad);
  api.subscribe_event(api.ctx, view("modhub.v1.pad"), onPad, nullptr, &hOldPad); // its name before
  api.subscribe_event(api.ctx, view("canvasapi.v1.update"), onUpdate, nullptr, &hUpdate);
  api.subscribe_event(api.ctx, view("canvasapi.v1.toast"), toasts::onEvent, nullptr, &hToast);
  updates::ask("CanvasAPI", CANVASAPI_VERSION, CANVASAPI_HOME);
  return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *) {
  open = false;
  updates::stopping = true;
  for (auto h : {hPad, hOldPad, hUpdate, hToast})
    if (vise_handle_valid(h))
      api.unsubscribe_event(api.ctx, h);
  if (vise_handle_valid(hTick))
    api.unregister_tick(api.ctx, hTick);
  if (vise_handle_valid(hHud))
    api.unregister_hud(api.ctx, hHud);
  if (vise_handle_valid(hKey))
    api.unregister_key(api.ctx, hKey);
}
