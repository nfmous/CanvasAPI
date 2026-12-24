// The table VISE hands its script runtime for drawing, copied from VISE 0.9.8
// (plugins/luau/include/vise_luau.h). Fields are only ever added at the end.
#pragma once
#include <vise.h>
typedef struct vise_luau_ui_bridge_v1 {
    uint32_t size;
    void *ctx;

    int (VISE_CALL *begin_window)(
        void *ctx,
        const char *title,
        float x,
        float y,
        float w,
        float h,
        uint32_t flags);
    void (VISE_CALL *end_window)(void *ctx);

    void (VISE_CALL *text)(void *ctx, const char *text);
    int (VISE_CALL *button)(void *ctx, const char *label);
    int (VISE_CALL *checkbox)(void *ctx, const char *label, int *in_out_checked);
    int (VISE_CALL *slider_float)(
        void *ctx,
        const char *label,
        float *in_out_val,
        float min_v,
        float max_v);
    int (VISE_CALL *slider_int)(
        void *ctx,
        const char *label,
        int *in_out_val,
        int min_v,
        int max_v);
    void (VISE_CALL *separator)(void *ctx);
    void (VISE_CALL *same_line)(void *ctx);

    void (VISE_CALL *push_color)(
        void *ctx,
        uint32_t target,
        float r,
        float g,
        float b,
        float a);
    void (VISE_CALL *pop_color)(void *ctx, int count);

    void (VISE_CALL *draw_rect)(
        void *ctx,
        float x,
        float y,
        float w,
        float h,
        float r,
        float g,
        float b,
        float a,
        float rounding);
    void (VISE_CALL *draw_text)(
        void *ctx,
        float x,
        float y,
        const char *text,
        float r,
        float g,
        float b,
        float a);
    void (VISE_CALL *draw_line)(
        void *ctx,
        float x1,
        float y1,
        float x2,
        float y2,
        float r,
        float g,
        float b,
        float a,
        float thickness);
    int (VISE_CALL *draw_image)(
        void *ctx,
        const char *path,
        float x,
        float y,
        float w,
        float h,
        float r,
        float g,
        float b,
        float a);

    /* Appended. Hosts older than custom fonts omit these; check
     * size >= offsetof(field) + sizeof(field) before calling. */
    uint32_t (VISE_CALL *load_font)(void *ctx, const char *path, float size_px);
    int (VISE_CALL *push_font)(void *ctx, uint32_t font_id);
    void (VISE_CALL *pop_font)(void *ctx);
    void (VISE_CALL *measure_text)(
        void *ctx,
        const char *text,
        uint32_t font_id,
        float *out_w,
        float *out_h);
    void (VISE_CALL *draw_text_ex)(
        void *ctx,
        float x,
        float y,
        const char *text,
        float r,
        float g,
        float b,
        float a,
        uint32_t font_id);

    /* Appended for live streaming RGBA8 canvases and clipped phone/HUD layout.
     * Check size >= offsetof(field) + sizeof(field) before calling. */
    uint32_t (VISE_CALL *create_canvas)(void *ctx, uint32_t width, uint32_t height);
    int (VISE_CALL *update_canvas)(
        void *ctx,
        uint32_t canvas_id,
        const uint8_t *rgba,
        size_t byte_len,
        uint32_t stride_bytes);
    int (VISE_CALL *draw_canvas)(
        void *ctx,
        uint32_t canvas_id,
        float x,
        float y,
        float w,
        float h,
        float r,
        float g,
        float b,
        float a);
    void (VISE_CALL *destroy_canvas)(void *ctx, uint32_t canvas_id);
    void (VISE_CALL *get_viewport_size)(void *ctx, float *out_w, float *out_h);
    void (VISE_CALL *push_clip_rect)(void *ctx, float x, float y, float w, float h);
    void (VISE_CALL *pop_clip_rect)(void *ctx);
    void (VISE_CALL *draw_rect_outline)(
        void *ctx,
        float x,
        float y,
        float w,
        float h,
        float r,
        float g,
        float b,
        float a,
        float rounding,
        float thickness);

    /* One UV rectangle of the static game atlas. The host uploads that picture
     * once. Check size >= offsetof(field) + sizeof(field) before calling. */
    int (VISE_CALL *draw_game_atlas)(
        void *ctx,
        float x,
        float y,
        float w,
        float h,
        float u0,
        float v0,
        float u1,
        float v1,
        float r,
        float g,
        float b,
        float a);

    /* Appended from vise_draw_api_v1 (ABI 1.8 text, ABI 1.10 gradient).
     * Check size >= offsetof(field) + sizeof(field) before calling. Older hosts
     * leave these null. direction is VISE_GRADIENT_HORIZONTAL (0) or
     * VISE_GRADIENT_VERTICAL (1). weight is VISE_TEXT_WEIGHT_*. align is
     * VISE_TEXT_ALIGN_*. */
    void (VISE_CALL *draw_rect_gradient)(
        void *ctx,
        float x,
        float y,
        float w,
        float h,
        float r0,
        float g0,
        float b0,
        float a0,
        float r1,
        float g1,
        float b1,
        float a1,
        int32_t direction);
    void (VISE_CALL *draw_text_px)(
        void *ctx,
        float x,
        float y,
        const char *text,
        float size_px,
        int32_t weight,
        float r,
        float g,
        float b,
        float a,
        int32_t align);
    void (VISE_CALL *measure_text_px)(
        void *ctx,
        const char *text,
        float size_px,
        int32_t weight,
        float *out_w,
        float *out_h);
} vise_luau_ui_bridge_v1;
