// Mods that never heard of CanvasAPI: sees what each draws on VISE's overlay and
// shifts small, steady HUD parts. Included once by host.cpp. Overlay thread only.
//
// Nothing in VISE is patched. VISE builds a table of drawing functions every frame and
// passes the same one to every plugin; this plugin is called first and puts its own
// functions in. Scripts get theirs once, through vise_luau_set_ui_bridge.
#pragma once
#include "bridge.h"
#include <intrin.h>
namespace capture {
// Files that draw for others or only for themselves, never moved.
constexpr const char *InputHook = "vicehook.dll";
bool menuHub(const string &file) {
  return file == "!!onebind.asi" || file == "!modhub.asi";
} // its name now, and before
struct Owner {
  string name;
  bool skip = false;    // draws its own menus, or asks for places itself
  bool drew = false;    // seen drawing
  bool ignored = false; // the player wants nothing to do with it: not moved, not kept clear of
  bool ours = false;    // CanvasAPI itself
  bool shifted = false; // some part of it is moved right now
  double big = -9;      // last time it drew something large, such as a menu
  Rect bigBox;
  vector<Element *> placed; // parts of it that the player moved
};
struct Piece {
  Owner *owner;
  Rect r;
};
struct Track {
  Owner *owner;
  Rect box;
  double born, seen, steady;
  Element *e = nullptr;
  Spot at{0, 0, 1};
  uint32_t id = 0;
  bool claims = false; // asked for its place, or not to be touched
};
vector<unique_ptr<Owner>> owners;
vector<Piece> pieces;
vector<Track> tracks;
vector<Piece> sheets; // large solid backgrounds, such as those of settings menus, on the frames that are looked at
bool on = true, sampling = false;
double watched = -9; // last time the menu wanted to know everything that is drawn
bool watching() { return now - watched < 1; }
uint32_t frames = 0;
DWORD thread = 0;
set<string> claimed; // files that ask for places themselves
set<string> ignored; // files the player chose to ignore, in lower case

// What the player moved stays moved from its very first frame: by the part of the screen, not by being recognised.
void findPlaced(Owner &o) {
  o.placed.clear();
  for (auto &e : layout.all)
    if (e->source == Captured && e->manage == ByHand && e->home.ok() && e->file == lower(o.name))
      o.placed.push_back(e.get());
  if (!o.placed.empty() && !o.skip && !o.ignored)
    o.shifted = true; // from this very call on
}
bool anyPlaced = false; // also of mods that have not drawn yet
void findPlaced() {
  anyPlaced = any_of(layout.all.begin(), layout.all.end(),
                     [](auto &e) { return e->source == Captured && e->manage == ByHand && e->home.ok(); });
  for (auto &o : owners)
    findPlaced(*o);
}
Owner *owner(const string &name) {
  lock_guard<recursive_mutex> lock(gate);
  for (auto &o : owners)
    if (o->name == name)
      return o.get();
  owners.push_back(make_unique<Owner>());
  auto *o = owners.back().get();
  o->name = name;
  const string n = lower(name);
  o->ours = n.find("canvasapi") != string::npos;
  o->ignored = ignored.count(n);
  o->skip = o->ours || n.empty() || n.rfind("vise", 0) == 0 || n == InputHook || menuHub(n) || claimed.count(n);
  findPlaced(*o);
  return o;
}
void claim(const string &file) {
  if (file.empty() || !claimed.insert(lower(file)).second)
    return;
  for (auto &o : owners)
    if (lower(o->name) == lower(file))
      o->skip = true;
}

// ---- who is drawing ------------------------------------------------------------
Owner *ofModule(void *code) {
  static vector<pair<pair<uintptr_t, uintptr_t>, Owner *>> known;
  auto a = uintptr_t(code);
  for (auto &k : known)
    if (a >= k.first.first && a < k.first.second)
      return k.second;
  HMODULE m = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          (LPCWSTR)code, &m))
    return nullptr;
  auto nt = (IMAGE_NT_HEADERS *)((char *)m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
  auto *o = owner(pathOf(m).filename().u8string());
  known.push_back({{uintptr_t(m), uintptr_t(m) + nt->OptionalHeader.SizeOfImage}, o});
  return o;
}
Owner *hub = nullptr;
// A menu hub passes other plugins' text on, so for its calls the caller is one further up.
__declspec(noinline) Owner *ofPlugin(void *caller) {
  auto *o = ofModule(caller);
  if (!o || !o->skip)
    return o;
  if (!hub && menuHub(lower(o->name)))
    hub = o;
  if (o != hub)
    return o;
  void *up[10];
  int n = RtlCaptureStackBackTrace(1, 10, up, nullptr);
  bool past = false;
  for (int i = 0; i < n; i++) {
    auto *u = ofModule(up[i]);
    if (u == hub)
      past = true;
    else if (past)
      return u && !u->skip ? u : hub;
  }
  return hub;
}
// VISE does not say which script draws. Its loop over the scripts keeps a pointer to the
// current one on the stack, next to the script's file name. That place is found once and
// then read again on every call; anything unexpected means "some script".
struct Name {
  char text[260];
};
bool fileAt(uint64_t p, Name &out) {
  __try {
    if (p < 0x10000 || p & 7 || p >> 47)
      return false;
    uint64_t size = *(uint64_t *)(p + 16), room = *(uint64_t *)(p + 24);
    if (size < 6 || size > 250 || room < size || room > 4096)
      return false;
    const char *s = room > 15 ? *(const char **)p : (const char *)p;
    if (memcmp(s + size - 5, ".luau", 5))
      return false;
    memcpy(out.text, s, size);
    out.text[size] = 0;
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}
uint64_t peek(const uint64_t *p) {
  __try {
    return *p;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return 0;
  }
}
Owner *ofScript(void *stack) {
  static const uint64_t *slot = nullptr;
  static vector<pair<uint64_t, Owner *>> known;
  static double checked = -9, failed = -9;
  if (now - checked > 1) // files can be renamed or removed
    known.clear(), checked = now;
  if (slot && slot > stack) {
    uint64_t v = peek(slot);
    for (auto &k : known)
      if (k.first == v)
        return k.second;
  }
  static Owner *some = owner("Lua scripts");
  if (!slot && now - failed < 1)
    return some;
  auto name = [](const Name &n) {
    string s = n.text;
    return s.substr(s.find_last_of("/\\") + 1);
  };
  Name n;
  if (slot && slot > stack) {
    uint64_t v = peek(slot);
    if (fileAt(v + 0x20, n) || fileAt(v, n)) {
      known.push_back({v, owner(name(n))});
      return known.back().second;
    }
  }
  slot = nullptr;
  ULONG_PTR lo, hi;
  GetCurrentThreadStackLimits(&lo, &hi);
  auto *end = min((const uint64_t *)hi, (const uint64_t *)stack + 2048);
  for (auto *p = (const uint64_t *)stack; p < end; p++)
    if (fileAt(peek(p) + 0x20, n) || fileAt(peek(p), n))
      slot = p; // the outermost one is the loop's own
  if (!slot) {
    failed = now;
    return some;
  }
  uint64_t v = peek(slot);
  if (!(fileAt(v + 0x20, n) || fileAt(v, n)))
    return some;
  known.push_back({v, owner(name(n))});
  return known.back().second;
}

// ---- every drawing call --------------------------------------------------------
bool shifting = false; // something is moved right now
// Most frames there is nothing to look at and nothing to move: then every call just passes.
bool busy() { return sampling || shifting; }
bool active() { return busy() && thread == GetCurrentThreadId(); }
float U() { return layout.unit(); }
// Covers most of the screen, as a tint does.
bool wide(float w, float h) { return w > layout.W * .6f && h > layout.H * .6f; }
Rect homeOf(const Element &e) { return {e.home.x * U(), e.home.y * U(), e.home.w * U(), e.home.h * U()}; }
bool holds(const Rect &r, float x, float y) {
  const float d = 12 * U();
  return x >= r.x - d && x <= r.r() + d && y >= r.y - d && y <= r.b() + d;
}
// Which moved part this belongs to. None while the mod has a menu open over that part.
Element *placedAt(const Owner &o, float x, float y) {
  for (auto *e : o.placed) {
    const Rect r = homeOf(*e);
    if (!holds(r, x, y))
      continue;
    const bool little = r.w <= layout.W * .3f && r.h <= layout.H * .3f;
    return little && now - o.big < .5 && o.bigBox.hits(r) ? nullptr : e;
  }
  return nullptr;
}
// How far to shift what this mod draws at x, y.
Spot shift(Owner *o, float x, float y) {
  if (!o || !o->shifted)
    return {0, 0, 1};
  if (auto *e = placedAt(*o, x, y))
    return {e->putX * U(), e->putY * U(), 1};
  for (auto &t : tracks)
    if (t.owner == o && t.e && x >= t.box.x - 26 * U() && x <= t.box.r() + 26 * U() && y >= t.box.y - 26 * U() &&
        y <= t.box.b() + 26 * U())
      return t.at;
  return {0, 0, 1};
}
// Remembers what is drawn, on the frames that are looked at.
void saw(Owner *o, float x, float y, float w, float h, float a) {
  if (!sampling || !o)
    return;
  o->drew = true;
  if (o->skip || o->ignored || a < .02f || pieces.size() > 6000)
    return;
  if (w < 0)
    x += w, w = -w;
  if (h < 0)
    y += h, h = -h;
  Rect r{x, y, max(w, 1.f), max(h, 1.f)};
  if (!r.ok() || !r.hits({0, 0, layout.W, layout.H}))
    return;
  if (wide(w, h))
    return;
  pieces.push_back({o, r});
}

vise_draw_api_v1 real{}; // of this frame
vise_luau_ui_bridge_v1 lua{};
// Who called the drawing function this stands in. Macros, because it must be read in that function itself.
#define CALLING_PLUGIN (active() ? ofPlugin(_ReturnAddress()) : nullptr)
#define CALLING_SCRIPT (active() ? ofScript(_AddressOfReturnAddress()) : nullptr)
// How far to shift something with a size. What covers most of the screen stays.
Spot shiftBox(Owner *o, float x, float y, float w, float h) {
  return wide(w, h) ? Spot{0, 0, 1} : shift(o, x + w / 2, y + h / 2);
}
Spot box(Owner *o, float x, float y, float w, float h, float a) {
  saw(o, x, y, w, h, a);
  return shiftBox(o, x, y, w, h);
}
// The same for something filled, which may be the background of an open menu. That is never too small to
// be one, nor a tint or a bar across the screen. Whether it is an element's own background is seen later.
Spot filled(Owner *o, float x, float y, float w, float h, float a) {
  const float W = layout.W, H = layout.H;
  if (sampling && o && !o->ours && !o->ignored && a >= .5f && w * h > W * H * .05f && w < W * .9f && !wide(w, h) &&
      sheets.size() < 64)
    if (const Rect r{x, y, w, h}; r.ok() && r.hits({0, 0, W, H}))
      sheets.push_back({o, r});
  return box(o, x, y, w, h, a);
}

namespace plugin {
void VISE_CALL rect(void *c, float x, float y, float w, float h, float r, float g, float b, float a, float q) {
  Owner *const o = CALLING_PLUGIN;
  const Spot s = filled(o, x, y, w, h, a);
  real.draw_rect(c, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha, q);
}
void VISE_CALL outline(void *c, float x, float y, float w, float h, float r, float g, float b, float a, float q,
                       float t) {
  Owner *const o = CALLING_PLUGIN;
  const Spot s = box(o, x, y, w, h, a);
  real.draw_rect_outline(c, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha, q, t);
}
void VISE_CALL line(void *c, float x, float y, float X, float Y, float r, float g, float b, float a, float t) {
  Owner *const o = CALLING_PLUGIN;
  saw(o, x, y, X - x, Y - y, a);
  const Spot s = shift(o, (x + X) / 2, (y + Y) / 2);
  real.draw_line(c, x + s.dx, y + s.dy, X + s.dx, Y + s.dy, r, g, b, a * s.alpha, t);
}
void VISE_CALL text(void *c, float x, float y, vise_str_view_t t, float z, float r, float g, float b, float a,
                    int32_t al) {
  Owner *const o = CALLING_PLUGIN;
  if (sampling && o && !o->skip && !o->ignored && t.len && real.measure_text) {
    float w = 0, h = 0;
    real.measure_text(c, t, z, &w, &h);
    saw(o, x - w * al / 2, y, w, h, a);
  }
  const Spot s = shift(o, x, y);
  real.draw_text(c, x + s.dx, y + s.dy, t, z, r, g, b, a * s.alpha, al);
}
void VISE_CALL textPx(void *c, float x, float y, vise_str_view_t t, float z, int32_t k, float r, float g, float b,
                      float a, int32_t al) {
  Owner *const o = CALLING_PLUGIN;
  if (sampling && o && !o->skip && !o->ignored && t.len && real.measure_text_px) {
    float w = 0, h = 0;
    real.measure_text_px(c, t, z, k, &w, &h);
    saw(o, x - w * al / 2, y, w, h, a);
  }
  const Spot s = shift(o, x, y);
  real.draw_text_px(c, x + s.dx, y + s.dy, t, z, k, r, g, b, a * s.alpha, al);
}
void VISE_CALL gradient(void *c, float x, float y, float w, float h, float r, float g, float b, float a, float R,
                        float G, float B, float A, int32_t d) {
  Owner *const o = CALLING_PLUGIN;
  const Spot s = filled(o, x, y, w, h, max(a, A));
  real.draw_rect_gradient(c, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha, R, G, B, A * s.alpha, d);
}
void VISE_CALL clip(void *c, float x, float y, float w, float h) {
  Owner *const o = CALLING_PLUGIN;
  const Spot s = shiftBox(o, x, y, w, h);
  real.push_clip_rect(c, x + s.dx, y + s.dy, w, h);
}
int32_t VISE_CALL canvas(void *c, uint32_t id, float x, float y, float w, float h, float r, float g, float b, float a) {
  Owner *const o = CALLING_PLUGIN;
  const Spot s = box(o, x, y, w, h, a);
  return real.draw_canvas(c, id, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha);
}
} // namespace plugin
// Puts the functions above into this frame's table, for every plugin called after this one.
void enter(const vise_draw_api_v1 *d) {
  auto *t = const_cast<vise_draw_api_v1 *>(d);
  if (!busy() || t->draw_rect == plugin::rect || t->size < offsetof(vise_draw_api_v1, draw_text_px))
    return;
  real = {};
  memcpy(&real, t, min<size_t>(t->size, sizeof real));
  auto has = [&](size_t at) { return t->size >= at + sizeof(void *); };
#define SWAP(field, fn)                                                                                                \
  if (has(offsetof(vise_draw_api_v1, field)) && t->field)                                                              \
  t->field = plugin::fn
  SWAP(draw_rect, rect);
  SWAP(draw_rect_outline, outline);
  SWAP(draw_line, line);
  SWAP(draw_text, text);
  SWAP(draw_text_px, textPx);
  SWAP(draw_rect_gradient, gradient);
  SWAP(push_clip_rect, clip);
  SWAP(draw_canvas, canvas);
#undef SWAP
}

namespace script {
void VISE_CALL rect(void *c, float x, float y, float w, float h, float r, float g, float b, float a, float q) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = filled(o, x, y, w, h, a);
  lua.draw_rect(c, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha, q);
}
void VISE_CALL outline(void *c, float x, float y, float w, float h, float r, float g, float b, float a, float q,
                       float t) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = box(o, x, y, w, h, a);
  lua.draw_rect_outline(c, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha, q, t);
}
void VISE_CALL line(void *c, float x, float y, float X, float Y, float r, float g, float b, float a, float t) {
  Owner *const o = CALLING_SCRIPT;
  saw(o, x, y, X - x, Y - y, a);
  const Spot s = shift(o, (x + X) / 2, (y + Y) / 2);
  lua.draw_line(c, x + s.dx, y + s.dy, X + s.dx, Y + s.dy, r, g, b, a * s.alpha, t);
}
void size(Owner *o, void *c, float x, float y, const char *t, uint32_t font, float a) {
  if (sampling && o && !o->skip && !o->ignored && t && *t && lua.measure_text) {
    float w = 0, h = 0;
    lua.measure_text(c, t, font, &w, &h);
    saw(o, x, y, w, h, a);
  }
}
void VISE_CALL text(void *c, float x, float y, const char *t, float r, float g, float b, float a) {
  Owner *const o = CALLING_SCRIPT;
  size(o, c, x, y, t, 0, a);
  const Spot s = shift(o, x, y);
  lua.draw_text(c, x + s.dx, y + s.dy, t, r, g, b, a * s.alpha);
}
void VISE_CALL textEx(void *c, float x, float y, const char *t, float r, float g, float b, float a, uint32_t f) {
  Owner *const o = CALLING_SCRIPT;
  size(o, c, x, y, t, f, a);
  const Spot s = shift(o, x, y);
  lua.draw_text_ex(c, x + s.dx, y + s.dy, t, r, g, b, a * s.alpha, f);
}
void VISE_CALL textPx(void *c, float x, float y, const char *t, float z, int32_t k, float r, float g, float b, float a,
                      int32_t al) {
  Owner *const o = CALLING_SCRIPT;
  if (sampling && o && !o->skip && !o->ignored && t && *t && lua.measure_text_px) {
    float w = 0, h = 0;
    lua.measure_text_px(c, t, z, k, &w, &h);
    saw(o, x - w * al / 2, y, w, h, a);
  }
  const Spot s = shift(o, x, y);
  lua.draw_text_px(c, x + s.dx, y + s.dy, t, z, k, r, g, b, a * s.alpha, al);
}
int VISE_CALL image(void *c, const char *p, float x, float y, float w, float h, float r, float g, float b, float a) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = box(o, x, y, w, h, a);
  return lua.draw_image(c, p, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha);
}
int VISE_CALL canvas(void *c, uint32_t id, float x, float y, float w, float h, float r, float g, float b, float a) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = box(o, x, y, w, h, a);
  return lua.draw_canvas(c, id, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha);
}
int VISE_CALL atlas(void *c, float x, float y, float w, float h, float u, float v, float U, float V, float r, float g,
                    float b, float a) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = box(o, x, y, w, h, a);
  return lua.draw_game_atlas(c, x + s.dx, y + s.dy, w, h, u, v, U, V, r, g, b, a * s.alpha);
}
void VISE_CALL gradient(void *c, float x, float y, float w, float h, float r, float g, float b, float a, float R,
                        float G, float B, float A, int32_t d) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = filled(o, x, y, w, h, max(a, A));
  lua.draw_rect_gradient(c, x + s.dx, y + s.dy, w, h, r, g, b, a * s.alpha, R, G, B, A * s.alpha, d);
}
void VISE_CALL clip(void *c, float x, float y, float w, float h) {
  Owner *const o = CALLING_SCRIPT;
  const Spot s = shiftBox(o, x, y, w, h);
  lua.push_clip_rect(c, x + s.dx, y + s.dy, w, h);
}
} // namespace script
using SetBridge = vise_status_t(VISE_CALL *)(const void *);
SetBridge setBridge = nullptr;
vise_status_t VISE_CALL bridgeWrap(const void *table) {
  alignas(16) static unsigned char copy[4096];
  uint32_t size = table ? *(const uint32_t *)table : 0;
  if (size < offsetof(vise_luau_ui_bridge_v1, load_font) || size > sizeof copy)
    return setBridge(table);
  memcpy(copy, table, size);
  lua = {};
  memcpy(&lua, table, min<size_t>(size, sizeof lua));
  auto *t = (vise_luau_ui_bridge_v1 *)copy;
#define SWAP(field, fn)                                                                                                \
  if (size >= offsetof(vise_luau_ui_bridge_v1, field) + sizeof(void *) && t->field)                                    \
  t->field = script::fn
  SWAP(draw_rect, rect);
  SWAP(draw_text, text);
  SWAP(draw_line, line);
  SWAP(draw_image, image);
  SWAP(draw_text_ex, textEx);
  SWAP(draw_canvas, canvas);
  SWAP(push_clip_rect, clip);
  SWAP(draw_rect_outline, outline);
  SWAP(draw_game_atlas, atlas);
  SWAP(draw_rect_gradient, gradient);
  SWAP(draw_text_px, textPx);
#undef SWAP
  scripts = true;
  return setBridge(copy);
}

// ---- once a frame --------------------------------------------------------------
void join(Rect &a, const Rect &b) {
  if (!a.ok()) {
    a = b;
    return;
  }
  const float x = min(a.x, b.x), y = min(a.y, b.y);
  a = {x, y, max(a.r(), b.r()) - x, max(a.b(), b.b()) - y};
}
// Pieces of one mod that are close together make one element.
void cluster(vector<Piece> &out) {
  static vector<Piece> in;
  in.swap(pieces);
  pieces.clear();
  out.clear();
  const float near_ = 24 * U();
  for (auto &p : in) {
    bool held = false;
    for (auto &c : out)
      if (c.owner == p.owner && c.r.hits(p.r, near_)) {
        join(c.r, p.r);
        held = true;
        break;
      }
    if (!held && out.size() < 400)
      out.push_back(p);
  }
  for (bool again = true; again;) {
    again = false;
    for (size_t i = 0; i < out.size(); i++)
      for (size_t j = i + 1; j < out.size();)
        if (out[i].owner == out[j].owner && out[i].r.hits(out[j].r, near_)) {
          join(out[i].r, out[j].r);
          out[j] = out.back();
          out.pop_back();
          again = true;
        } else
          j++;
  }
}
const char *const cornerNames[] = {"top left", "top", "top right", "bottom left", "bottom", "bottom right"};
bool steady(const Rect &a, const Rect &b, float d) { // text of changing length keeps one side still
  bool across = fabs(a.x - b.x) <= d || fabs(a.r() - b.r()) <= d || fabs(a.x + a.w / 2 - b.x - b.w / 2) <= d;
  bool down = fabs(a.y - b.y) <= d || fabs(a.b() - b.b()) <= d;
  return across && down;
}
// Whether this is what an element is drawn on, and not an open menu. Taken for a menu, it would chase its
// own element away, again and again. It may be larger than what the mod asks for: a wide border, a header.
bool background(const Owner &o, const Rect &r) {
  if (!o.skip && r.w <= layout.W * .3f && r.h <= layout.H * .3f)
    return true; // of a mod that does not ask, and small enough to be arranged itself
  const string file = lower(o.name);
  const float near_ = 24 * U();
  bool own = false;
  for (auto &p : layout.all) {
    auto &e = *p;
    if (!e.on || e.source == Captured)
      continue;
    const float w = r.w - e.want.w, h = r.h - e.want.h;
    if (r.w <= e.held.w + near_ && r.h <= e.held.h + near_)
      own = true;
    if (file != e.file && !(e.source == Script && file == "lua scripts"))
      continue;
    if (e.backW >= 0 && fabs(w - e.backW) <= near_ && fabs(h - e.backH) <= near_)
      own = true;
    // Learnt when the two appear together, or when it is the same on opposite sides. Afterwards only
    // the sizes count: while something slides, a script draws a frame behind.
    const Rect at{e.held.x + e.dx, e.held.y + e.dy, e.want.w, e.want.h};
    const bool around = at.inside(r, 2);
    const bool even = around && fabs(at.x - r.x - (r.r() - at.r())) <= 3 && fabs(at.y - r.y - (r.b() - at.b())) <= 3;
    if (even || (!e.toast && now - e.appeared < 1)) {
      own = true;
      if (around)
        e.backW = w, e.backH = h;
    }
  }
  return own;
}
// Open menus are kept clear, like what the game shows.
void clearSheets() {
  static vector<Rect> open;
  open.clear();
  for (auto &s : sheets)
    if (!background(*s.owner, s.r))
      open.push_back(s.r);
  sheets.clear();
  layout.obstacles(open, now);
}
Element &elementFor(Track &t) {
  const string key = t.owner->name + "@" + cornerNames[Layout::cornerOf(t.box, layout.W, layout.H)];
  string k = key;
  auto used = [&] {
    if (auto *e = layout.find(k); e && e->manage == ByHand)
      return true;
    return any_of(tracks.begin(), tracks.end(), [&](auto &o) { return o.e && o.e->key == k; });
  };
  for (int n = 2; used(); n++)
    k = key + " " + to_string(n);
  auto &e = layout.get(k);
  e.source = Captured;
  e.file = lower(t.owner->name);
  e.label = t.owner->name.substr(0, t.owner->name.rfind('.'));
  e.priority = -1;
  return e;
}
// Moved parts: where they are now, so that others keep clear of them.
void studyPlaced() {
  for (auto &o : owners)
    for (auto *e : o->placed) {
      Rect all;
      for (auto &t : tracks) {
        if (t.owner != o.get() || t.seen < now || placedAt(*o, t.box.x + t.box.w / 2, t.box.y + t.box.h / 2) != e)
          continue;
        if (t.e && t.e != e)
          layout.hide(*t.e, now);
        t.e = nullptr;
        join(all, t.box);
      }
      if (!all.ok() || o->skip || o->ignored) {
        layout.hide(*e, now);
        continue;
      }
      Rect r = homeOf(*e); // it may turn out larger, as with a needle or a longer text
      if (all.w <= r.w * 1.5f && all.h <= r.h * 1.5f && !all.inside(r, 1)) {
        join(r, all);
        e->home = {r.x / U(), r.y / U(), r.w / U(), r.h / U()};
      }
      layout.ask(*e, all, now);
    }
}
void study() {
  if (on)
    clearSheets();
  sheets.clear();
  static vector<Piece> found;
  cluster(found);
  const float W = layout.W, H = layout.H, d = 3 * U();
  for (auto &f : found)
    if (f.r.w > W * .3f || f.r.h > H * .3f)
      f.owner->big = now, f.owner->bigBox = f.r;
  for (auto &f : found) {
    if (f.r.w * f.r.h < 200 * U() * U())
      continue;
    Track *best = nullptr;
    float most = 0;
    for (auto &t : tracks)
      if (t.owner == f.owner && t.seen < now) {
        float w = min(t.box.r(), f.r.r()) - max(t.box.x, f.r.x), h = min(t.box.b(), f.r.b()) - max(t.box.y, f.r.y);
        if (w > 0 && h > 0 && w * h > most)
          most = w * h, best = &t;
      }
    if (!best) {
      if (tracks.size() >= 200)
        continue;
      static uint32_t count = 0;
      tracks.push_back({f.owner, f.r, now, now, now});
      tracks.back().id = ++count;
      continue;
    }
    if (!steady(best->box, f.r, d))
      best->steady = now;
    best->box = f.r;
    best->seen = now;
  }
  studyPlaced();
  for (size_t i = 0; i < tracks.size();) {
    auto &t = tracks[i];
    const Rect &b = t.box;
    const bool gone = now - t.seen > .3;
    const float side = min({b.x / W, b.y / H, (W - b.r()) / W, (H - b.b()) / H});
    bool claims = t.owner->skip || t.owner->ignored;
    for (auto &e : layout.all) // drawn by a mod that asked for this very place
      if (e->on && e->source != Captured && b.hits({e->held.x + e->dx, e->held.y + e->dy, e->held.w, e->held.h}) &&
          e->source == Script && lower(t.owner->name) == "lua scripts")
        claims = true;
    t.claims = claims;
    const bool placed = placedAt(*t.owner, b.x + b.w / 2, b.y + b.h / 2);
    const bool fits = on && !gone && !claims && !placed && b.w <= W * .3f && b.h <= H * .3f && side <= .12f &&
                      now - t.owner->big > .5 && now - t.steady >= 1;
    if (fits && !t.e) {
      t.e = &elementFor(t);
    }
    if (t.e) {
      if (fits)
        layout.ask(*t.e, b, now);
      else {
        layout.hide(*t.e, now);
        if (!gone)
          t.e = nullptr; // a menu or something on the move: back to where it draws
      }
    }
    if (gone) {
      tracks[i] = tracks.back();
      tracks.pop_back();
    } else
      i++;
  }
}
// Everything that is drawn and could be moved, whether or not it is arranged.
bool movable(const Track &t) {
  return !t.claims && !t.owner->ignored && now - t.seen < .3 && now - t.born >= .5 &&
         !placedAt(*t.owner, t.box.x + t.box.w / 2, t.box.y + t.box.h / 2);
}
Track *track(const string &key) { // by the name it has in that list
  for (auto &t : tracks)
    if ("#" + to_string(t.id) == key)
      return &t;
  return nullptr;
}
// The player starts moving it. It stays where it is until then.
Element &pick(Track &t) {
  auto &e = t.e ? *t.e : elementFor(t);
  e.putX = t.at.dx / U(), e.putY = t.at.dy / U();
  e.home = {t.box.x / U(), t.box.y / U(), t.box.w / U(), t.box.h / U()};
  e.manage = ByHand;
  t.e = nullptr;
  layout.ask(e, t.box, now);
  findPlaced();
  return e;
}
void frame() { // under the lock, before the plugins draw and after the scripts did
  thread = GetCurrentThreadId();
  const bool look = on || watching();
  if (sampling)
    study();
  if (!look) {
    for (auto &t : tracks)
      if (t.e)
        layout.hide(*t.e, now);
    for (auto &o : owners)
      for (auto *e : o->placed)
        layout.hide(*e, now);
    tracks.clear();
  }
  static double sampled = 0; // when frames are slow, more of them are looked at
  sampling = look && (++frames % 4 == 0 || now - sampled > .1) && layout.W > 0;
  if (sampling)
    sampled = now;
}
void settle() { // after the layout: how far everything is shifted this frame
  shifting = anyPlaced;
  for (auto &o : owners)
    if ((o->shifted = !o->placed.empty() && !o->skip && !o->ignored))
      shifting = true;
  for (auto &t : tracks) {
    t.at = t.e ? Layout::at(*t.e, now) : Spot{0, 0, 1};
    if (t.at.dx || t.at.dy || t.at.alpha < 1)
      t.owner->shifted = shifting = true;
  }
}
} // namespace capture
