// CanvasAPI demo for C++: one panel, top right. With the optional header; simple.cpp needs none.
#include <cstring>
#include <vise.h>
#include "canvasapi.h" // 1
static vise_host_api_v1 api;
static vise_str_view_t view(const char *s) { return {s, strlen(s)}; }
static void VISE_CALL hud(void *, const vise_draw_api_v1 *d) {
  static canvasapi::Spot spot{"demo_plugin", "Demo plugin"};
  auto p = spot.place(d->viewport_width - 324, 24, 300, 70); // 2
  d->draw_rect(d->ctx, p.x, p.y, 300, 70, .1f, .3f, .2f, .85f * p.alpha, 10);
  d->draw_text(d->ctx, p.x + 14, p.y + 24, view("Demo plugin"), 1, 1, 1, 1, p.alpha, VISE_TEXT_ALIGN_LEFT);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
  if (!host || !info || host->abi_major != 1 ||
      host->size < offsetof(vise_host_api_v1, unregister_hud) + sizeof(void *))
    return VISE_ERR_ABI_MISMATCH;
  memcpy(&api, host, host->size < sizeof api ? host->size : sizeof api);
  *info = {sizeof *info, 1, 6, view("CanvasAPI demo"), view("0.1.0"), view("CanvasAPI")};
  vise_handle_t h;
  return api.register_hud(api.ctx, hud, nullptr, &h);
}
