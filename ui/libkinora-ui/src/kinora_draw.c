#include "../include/kinora_ui.h"
#include "font8x8.h"

#include <stdlib.h>
#include <string.h>

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool clip_rect(const kinora_surface_t *s, kinora_rect_t r, kinora_rect_t *out) {
    if (!s || !s->pixels || r.w <= 0 || r.h <= 0) return false;
    int x0 = clamp_i(r.x, 0, s->width);
    int y0 = clamp_i(r.y, 0, s->height);
    int x1 = clamp_i(r.x + r.w, 0, s->width);
    int y1 = clamp_i(r.y + r.h, 0, s->height);
    if (x1 <= x0 || y1 <= y0) return false;
    out->x = x0;
    out->y = y0;
    out->w = x1 - x0;
    out->h = y1 - y0;
    return true;
}

kinora_surface_t *kinora_surface_create(int width, int height) {
    if (width <= 0 || height <= 0) return NULL;
    kinora_surface_t *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->width = width;
    s->height = height;
    s->stride_px = width;
    s->pixels = calloc((size_t)width * (size_t)height, sizeof(uint32_t));
    if (!s->pixels) {
        free(s);
        return NULL;
    }
    s->owns_pixels = true;
    kinora_damage_all(s);
    return s;
}

void kinora_surface_destroy(kinora_surface_t *s) {
    if (!s) return;
    if (s->owns_pixels) free(s->pixels);
    free(s);
}

void kinora_damage_rect(kinora_surface_t *s, kinora_rect_t r) {
    kinora_rect_t c;
    if (!clip_rect(s, r, &c)) return;
    if (!s->has_dirty) {
        s->dirty = c;
        s->has_dirty = true;
        return;
    }
    int x0 = s->dirty.x < c.x ? s->dirty.x : c.x;
    int y0 = s->dirty.y < c.y ? s->dirty.y : c.y;
    int dx1 = s->dirty.x + s->dirty.w;
    int cx1 = c.x + c.w;
    int dy1 = s->dirty.y + s->dirty.h;
    int cy1 = c.y + c.h;
    int x1 = dx1 > cx1 ? dx1 : cx1;
    int y1 = dy1 > cy1 ? dy1 : cy1;
    s->dirty.x = x0;
    s->dirty.y = y0;
    s->dirty.w = x1 - x0;
    s->dirty.h = y1 - y0;
}

void kinora_damage_all(kinora_surface_t *s) {
    if (!s) return;
    s->dirty.x = 0;
    s->dirty.y = 0;
    s->dirty.w = s->width;
    s->dirty.h = s->height;
    s->has_dirty = true;
}

void kinora_clear_damage(kinora_surface_t *s) {
    if (!s) return;
    s->has_dirty = false;
    s->dirty.x = 0;
    s->dirty.y = 0;
    s->dirty.w = 0;
    s->dirty.h = 0;
}

bool kinora_rect_contains(kinora_rect_t r, int x, int y) {
    return x >= r.x && y >= r.y && x < (r.x + r.w) && y < (r.y + r.h);
}

uint32_t kinora_blend_argb(uint32_t dst, uint32_t src, uint8_t alpha) {
    if (alpha == 0) return dst;
    if (alpha == 255) return src | 0xFF000000U;
    uint32_t inv = 255U - alpha;
    uint32_t r = (((src >> 16) & 0xFFU) * alpha + ((dst >> 16) & 0xFFU) * inv) / 255U;
    uint32_t g = (((src >> 8) & 0xFFU) * alpha + ((dst >> 8) & 0xFFU) * inv) / 255U;
    uint32_t b = ((src & 0xFFU) * alpha + (dst & 0xFFU) * inv) / 255U;
    return 0xFF000000U | (r << 16) | (g << 8) | b;
}

static inline void put_px(kinora_surface_t *s, int x, int y, uint32_t color) {
    if ((unsigned)x < (unsigned)s->width && (unsigned)y < (unsigned)s->height) {
        s->pixels[y * s->stride_px + x] = color;
    }
}

void kinora_clear(kinora_surface_t *s, uint32_t color) {
    if (!s || !s->pixels) return;
    kinora_fill_rect(s, (kinora_rect_t){0, 0, s->width, s->height}, color);
}

void kinora_fill_rect(kinora_surface_t *s, kinora_rect_t r, uint32_t color) {
    kinora_rect_t c;
    if (!clip_rect(s, r, &c)) return;
    for (int y = c.y; y < c.y + c.h; y++) {
        uint32_t *row = &s->pixels[y * s->stride_px + c.x];
        for (int x = 0; x < c.w; x++) row[x] = color;
    }
    kinora_damage_rect(s, c);
}

void kinora_draw_rect_outline(kinora_surface_t *s, kinora_rect_t r, uint32_t color, int thickness) {
    if (thickness <= 0 || r.w <= 0 || r.h <= 0) return;
    kinora_fill_rect(s, (kinora_rect_t){r.x, r.y, r.w, thickness}, color);
    kinora_fill_rect(s, (kinora_rect_t){r.x, r.y + r.h - thickness, r.w, thickness}, color);
    kinora_fill_rect(s, (kinora_rect_t){r.x, r.y, thickness, r.h}, color);
    kinora_fill_rect(s, (kinora_rect_t){r.x + r.w - thickness, r.y, thickness, r.h}, color);
}

static bool point_in_rounded(int px, int py, int w, int h, int rad) {
    if (rad <= 0) return true;
    int cx = -1, cy = -1;
    if (px < rad && py < rad) { cx = rad - 1; cy = rad - 1; }
    else if (px >= w - rad && py < rad) { cx = w - rad; cy = rad - 1; }
    else if (px < rad && py >= h - rad) { cx = rad - 1; cy = h - rad; }
    else if (px >= w - rad && py >= h - rad) { cx = w - rad; cy = h - rad; }
    if (cx < 0) return true;
    int dx = px - cx;
    int dy = py - cy;
    return (dx * dx + dy * dy) <= (rad * rad);
}

void kinora_fill_rounded_rect(kinora_surface_t *s, kinora_rect_t r, int radius,
                              uint32_t fill_col, uint32_t border_col) {
    if (!s || !s->pixels || r.w <= 0 || r.h <= 0) return;
    int max_rad = (r.w < r.h ? r.w : r.h) / 2;
    if (radius > max_rad) radius = max_rad;
    if (radius < 0) radius = 0;

    bool has_border = (border_col != 0 && border_col != fill_col);
    for (int ly = 0; ly < r.h; ly++) {
        int gy = r.y + ly;
        if ((unsigned)gy >= (unsigned)s->height) continue;
        for (int lx = 0; lx < r.w; lx++) {
            int gx = r.x + lx;
            if ((unsigned)gx >= (unsigned)s->width) continue;
            if (!point_in_rounded(lx, ly, r.w, r.h, radius)) continue;

            bool on_edge = false;
            if (has_border) {
                if (lx == 0 || ly == 0 || lx == r.w - 1 || ly == r.h - 1 ||
                    !point_in_rounded(lx - 1, ly, r.w, r.h, radius) ||
                    !point_in_rounded(lx + 1, ly, r.w, r.h, radius) ||
                    !point_in_rounded(lx, ly - 1, r.w, r.h, radius) ||
                    !point_in_rounded(lx, ly + 1, r.w, r.h, radius)) {
                    on_edge = true;
                }
            }
            s->pixels[gy * s->stride_px + gx] = on_edge ? border_col : fill_col;
        }
    }
    kinora_damage_rect(s, r);
}

void kinora_fill_circle(kinora_surface_t *s, int cx, int cy, int radius, uint32_t color) {
    if (!s || !s->pixels || radius <= 0) return;
    int r2 = radius * radius;
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= r2) {
                put_px(s, cx + dx, cy + dy, color);
            }
        }
    }
    kinora_damage_rect(s, (kinora_rect_t){cx - radius, cy - radius, radius * 2 + 1, radius * 2 + 1});
}

void kinora_draw_progress_bar(kinora_surface_t *s, kinora_rect_t r, int pct,
                              uint32_t track_col, uint32_t fill_col) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int rad = r.h / 2;
    kinora_fill_rounded_rect(s, r, rad, track_col, KINORA_COL_BORDER);
    int fw = (r.w * pct) / 100;
    if (fw > 2) {
        kinora_fill_rounded_rect(s, (kinora_rect_t){r.x, r.y, fw, r.h}, rad, fill_col, 0);
    }
}

int kinora_text_width(const char *text, int scale) {
    if (!text || scale <= 0) return 0;
    return (int)strlen(text) * 8 * scale;
}

void kinora_draw_text_clipped(kinora_surface_t *s, kinora_rect_t clip, int x, int y,
                              const char *text, uint32_t color, int scale) {
    if (!s || !s->pixels || !text || scale <= 0) return;
    kinora_rect_t c;
    if (!clip_rect(s, clip, &c)) return;

    int adv = 8 * scale;
    int cx = x;
    for (const char *p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 0x20 || ch > 0x7E) ch = '?';
        const uint8_t *glyph = kinora_font8x8[ch - 0x20];
        for (int row = 0; row < 8; row++) {
            uint8_t bits = glyph[row];
            if (!bits) continue;
            for (int col = 0; col < 8; col++) {
                if (!(bits & (0x80U >> col))) continue;
                for (int sy = 0; sy < scale; sy++) {
                    int py = y + row * scale + sy;
                    if (py < c.y || py >= c.y + c.h) continue;
                    for (int sx = 0; sx < scale; sx++) {
                        int px = cx + col * scale + sx;
                        if (px >= c.x && px < c.x + c.w) {
                            s->pixels[py * s->stride_px + px] = color;
                        }
                    }
                }
            }
        }
        cx += adv;
    }
    kinora_damage_rect(s, c);
}

void kinora_draw_text(kinora_surface_t *s, int x, int y, const char *text,
                      uint32_t color, int scale) {
    if (!s || !text || scale <= 0) return;
    kinora_rect_t clip = {0, 0, s->width, s->height};
    kinora_draw_text_clipped(s, clip, x, y, text, color, scale);
}

void kinora_draw_card(kinora_surface_t *s, kinora_rect_t r, const char *title) {
    kinora_fill_rounded_rect(s, r, 12, KINORA_COL_CARD, KINORA_COL_BORDER);
    if (title && title[0]) {
        kinora_draw_text(s, r.x + 16, r.y + 14, title, KINORA_COL_CYAN, 2);
    }
}

void kinora_draw_button(kinora_surface_t *s, kinora_rect_t r, const char *label,
                        bool active, bool accent) {
    uint32_t fill = accent ? KINORA_COL_CYAN : (active ? KINORA_COL_COBALT : KINORA_COL_SURFACE);
    uint32_t text_col = accent ? KINORA_COL_BLACK : KINORA_COL_TEXT;
    uint32_t border = (accent || active) ? fill : KINORA_COL_BORDER;
    kinora_fill_rounded_rect(s, r, 10, fill, border);
    if (label && label[0]) {
        int tw = kinora_text_width(label, 2);
        int tx = r.x + (r.w - tw) / 2;
        int ty = r.y + (r.h - 16) / 2;
        kinora_draw_text_clipped(s, r, tx, ty, label, text_col, 2);
    }
}

void kinora_draw_toggle(kinora_surface_t *s, int x, int y, bool on) {
    kinora_rect_t track = {x, y, 56, 30};
    uint32_t col = on ? KINORA_COL_CYAN : KINORA_COL_SURFACE;
    kinora_fill_rounded_rect(s, track, 15, col, on ? col : KINORA_COL_BORDER);
    int kx = on ? (x + 41) : (x + 15);
    kinora_fill_circle(s, kx, y + 15, 10, on ? KINORA_COL_BLACK : KINORA_COL_MUTED);
}

void kinora_draw_app_header(kinora_surface_t *s, const char *title, const char *subtitle,
                            kinora_rect_t *out_back_btn) {
    kinora_fill_rect(s, (kinora_rect_t){0, 42, s->width, 72}, KINORA_COL_SURFACE);
    kinora_fill_rect(s, (kinora_rect_t){0, 113, s->width, 1}, KINORA_COL_BORDER);

    kinora_rect_t back = {14, 54, 72, 46};
    kinora_draw_button(s, back, "< Back", false, false);
    if (out_back_btn) *out_back_btn = back;

    if (title) kinora_draw_text(s, 100, 56, title, KINORA_COL_TEXT, 2);
    if (subtitle) kinora_draw_text(s, 100, 82, subtitle, KINORA_COL_MUTED, 1);
}
