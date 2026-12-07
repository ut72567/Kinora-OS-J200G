#ifndef KINORA_UI_H
#define KINORA_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define KINORA_SCREEN_W 540
#define KINORA_SCREEN_H 960
#define KINORA_DP(x) (((x) * 3) / 2)

/* Kinora Visual Language — True-Black AMOLED Palette (ARGB/XRGB8888) */
#define KINORA_COL_BLACK   0xFF000000U
#define KINORA_COL_SURFACE 0xFF0E1116U
#define KINORA_COL_CARD    0xFF161B24U
#define KINORA_COL_BORDER  0xFF232B38U
#define KINORA_COL_CYAN    0xFF2EE6D6U
#define KINORA_COL_COBALT  0xFF3B82F6U
#define KINORA_COL_EMERALD 0xFF22C55EU
#define KINORA_COL_AMBER   0xFFF59E0BU
#define KINORA_COL_CRIMSON 0xFFEF4444U
#define KINORA_COL_TEXT    0xFFF1F5F9U
#define KINORA_COL_MUTED   0xFF94A3B8U

typedef struct {
    int x;
    int y;
    int w;
    int h;
} kinora_rect_t;

typedef struct {
    int width;
    int height;
    int stride_px;
    uint32_t *pixels;
    bool owns_pixels;
    bool has_dirty;
    kinora_rect_t dirty;
} kinora_surface_t;

typedef enum {
    KINORA_BACKEND_AUTO = 0,
    KINORA_BACKEND_DRM = 1,
    KINORA_BACKEND_FBDEV = 2,
    KINORA_BACKEND_HEADLESS = 3
} kinora_backend_kind_t;

typedef enum {
    KINORA_EVT_NONE = 0,
    KINORA_EVT_TOUCH_DOWN,
    KINORA_EVT_TOUCH_MOVE,
    KINORA_EVT_TOUCH_UP,
    KINORA_EVT_KEY_DOWN,
    KINORA_EVT_KEY_UP,
    KINORA_EVT_QUIT
} kinora_event_type_t;

typedef enum {
    KINORA_KEY_NONE = 0,
    KINORA_KEY_HOME,
    KINORA_KEY_BACK,
    KINORA_KEY_RECENTS,
    KINORA_KEY_POWER,
    KINORA_KEY_VOL_UP,
    KINORA_KEY_VOL_DOWN
} kinora_key_t;

typedef struct {
    kinora_event_type_t type;
    int x;
    int y;
    kinora_key_t key;
    char ch;
} kinora_event_t;

typedef struct kinora_backend kinora_backend_t;

/* Surface & Damage Tracking */
kinora_surface_t *kinora_surface_create(int width, int height);
void kinora_surface_destroy(kinora_surface_t *s);
void kinora_damage_rect(kinora_surface_t *s, kinora_rect_t r);
void kinora_damage_all(kinora_surface_t *s);
void kinora_clear_damage(kinora_surface_t *s);

/* Geometry & Color Helpers */
bool kinora_rect_contains(kinora_rect_t r, int x, int y);
uint32_t kinora_blend_argb(uint32_t dst, uint32_t src, uint8_t alpha);

/* Software-First 2D Primitives */
void kinora_clear(kinora_surface_t *s, uint32_t color);
void kinora_fill_rect(kinora_surface_t *s, kinora_rect_t r, uint32_t color);
void kinora_draw_rect_outline(kinora_surface_t *s, kinora_rect_t r, uint32_t color, int thickness);
void kinora_fill_rounded_rect(kinora_surface_t *s, kinora_rect_t r, int radius,
                              uint32_t fill_col, uint32_t border_col);
void kinora_fill_circle(kinora_surface_t *s, int cx, int cy, int radius, uint32_t color);
void kinora_draw_progress_bar(kinora_surface_t *s, kinora_rect_t r, int pct,
                              uint32_t track_col, uint32_t fill_col);

/* Crisp Integer-Scaled Font Rendering (scale=1 -> 8x8, scale=2 -> 16x16, scale=3 -> 24x24) */
int kinora_text_width(const char *text, int scale);
void kinora_draw_text(kinora_surface_t *s, int x, int y, const char *text,
                      uint32_t color, int scale);
void kinora_draw_text_clipped(kinora_surface_t *s, kinora_rect_t clip, int x, int y,
                              const char *text, uint32_t color, int scale);

/* High-Level Kinora Widgets */
void kinora_draw_card(kinora_surface_t *s, kinora_rect_t r, const char *title);
void kinora_draw_button(kinora_surface_t *s, kinora_rect_t r, const char *label,
                        bool active, bool accent);
void kinora_draw_toggle(kinora_surface_t *s, int x, int y, bool on);
void kinora_draw_app_header(kinora_surface_t *s, const char *title, const char *subtitle,
                            kinora_rect_t *out_back_btn);

/* Display & Input Backend Abstraction */
kinora_backend_t *kinora_backend_open(kinora_backend_kind_t kind);
void kinora_backend_close(kinora_backend_t *b);
kinora_backend_kind_t kinora_backend_active_kind(const kinora_backend_t *b);
const char *kinora_backend_name(kinora_backend_kind_t kind);
kinora_surface_t *kinora_backend_surface(kinora_backend_t *b);
int kinora_backend_present(kinora_backend_t *b);
int kinora_backend_poll_event(kinora_backend_t *b, kinora_event_t *evt, int timeout_ms);
int kinora_backend_inject_event(kinora_backend_t *b, kinora_event_t evt);
int kinora_backend_dump_ppm(const kinora_backend_t *b, const char *path);

#endif /* KINORA_UI_H */
