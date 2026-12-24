// A plugin that knows nothing of CanvasAPI. "test.plain" picks what it draws:
// 1 a small panel top right, 2 also a large menu, 4 also something that moves,
// 8 also a settings sheet along the right side, 16 also one along the left, 32 also a tint and cinema bars.
#include <cstdlib>
#include <cstring>
#include <string>
#include <vise.h>
static vise_host_api_v1 api;
static int what = 1;
static vise_str_view_t view(const char *s) { return {s, strlen(s)}; }
static void VISE_CALL hud(void *, const vise_draw_api_v1 *d) {
  static int frame = 0;
  float x = d->viewport_width - 284;
  if (what & 1) {
    d->push_clip_rect(d->ctx, x, 30, 260, 60);
    d->draw_rect(d->ctx, x, 30, 260, 60, .3f, .1f, .1f, .8f, 8);
    d->draw_text(d->ctx, x + 10, 40, view("Plain plugin"), 1, 1, 1, 1, 1, 0);
    d->draw_text_px(d->ctx, x + 250, 62, view("right"), 16, 0, 1, 1, 1, 1, 2);
    d->draw_line(d->ctx, x + 10, 85, x + 250, 85, 1, 1, 1, 1, 2);
    d->pop_clip_rect(d->ctx);
  }
  if (what & 2)
    for (int i = 0; i < 20; i++)
      d->draw_text(d->ctx, 1200, 150 + i * 30.f, view("Plain menu row with a rather long text in it, for a wide menu"),
                   1, 1, 1, 1, 1, 0);
  if (what & 8)
    d->draw_rect(d->ctx, d->viewport_width - 624, 24, 600, d->viewport_height - 48, 0, 0, 0, .9f, 28);
  if (what & 16)
    d->draw_rect(d->ctx, 24, 24, 420, 400, 0, 0, 0, .98f, 28);
  if (what & 32) {
    d->draw_rect(d->ctx, 0, 0, d->viewport_width, d->viewport_height, 0, 0, 0, .6f, 0);
    d->draw_rect(d->ctx, 0, 0, d->viewport_width, 130, 0, 0, 0, 1, 0);
  }
  if (what & 4)
    d->draw_rect(d->ctx, 20 + frame++ % 400 * 4.f, 10, 40, 40, 1, 1, 0, 1, 0);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
  memcpy(&api, host, sizeof api);
  *info = {sizeof *info, 1, 6, view("Plain HUD"), view("1"), view("test")};
  vise_handle_t h;
  api.subscribe_event(
      api.ctx, view("test.plain"),
      [](void *, vise_str_view_t, vise_str_view_t p) { what = atoi(std::string(p.data, p.len).c_str()); }, nullptr, &h);
  return api.register_hud(api.ctx, hud, nullptr, &h);
}
