// CanvasAPI without any extra file: one panel, top right. The two lines are marked.
#include <cstring>
#include <windows.h>
#include <vise.h>
static vise_host_api_v1 api;
static vise_str_view_t view(const char *s) { return {s, strlen(s)}; }
static void VISE_CALL hud(void *, const vise_draw_api_v1 *d) {
  float x = d->viewport_width - 324, y = 24;
  // clang-format off
  static auto canvas = (float(*)(const char*, float*, float*, float, float, int))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_place"); // 1
  if (canvas) canvas("simple_plugin", &x, &y, 300, 60, 0); // 2
  // clang-format on
  d->draw_rect(d->ctx, x, y, 300, 60, .3f, .2f, .1f, .85f, 10);
  d->draw_text(d->ctx, x + 14, y + 20, view("Simple plugin"), 1, 1, 1, 1, 1, VISE_TEXT_ALIGN_LEFT);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
  if (!host || !info || host->abi_major != 1 ||
      host->size < offsetof(vise_host_api_v1, unregister_hud) + sizeof(void *))
    return VISE_ERR_ABI_MISMATCH;
  memcpy(&api, host, host->size < sizeof api ? host->size : sizeof api);
  *info = {sizeof *info, 1, 6, view("CanvasAPI simple example"), view("1.0.0"), view("CanvasAPI")};
  vise_handle_t h;
  return api.register_hud(api.ctx, hud, nullptr, &h);
}
