// Plays VISE, outside the game: loads the shipped plugins and the real vise-luau.asi, with
// VISE's rules for load order, events and drawing. Records every drawing call. Included
// once, by parts.cpp.
#pragma once
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <thread>
#include <vector>
#include "../src/bridge.h"
#include "../src/layout.hpp"
#include "canvasapi.h"
using namespace std;
namespace fs = filesystem;
#define check(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) {                                                                                                        \
      printf("FAILED line %d: %s\n", __LINE__, #x);                                                                    \
      shot("failed");                                                                                                  \
      report();                                                                                                        \
      fflush(stdout);                                                                                                  \
      TerminateProcess(GetCurrentProcess(), 1);                                                                        \
    }                                                                                                                  \
  } while (0)
void report();
void shot(const char *name);
vise_str_view_t view(const string &s) { return {s.data(), s.size()}; }
string str(vise_str_view_t v) { return v.data ? string(v.data, v.len) : string(); }

// ---- drawing ---------------------------------------------------------------------
struct Drawn {
  char kind;
  float x, y, w, h, r, g, b, a;
  string text;
};
vector<Drawn> frame, last;
float VW = 1920, VH = 1080;
bool keep = true;
void add(char k, float x, float y, float w, float h, float r, float g, float b, float a, string t = {}) {
  if (keep)
    frame.push_back({k, x, y, w, h, r, g, b, a, t});
}
vise_draw_api_v1 pluginTable() {
  vise_draw_api_v1 d{};
  d.size = sizeof d, d.viewport_width = VW, d.viewport_height = VH;
  d.draw_rect = [](void *, float x, float y, float w, float h, float r, float g, float b, float a, float) {
    add('r', x, y, w, h, r, g, b, a);
  };
  d.draw_rect_outline = [](void *, float x, float y, float w, float h, float r, float g, float b, float a, float,
                           float) { add('o', x, y, w, h, r, g, b, a); };
  d.draw_line = [](void *, float x, float y, float X, float Y, float r, float g, float b, float a, float) {
    add('l', x, y, X - x, Y - y, r, g, b, a);
  };
  d.draw_text = [](void *, float x, float y, vise_str_view_t t, float z, float r, float g, float b, float a,
                   int32_t al) {
    float w = t.len * 8 * z;
    add('t', x - w * al / 2, y, w, 16 * z, r, g, b, a, str(t));
  };
  d.measure_text = [](void *, vise_str_view_t t, float z, float *w, float *h) { *w = t.len * 8 * z, *h = 16 * z; };
  d.draw_text_px = [](void *, float x, float y, vise_str_view_t t, float z, int32_t, float r, float g, float b, float a,
                      int32_t al) {
    float w = t.len * z * .5f;
    add('t', x - w * al / 2, y, w, z, r, g, b, a, str(t));
  };
  d.measure_text_px = [](void *, vise_str_view_t t, float z, int32_t, float *w, float *h) {
    *w = t.len * z * .5f, *h = z;
  };
  d.draw_rect_gradient = [](void *, float x, float y, float w, float h, float r, float g, float b, float a, float,
                            float, float, float, int32_t) { add('r', x, y, w, h, r, g, b, a); };
  d.push_clip_rect = [](void *, float x, float y, float w, float h) { add('c', x, y, w, h, 0, 0, 0, 0); };
  d.pop_clip_rect = [](void *) {};
  d.create_canvas = [](void *, uint32_t, uint32_t) -> uint32_t {
    static uint32_t n;
    return ++n;
  };
  d.update_canvas = [](void *, uint32_t, const uint8_t *, size_t, uint32_t) -> int32_t { return 1; };
  d.draw_canvas = [](void *, uint32_t, float x, float y, float w, float h, float r, float g, float b,
                     float a) -> int32_t {
    add('r', x, y, w, h, r, g, b, a * .3f);
    return 1;
  };
  d.destroy_canvas = [](void *, uint32_t) {};
  return d;
}
vise_luau_ui_bridge_v1 scriptTable() {
  vise_luau_ui_bridge_v1 d{};
  d.size = sizeof d, d.ctx = &frame;
  d.draw_rect = [](void *, float x, float y, float w, float h, float r, float g, float b, float a, float) {
    add('r', x, y, w, h, r, g, b, a);
  };
  d.draw_text = [](void *, float x, float y, const char *t, float r, float g, float b, float a) {
    add('t', x, y, strlen(t) * 8.f, 16, r, g, b, a, t);
  };
  d.draw_line = [](void *, float x, float y, float X, float Y, float r, float g, float b, float a, float) {
    add('l', x, y, X - x, Y - y, r, g, b, a);
  };
  d.draw_image = [](void *, const char *, float x, float y, float w, float h, float r, float g, float b, float a) {
    add('r', x, y, w, h, r, g, b, a);
    return 1;
  };
  d.begin_window = [](void *, const char *, float, float, float, float, uint32_t) { return 0; };
  d.end_window = [](void *) {};
  d.measure_text = [](void *, const char *t, uint32_t, float *w, float *h) { *w = strlen(t) * 8.f, *h = 16; };
  d.get_viewport_size = [](void *, float *w, float *h) { *w = VW, *h = VH; };
  d.draw_rect_outline = [](void *, float x, float y, float w, float h, float r, float g, float b, float a, float,
                           float) { add('o', x, y, w, h, r, g, b, a); };
  d.push_clip_rect = [](void *, float x, float y, float w, float h) { add('c', x, y, w, h, 0, 0, 0, 0); };
  d.pop_clip_rect = [](void *) {};
  d.draw_text_px = [](void *, float x, float y, const char *t, float z, int32_t, float r, float g, float b, float a,
                      int32_t al) {
    float w = strlen(t) * z * .5f;
    add('t', x - w * al / 2, y, w, z, r, g, b, a, t);
  };
  d.measure_text_px = [](void *, const char *t, float z, int32_t, float *w, float *h) {
    *w = strlen(t) * z * .5f, *h = z;
  };
  return d;
}

// ---- the host table -----------------------------------------------------------------
struct Mod;
struct Entry {
  Mod *mod;
  int kind;
  string name;
  void *fn, *user;
  uint32_t id;
};
vector<Entry> entries; // in registration order
uint32_t nextId = 1;
recursive_mutex gate;
struct Queued {
  string name, payload;
};
vector<Queued> queue_;
thread::id scriptThread;
bool syncAllowed = false;
string logText;
uint64_t gameBase = 0;
struct Mod {
  string file;
  HMODULE m;
  vise_host_api_v1 api;
};
vector<unique_ptr<Mod>> mods;
vise_status_t enlist(void *c, int kind, string name, void *fn, void *user, vise_handle_t *out) {
  lock_guard<recursive_mutex> l(gate);
  entries.push_back({(Mod *)c, kind, name, fn, user, nextId});
  *out = {nextId++, 1};
  return VISE_OK;
}
vise_status_t VISE_CALL drop(void *, vise_handle_t h) {
  lock_guard<recursive_mutex> l(gate);
  entries.erase(remove_if(entries.begin(), entries.end(), [&](auto &e) { return e.id == h.id; }), entries.end());
  return VISE_OK;
}
void deliver(const string &name, const string &payload) {
  vector<Entry> now;
  {
    lock_guard<recursive_mutex> l(gate);
    now = entries;
  }
  for (auto &e : now)
    if (e.kind == 'e' && (e.name == name || e.name == "*"))
      ((vise_event_fn)e.fn)(e.user, view(name), view(payload));
}
vise_status_t VISE_CALL emit(void *, vise_str_view_t n, vise_str_view_t p, uint32_t) {
  {
    lock_guard<recursive_mutex> l(gate);
    if (!syncAllowed || this_thread::get_id() != scriptThread) {
      queue_.push_back({str(n), str(p)});
      return VISE_OK;
    }
  }
  deliver(str(n), str(p));
  return VISE_OK;
}
vise_host_api_v1 hostTable(Mod *m) {
  vise_host_api_v1 a{};
  a.size = sizeof a, a.abi_major = 1, a.abi_minor = 10, a.ctx = m;
  a.log = [](void *, vise_log_level_t, vise_str_view_t s) {
    lock_guard<recursive_mutex> l(gate);
    logText += str(s) + "\n";
  };
  a.register_tick = [](void *c, vise_tick_fn f, void *u, vise_handle_t *o) {
    return enlist(c, 't', "", (void *)f, u, o);
  };
  a.register_hud = [](void *c, vise_hud_fn f, void *u, vise_handle_t *o) {
    return enlist(c, 'h', "", (void *)f, u, o);
  };
  a.register_key = [](void *c, vise_key_fn f, void *u, vise_handle_t *o) {
    return enlist(c, 'k', "", (void *)f, u, o);
  };
  a.register_ui = [](void *c, vise_str_view_t, vise_ui_fn f, void *u, vise_handle_t *o) {
    return enlist(c, 'u', "", (void *)f, u, o);
  };
  a.subscribe_event = [](void *c, vise_str_view_t n, vise_event_fn f, void *u, vise_handle_t *o) {
    return enlist(c, 'e', str(n), (void *)f, u, o);
  };
  a.unregister_tick = a.unregister_hud = a.unregister_key = a.unregister_ui = a.unsubscribe_event =
      a.unregister_script = a.unregister_hook = a.unregister_pause_entry = drop;
  a.query_capability = [](void *, vise_str_view_t n, int32_t *o) {
    auto s = str(n);
    *o = s == "script_tick" || s == "events" || s == "overlay_draw" || s == "overlay" || s == "keyboard";
    return VISE_OK;
  };
  a.invoke_native = [](void *, uint64_t, vise_native_ctx_v1 *) { return VISE_ERR_UNAVAILABLE; };
  a.invoke_interface = [](void *, uint32_t, uint32_t, vise_native_ctx_v1 *) { return VISE_ERR_UNAVAILABLE; };
  a.resolve_native_name = [](void *, vise_str_view_t, uint64_t *) { return VISE_ERR_NOT_FOUND; };
  a.is_menu_open = [](void *, int32_t *o) {
    *o = 0;
    return VISE_OK;
  };
  a.target_image = [](void *, vise_target_image_info_v1 *o) {
    if (!gameBase)
      return VISE_ERR_UNAVAILABLE;
    o->base_address = gameBase;
    o->image_size = 0xA000000;
    o->build = {"1.0.2.1", 7};
    return VISE_OK;
  };
  a.emit_event = emit;
  a.register_script = [](void *, vise_script_fn, void *, vise_handle_t *) { return VISE_ERR_NOT_SUPPORTED; };
  a.script_wait = [](void *, double) { return VISE_ERR_UNAVAILABLE; };
  a.register_pause_entry = [](void *, const vise_pause_entry_desc_v1 *, vise_handle_t *) {
    return VISE_ERR_NOT_SUPPORTED;
  };
  a.set_pause_page_active = [](void *, vise_handle_t, int32_t) { return VISE_ERR_NOT_SUPPORTED; };
  a.return_to_pause_entry = [](void *, vise_handle_t) { return VISE_ERR_NOT_SUPPORTED; };
  a.register_hook = [](void *, const vise_hook_desc_v1 *, vise_handle_t *) { return VISE_ERR_NOT_SUPPORTED; };
  a.read_log = [](void *, uint64_t s, vise_log_line_fn, void *, uint64_t *o) {
    *o = s;
    return VISE_OK;
  };
  return a;
}
int(VISE_CALL *scriptsDraw)(int) = nullptr;
void loadAll() {
  vector<fs::path> files;
  for (auto &f : fs::directory_iterator("plugins"))
    if (f.path().extension() == ".asi")
      files.push_back(f.path());
  sort(files.begin(), files.end()); // as VISE does
  for (auto &f : files) {
    auto m = make_unique<Mod>();
    m->file = f.filename().u8string();
    m->m = LoadLibraryW(fs::absolute(f).c_str());
    if (!m->m) {
      printf("cannot load %s\n", m->file.c_str());
      continue;
    }
    m->api = hostTable(m.get());
    auto init = (vise_plugin_entry_fn)GetProcAddress(m->m, "vise_plugin_init");
    vise_plugin_info_v1 info{sizeof info};
    auto r = init ? init(&m->api, &info) : VISE_ERR_NOT_FOUND;
    if (r)
      printf("%s: init %s\n", m->file.c_str(), vise_status_name(r));
    mods.push_back(move(m));
  }
  if (auto lua = GetModuleHandleW(L"vise-luau.asi")) {
    auto t = scriptTable();
    auto set = (vise_status_t(VISE_CALL *)(const void *))GetProcAddress(lua, "vise_luau_set_ui_bridge");
    if (set(&t))
      puts("the script bridge was refused");
    scriptsDraw = (int(VISE_CALL *)(int))GetProcAddress(lua, "vise_luau_dispatch_ui");
    auto watch = (vise_status_t(VISE_CALL *)(vise_str_view_t))GetProcAddress(lua, "vise_luau_watch_directory");
    if (watch(view(fs::absolute("scripts").u8string())))
      puts("the scripts folder was refused");
  }
}
double secs() { return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count(); }
void tick() {
  scriptThread = this_thread::get_id();
  vector<Queued> q;
  {
    lock_guard<recursive_mutex> l(gate);
    syncAllowed = true;
    q.swap(queue_);
  }
  for (auto &e : q)
    deliver(e.name, e.payload);
  static double was = secs();
  double t = secs();
  vector<Entry> now;
  {
    lock_guard<recursive_mutex> l(gate);
    now = entries;
  }
  for (auto &e : now)
    if (e.kind == 't')
      ((vise_tick_fn)e.fn)(e.user, t - was);
  was = t;
  lock_guard<recursive_mutex> l(gate);
  syncAllowed = false;
}
void draw() {
  frame.clear();
  if (scriptsDraw)
    scriptsDraw(0);
  vector<Entry> now;
  {
    lock_guard<recursive_mutex> l(gate);
    now = entries;
  }
  const auto d = pluginTable();
  for (auto &e : now)
    if (e.kind == 'h')
      ((vise_hud_fn)e.fn)(e.user, &d);
  last = frame;
}
function<void()> every;
void play(double s) {
  for (double end = secs() + s; secs() < end;) {
    if (every)
      every();
    tick();
    draw();
    Sleep(6);
  }
}
void key(uint32_t vk, uint32_t mods = 0) {
  for (int down : {1, 0})
    for (auto &e : vector<Entry>(entries))
      if (e.kind == 'k')
        ((vise_key_fn)e.fn)(e.user, vk, down, mods);
  play(.05);
}
// A menu hub, tested with when it is there: its file's name now, or before.
HMODULE hub() {
  HMODULE m = GetModuleHandleW(L"!!OneBind.asi");
  return m ? m : GetModuleHandleW(L"!ModHub.asi");
}
void write(const string &file, const string &s) { ofstream(file, ios::binary) << s; }

// ---- looking at the picture ----------------------------------------------------------
const Drawn *shows(const string &t) {
  for (auto &d : last)
    if (d.kind == 't' && d.a > .01f && d.x > -1000 && d.text.find(t) != string::npos)
      return &d;
  return nullptr;
}
float X(const string &t) {
  auto d = shows(t);
  return d ? d->x : -1;
}
float Y(const string &t) {
  auto d = shows(t);
  return d ? d->y : -1;
}
bool is(float a, float b) { return fabs(a - b) < 1.6f; }
void shot(const char *name) {
  ofstream o(string(name) + ".svg");
  o << "<svg xmlns='http://www.w3.org/2000/svg' width='" << VW << "' height='" << VH
    << "'><rect width='100%' height='100%' fill='#5a6b78'/>\n";
  for (auto &d : last) {
    char c[64];
    snprintf(c, 64, "rgb(%d,%d,%d)", int(d.r * 255), int(d.g * 255), int(d.b * 255));
    if (d.kind == 'r')
      o << "<rect x='" << d.x << "' y='" << d.y << "' width='" << d.w << "' height='" << d.h << "' rx='8' fill='" << c
        << "' fill-opacity='" << d.a << "'/>\n";
    if (d.kind == 'o')
      o << "<rect x='" << d.x << "' y='" << d.y << "' width='" << d.w << "' height='" << d.h
        << "' rx='6' fill='none' stroke-width='2' stroke='" << c << "' stroke-opacity='" << d.a << "'/>\n";
    if (d.kind == 'l')
      o << "<line x1='" << d.x << "' y1='" << d.y << "' x2='" << d.x + d.w << "' y2='" << d.y + d.h
        << "' stroke-width='2' stroke='" << c << "' stroke-opacity='" << d.a << "'/>\n";
    if (d.kind == 't')
      o << "<text x='" << d.x << "' y='" << d.y + d.h * .82 << "' font-family='Segoe UI' font-size='" << d.h * .95
        << "' textLength='" << d.w * .95 << "' fill='" << c << "' fill-opacity='" << d.a << "'>" << d.text
        << "</text>\n";
  }
  o << "</svg>";
}
void report() {
  lock_guard<recursive_mutex> l(gate);
  printf("--- log\n%s", logText.c_str());
  for (auto &d : last)
    if (d.kind == 't')
      printf("  text %.0f %.0f %s\n", d.x, d.y, d.text.c_str());
}

// ---- a small copy of how the game keeps its interface ------------------------
namespace ui {
using ss::Rect;
}
#include "../src/ui.hpp"
// Elements sit in one list; 0 is the root, and count() says how many of the list are in use.
struct Game {
  static constexpr uint32_t Picture = 0x619DBA0, Container = 0x63100A0, Text = ui::TEXT_A;
  uint8_t *mem, *heap, *one, *list;
  void put(uint8_t *at, uint64_t v, int n) { memcpy(at, &v, n); }
  void putf(uint8_t *at, float v) { memcpy(at, &v, 4); }
  Game() {
    mem = (uint8_t *)VirtualAlloc(nullptr, 0xA000000, MEM_RESERVE, PAGE_READWRITE);
    heap = (uint8_t *)VirtualAlloc(nullptr, 0x200000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    auto commit = [&](uint32_t at) { VirtualAlloc(mem + (at & ~0xFFFu), 0x2000, MEM_COMMIT, PAGE_READWRITE); };
    for (auto &c : ui::CODE) {
      commit(c.at);
      for (int i = 0; c.hex[i * 2]; ++i)
        mem[c.at + i] = (uint8_t)stoi(string(c.hex + i * 2, 2), nullptr, 16);
    }
    commit(ui::OBJECT);
    uint8_t *scenes = heap + ui::SCENES, *slots = heap + 0x8000, *marks = heap + 0x1E0000;
    one = heap + 0x9000, list = heap + 0x1F0000;
    put(mem + ui::OBJECT, (uint64_t)heap, 8);
    put(scenes + 0x1C, 1, 4);
    put(scenes + 0x20, (uint64_t)slots, 8);
    put(slots, (uint64_t)one, 8);
    put(one + 0x12E8, (uint64_t)list, 8);
    put(one + 0x12F8, (uint64_t)marks, 8);
    make(0, 0, 0, 3840, 2160, 0x6310470);
    count(1);
    gameBase = (uint64_t)mem;
  }
  void count(uint32_t n) { put(one + 0x12E4, n, 4); }
  void make(int i, float x, float y, float w, float h, uint32_t kind) {
    uint8_t *e = heap + 0x10000 + i * 0x400;
    put(e, gameBase ? gameBase + kind : (uint64_t)mem + kind, 8);
    put(e + 0x70, i ? (uint64_t)(heap + 0x10000) : 0, 8);
    putf(e + 0x118, w), putf(e + 0x11C, h), putf(e + 0x120, x), putf(e + 0x124, y), e[0x155] = 1, e[0x157] = 100;
    put(list + i * 8, (uint64_t)e, 8);
  }
};
