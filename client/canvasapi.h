// CanvasAPI for C++ plugins: shares the screen with other mods. One file, nothing to link.
//
//   #include "canvasapi.h"
//   static canvasapi::Spot spot{"my_mod"};
//   auto p = spot.place(x, y, w, h);     // every frame you draw; then draw at p.x, p.y
//
// Not calling place() means hidden. Without CanvasAPI installed you get x, y back.
// Units are overlay pixels, as in vise_draw_api_v1. Call it from any thread.
#pragma once
#include <stdint.h>
#include <windows.h>
#include <psapi.h>
extern "C" {
typedef struct canvasapi_options {
  uint32_t size;
  int32_t toast;      // 1: a short message, stacked after permanent elements
  int32_t priority;   // starting order; the player can change it
  float max_w, max_h; // room to reserve up front, 0 for none
} canvasapi_options;
typedef struct canvasapi_element { // for menus
  char key[96], label[96];
  int32_t source; // 0 plugin, 1 script, 2 captured
  int32_t toast, corner, manage, on, shown;
  float x, y, w, h; // where it is drawn
} canvasapi_element;
enum { // what CanvasAPI knows of a mod
  CANVASAPI_MOD_ABSENT = -1, // ignored, but not loaded now
  CANVASAPI_MOD_QUIET,       // has drawn nothing yet
  CANVASAPI_MOD_DRAWS,       // recognised from its drawing
  CANVASAPI_MOD_ASKS,        // asks for its places
  CANVASAPI_MOD_UNSEEN       // draws in a way that is not seen, so it is never moved
};
typedef struct canvasapi_mod { // for menus
  char file[260];
  int32_t kind; // 0 VISE plugin, 1 script, 2 plugin of another loader
  int32_t state, ignored;
} canvasapi_mod;
typedef struct canvasapi_api_v1 {
  uint32_t size, version;
  // label may be null. module is any address inside your plugin.
  int32_t(__cdecl *open)(const char *key, const char *label, const void *module);
  void(__cdecl *place)(int32_t id, float x, float y, float w, float h, const canvasapi_options *o, float out[3]);
  void(__cdecl *hide)(int32_t id); // optional: at once instead of after a quarter second
  // For menus.
  int32_t(__cdecl *list)(canvasapi_element *out, int32_t room);
  void(__cdecl *move)(const char *key, int32_t by);
  void(__cdecl *set)(const char *key, int32_t corner, int32_t manage);
  float(__cdecl *option)(const char *name, float value, int32_t write);
  // Since 1.2.0, so check size first. look: 1 looks for mods anew, 0 only brings what is known up to date.
  int32_t(__cdecl *mods)(canvasapi_mod *out, int32_t room, int32_t look);
  void(__cdecl *ignore)(const char *file, int32_t on);
  // Everything that can be moved by hand, and moving it, by pixels at 1080 lines. The key may change on the first move.
  // manage is 3 for what was moved; set() with 0 puts it back.
  int32_t(__cdecl *things)(canvasapi_element *out, int32_t room);
  void(__cdecl *nudge)(char key[96], float dx, float dy);
} canvasapi_api_v1;
}
namespace canvasapi {
// Known by the function it offers, so the name of its file does not matter.
inline const canvasapi_api_v1 *find() {
  static HMODULE all[2048];
  DWORD bytes = 0;
  if (!K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &bytes))
    return nullptr;
  const canvasapi_api_v1 *found = nullptr;
  for (DWORD i = 0; !found && i < bytes / sizeof(HMODULE) && i < 2048; i++) {
    HMODULE m = nullptr; // held, in case it is being unloaded
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)all[i], &m))
      continue;
    if (auto get = (const canvasapi_api_v1 *(__cdecl *)(uint32_t))GetProcAddress(m, "canvasapi_table"))
      found = get(1);
    FreeLibrary(m);
  }
  return found;
}
inline const canvasapi_api_v1 *api() {
  static SRWLOCK lock = SRWLOCK_INIT;
  static const canvasapi_api_v1 *volatile found = nullptr;
  static volatile ULONGLONG next = 0;
  static int tries = 0;
  if (!found && GetTickCount64() >= next && TryAcquireSRWLockExclusive(&lock)) {
    if (!found && GetTickCount64() >= next) { // it may load after this plugin; later look less often
      next = GetTickCount64() + (++tries < 20 ? 1000 : 30000);
      found = find();
    }
    ReleaseSRWLockExclusive(&lock);
  }
  return found;
}
// Whether CanvasAPI is there. place() works either way, so most mods need not ask.
inline bool active() { return api() != nullptr; }
struct Place {
  float x, y;
  float alpha; // under 1 while fading for lack of room. At 0, x and y are off the screen
};
class Spot {
public:
  explicit Spot(const char *key, const char *label = nullptr) : key(key), label(label) {}
  canvasapi_options options{sizeof(canvasapi_options)};
  Place place(float x, float y, float w, float h) {
    auto a = api();
    if (!a)
      return {x, y, 1};
    if (id < 0)
      id = a->open(key, label, this);
    float out[3] = {0, 0, 1};
    a->place(id, x, y, w, h, &options, out);
    return {x + out[0], y + out[1], out[2]};
  }
  void hide() {
    if (id >= 0)
      api()->hide(id);
  }

private:
  const char *key, *label;
  int32_t id = -1;
};
inline Spot toast(const char *key, const char *label = nullptr) {
  Spot s{key, label};
  s.options.toast = 1;
  return s;
}
} // namespace canvasapi
