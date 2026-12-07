#define _POSIX_C_SOURCE 200809L
#include "../include/kinora_ui.h"

#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define MAX_EVDEV_FDS 8
#define MAX_EVT_QUEUE 32

typedef struct {
    int fd;
    bool is_touch;
    int abs_min_x, abs_max_x;
    int abs_min_y, abs_max_y;
    int cur_x, cur_y;
    bool touch_down;
} evdev_dev_t;

struct kinora_backend {
    kinora_backend_kind_t kind;
    kinora_surface_t *surface;

    /* DRM dumb buffer state */
    int drm_fd;
    uint32_t drm_fb_id;
    uint32_t drm_handle;
    uint32_t drm_pitch;
    uint64_t drm_size;
    uint8_t *drm_map;

    /* fbdev state */
    int fb_fd;
    uint8_t *fb_map;
    size_t fb_map_size;
    uint32_t fb_line_len;
    uint32_t fb_bpp;
    int fb_w;
    int fb_h;

    /* Input devices & synthetic queue */
    evdev_dev_t devs[MAX_EVDEV_FDS];
    int dev_count;
    kinora_event_t queue[MAX_EVT_QUEUE];
    int q_head;
    int q_tail;
};

const char *kinora_backend_name(kinora_backend_kind_t kind) {
    switch (kind) {
        case KINORA_BACKEND_DRM: return "drm-dumb";
        case KINORA_BACKEND_FBDEV: return "fbdev";
        case KINORA_BACKEND_HEADLESS: return "headless";
        case KINORA_BACKEND_AUTO:
        default: return "auto";
    }
}

static bool test_bit(const uint8_t *bits, int bit) {
    return (bits[bit / 8] & (1U << (bit % 8))) != 0;
}

static void scan_evdev(kinora_backend_t *b) {
    for (int i = 0; i < 16 && b->dev_count < MAX_EVDEV_FDS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;

        uint8_t evbits[(EV_MAX + 7) / 8] = {0};
        if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) < 0) {
            close(fd);
            continue;
        }

        evdev_dev_t *dev = &b->devs[b->dev_count];
        memset(dev, 0, sizeof(*dev));
        dev->fd = fd;
        dev->abs_max_x = KINORA_SCREEN_W - 1;
        dev->abs_max_y = KINORA_SCREEN_H - 1;

        if (test_bit(evbits, EV_ABS)) {
            struct input_absinfo ax, ay;
            if (ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) == 0 &&
                ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) == 0 &&
                ax.maximum > ax.minimum && ay.maximum > ay.minimum) {
                dev->is_touch = true;
                dev->abs_min_x = ax.minimum;
                dev->abs_max_x = ax.maximum;
                dev->abs_min_y = ay.minimum;
                dev->abs_max_y = ay.maximum;
            } else if (ioctl(fd, EVIOCGABS(ABS_X), &ax) == 0 &&
                       ioctl(fd, EVIOCGABS(ABS_Y), &ay) == 0 &&
                       ax.maximum > ax.minimum && ay.maximum > ay.minimum) {
                dev->is_touch = true;
                dev->abs_min_x = ax.minimum;
                dev->abs_max_x = ax.maximum;
                dev->abs_min_y = ay.minimum;
                dev->abs_max_y = ay.maximum;
            }
        }
        b->dev_count++;
    }
}

static int try_open_drm(kinora_backend_t *b) {
    int fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (fd < 0) return -1;

    struct drm_mode_card_res res;
    memset(&res, 0, sizeof(res));
    if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0 ||
        res.count_connectors == 0 || res.count_crtcs == 0) {
        close(fd);
        return -1;
    }

    uint32_t *conns = calloc(res.count_connectors, sizeof(uint32_t));
    uint32_t *crtcs = calloc(res.count_crtcs, sizeof(uint32_t));
    if (!conns || !crtcs) {
        free(conns);
        free(crtcs);
        close(fd);
        return -1;
    }
    res.connector_id_ptr = (uint64_t)(uintptr_t)conns;
    res.crtc_id_ptr = (uint64_t)(uintptr_t)crtcs;
    res.count_fbs = 0;
    res.count_encoders = 0;

    if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) {
        free(conns);
        free(crtcs);
        close(fd);
        return -1;
    }

    uint32_t chosen_conn = 0;
    struct drm_mode_modeinfo mode;
    memset(&mode, 0, sizeof(mode));

    for (uint32_t i = 0; i < res.count_connectors; i++) {
        struct drm_mode_get_connector conn;
        memset(&conn, 0, sizeof(conn));
        conn.connector_id = conns[i];
        if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) < 0) continue;
        if (conn.connection == 1 && conn.count_modes > 0) {
            struct drm_mode_modeinfo *modes = calloc(conn.count_modes, sizeof(*modes));
            if (modes) {
                conn.modes_ptr = (uint64_t)(uintptr_t)modes;
                conn.count_props = 0;
                conn.count_encoders = 0;
                if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &conn) == 0) {
                    chosen_conn = conns[i];
                    mode = modes[0];
                }
                free(modes);
                if (chosen_conn) break;
            }
        }
    }

    uint32_t crtc_id = crtcs[0];
    free(conns);
    free(crtcs);
    if (!chosen_conn || mode.hdisplay == 0 || mode.vdisplay == 0) {
        close(fd);
        return -1;
    }

    struct drm_mode_create_dumb creq;
    memset(&creq, 0, sizeof(creq));
    creq.width = mode.hdisplay;
    creq.height = mode.vdisplay;
    creq.bpp = 32;
    if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &creq) < 0) {
        close(fd);
        return -1;
    }

    struct drm_mode_fb_cmd fbcmd;
    memset(&fbcmd, 0, sizeof(fbcmd));
    fbcmd.width = creq.width;
    fbcmd.height = creq.height;
    fbcmd.pitch = creq.pitch;
    fbcmd.bpp = 32;
    fbcmd.depth = 24;
    fbcmd.handle = creq.handle;
    if (ioctl(fd, DRM_IOCTL_MODE_ADDFB, &fbcmd) < 0) {
        close(fd);
        return -1;
    }

    struct drm_mode_map_dumb mreq;
    memset(&mreq, 0, sizeof(mreq));
    mreq.handle = creq.handle;
    if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &mreq) < 0) {
        close(fd);
        return -1;
    }

    uint8_t *map = mmap(NULL, creq.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)mreq.offset);
    if (map == MAP_FAILED) {
        close(fd);
        return -1;
    }

    struct drm_mode_crtc crtc;
    memset(&crtc, 0, sizeof(crtc));
    crtc.crtc_id = crtc_id;
    crtc.fb_id = fbcmd.fb_id;
    crtc.set_connectors_ptr = (uint64_t)(uintptr_t)&chosen_conn;
    crtc.count_connectors = 1;
    crtc.mode = mode;
    crtc.mode_valid = 1;
    if (ioctl(fd, DRM_IOCTL_MODE_SETCRTC, &crtc) < 0) {
        munmap(map, creq.size);
        close(fd);
        return -1;
    }

    b->drm_fd = fd;
    b->drm_fb_id = fbcmd.fb_id;
    b->drm_handle = creq.handle;
    b->drm_pitch = creq.pitch;
    b->drm_size = creq.size;
    b->drm_map = map;
    b->kind = KINORA_BACKEND_DRM;
    return 0;
}

static int try_open_fbdev(kinora_backend_t *b) {
    const char *cands[] = {"/dev/fb0", "/dev/graphics/fb0"};
    int fd = -1;
    for (size_t i = 0; i < 2; i++) {
        fd = open(cands[i], O_RDWR | O_CLOEXEC);
        if (fd >= 0) break;
    }
    if (fd < 0) return -1;

    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &vinfo) < 0 ||
        ioctl(fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        close(fd);
        return -1;
    }
    if (vinfo.bits_per_pixel != 32 && vinfo.bits_per_pixel != 16) {
        close(fd);
        return -1;
    }
    size_t map_sz = finfo.smem_len;
    if (map_sz == 0) {
        map_sz = (size_t)finfo.line_length * (size_t)vinfo.yres;
    }
    uint8_t *map = mmap(NULL, map_sz, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) {
        close(fd);
        return -1;
    }

    b->fb_fd = fd;
    b->fb_map = map;
    b->fb_map_size = map_sz;
    b->fb_line_len = finfo.line_length;
    b->fb_bpp = vinfo.bits_per_pixel;
    b->fb_w = (int)vinfo.xres;
    b->fb_h = (int)vinfo.yres;
    b->kind = KINORA_BACKEND_FBDEV;
    return 0;
}

kinora_backend_t *kinora_backend_open(kinora_backend_kind_t kind) {
    kinora_backend_t *b = calloc(1, sizeof(*b));
    if (!b) return NULL;
    b->drm_fd = -1;
    b->fb_fd = -1;
    b->surface = kinora_surface_create(KINORA_SCREEN_W, KINORA_SCREEN_H);
    if (!b->surface) {
        free(b);
        return NULL;
    }

    const char *env_kind = getenv("KINORA_BACKEND");
    if (kind == KINORA_BACKEND_AUTO && env_kind) {
        if (strcmp(env_kind, "headless") == 0) kind = KINORA_BACKEND_HEADLESS;
        else if (strcmp(env_kind, "fbdev") == 0) kind = KINORA_BACKEND_FBDEV;
        else if (strcmp(env_kind, "drm") == 0) kind = KINORA_BACKEND_DRM;
    }

    bool ok = false;
    if (kind == KINORA_BACKEND_HEADLESS) {
        b->kind = KINORA_BACKEND_HEADLESS;
        ok = true;
    } else if (kind == KINORA_BACKEND_DRM) {
        ok = (try_open_drm(b) == 0);
    } else if (kind == KINORA_BACKEND_FBDEV) {
        ok = (try_open_fbdev(b) == 0);
    } else {
        if (try_open_drm(b) == 0) ok = true;
        else if (try_open_fbdev(b) == 0) ok = true;
    }

    if (!ok) {
        kinora_surface_destroy(b->surface);
        free(b);
        return NULL;
    }

    if (b->kind != KINORA_BACKEND_HEADLESS) {
        scan_evdev(b);
    }
    return b;
}

void kinora_backend_close(kinora_backend_t *b) {
    if (!b) return;
    for (int i = 0; i < b->dev_count; i++) {
        if (b->devs[i].fd >= 0) close(b->devs[i].fd);
    }
    if (b->drm_map) munmap(b->drm_map, b->drm_size);
    if (b->drm_fd >= 0) close(b->drm_fd);
    if (b->fb_map) munmap(b->fb_map, b->fb_map_size);
    if (b->fb_fd >= 0) close(b->fb_fd);
    kinora_surface_destroy(b->surface);
    free(b);
}

kinora_backend_kind_t kinora_backend_active_kind(const kinora_backend_t *b) {
    return b ? b->kind : KINORA_BACKEND_HEADLESS;
}

kinora_surface_t *kinora_backend_surface(kinora_backend_t *b) {
    return b ? b->surface : NULL;
}

int kinora_backend_present(kinora_backend_t *b) {
    if (!b || !b->surface) return -1;
    if (!b->surface->has_dirty) return 0;
    kinora_rect_t d = b->surface->dirty;

    if (b->kind == KINORA_BACKEND_DRM && b->drm_map) {
        for (int y = d.y; y < d.y + d.h; y++) {
            uint32_t *dst = (uint32_t *)(b->drm_map + (size_t)y * b->drm_pitch) + d.x;
            const uint32_t *src = &b->surface->pixels[y * b->surface->stride_px + d.x];
            memcpy(dst, src, (size_t)d.w * sizeof(uint32_t));
        }
        struct drm_mode_fb_dirty_cmd dirty_cmd;
        memset(&dirty_cmd, 0, sizeof(dirty_cmd));
        dirty_cmd.fb_id = b->drm_fb_id;
        (void)ioctl(b->drm_fd, DRM_IOCTL_MODE_DIRTYFB, &dirty_cmd);
    } else if (b->kind == KINORA_BACKEND_FBDEV && b->fb_map) {
        int max_w = b->fb_w < b->surface->width ? b->fb_w : b->surface->width;
        int max_h = b->fb_h < b->surface->height ? b->fb_h : b->surface->height;
        int x1 = (d.x + d.w) < max_w ? (d.x + d.w) : max_w;
        int y1 = (d.y + d.h) < max_h ? (d.y + d.h) : max_h;
        for (int y = d.y; y < y1; y++) {
            const uint32_t *src = &b->surface->pixels[y * b->surface->stride_px + d.x];
            if (b->fb_bpp == 32 && x1 > d.x) {
                uint32_t *dst = (uint32_t *)(b->fb_map + (size_t)y * b->fb_line_len) + d.x;
                memcpy(dst, src, (size_t)(x1 - d.x) * sizeof(uint32_t));
            } else if (b->fb_bpp == 16 && x1 > d.x) {
                uint16_t *dst = (uint16_t *)(b->fb_map + (size_t)y * b->fb_line_len) + d.x;
                for (int x = 0; x < (x1 - d.x); x++) {
                    uint32_t p = src[x];
                    dst[x] = (uint16_t)((((p >> 19) & 0x1FU) << 11) |
                                        (((p >> 10) & 0x3FU) << 5) |
                                        ((p >> 3) & 0x1FU));
                }
            }
        }
    }

    kinora_clear_damage(b->surface);
    return 0;
}

int kinora_backend_inject_event(kinora_backend_t *b, kinora_event_t evt) {
    if (!b) return -1;
    int next = (b->q_tail + 1) % MAX_EVT_QUEUE;
    if (next == b->q_head) return -1;
    b->queue[b->q_tail] = evt;
    b->q_tail = next;
    return 0;
}

static kinora_key_t map_linux_key(uint16_t code) {
    switch (code) {
        case KEY_HOMEPAGE:
        case KEY_HOME: return KINORA_KEY_HOME;
        case KEY_BACK:
        case KEY_ESC: return KINORA_KEY_BACK;
        case KEY_APPSELECT:
        case KEY_MENU: return KINORA_KEY_RECENTS;
        case KEY_POWER: return KINORA_KEY_POWER;
        case KEY_VOLUMEUP: return KINORA_KEY_VOL_UP;
        case KEY_VOLUMEDOWN: return KINORA_KEY_VOL_DOWN;
        default: return KINORA_KEY_NONE;
    }
}

static int scale_axis(int val, int min_v, int max_v, int target) {
    if (max_v <= min_v) return 0;
    int out = (int)(((int64_t)(val - min_v) * (target - 1)) / (max_v - min_v));
    if (out < 0) out = 0;
    if (out >= target) out = target - 1;
    return out;
}

int kinora_backend_poll_event(kinora_backend_t *b, kinora_event_t *evt, int timeout_ms) {
    if (!b || !evt) return -1;
    memset(evt, 0, sizeof(*evt));

    if (b->q_head != b->q_tail) {
        *evt = b->queue[b->q_head];
        b->q_head = (b->q_head + 1) % MAX_EVT_QUEUE;
        return 1;
    }
    if (b->dev_count == 0) return 0;

    struct pollfd pfds[MAX_EVDEV_FDS];
    for (int i = 0; i < b->dev_count; i++) {
        pfds[i].fd = b->devs[i].fd;
        pfds[i].events = POLLIN;
        pfds[i].revents = 0;
    }
    int rc = poll(pfds, (nfds_t)b->dev_count, timeout_ms);
    if (rc <= 0) return 0;

    for (int i = 0; i < b->dev_count; i++) {
        if (!(pfds[i].revents & POLLIN)) continue;
        struct input_event ie;
        while (read(b->devs[i].fd, &ie, sizeof(ie)) == (ssize_t)sizeof(ie)) {
            evdev_dev_t *d = &b->devs[i];
            if (ie.type == EV_ABS) {
                if (ie.code == ABS_MT_POSITION_X || ie.code == ABS_X) {
                    d->cur_x = scale_axis(ie.value, d->abs_min_x, d->abs_max_x, KINORA_SCREEN_W);
                } else if (ie.code == ABS_MT_POSITION_Y || ie.code == ABS_Y) {
                    d->cur_y = scale_axis(ie.value, d->abs_min_y, d->abs_max_y, KINORA_SCREEN_H);
                } else if (ie.code == ABS_MT_TRACKING_ID) {
                    if (ie.value >= 0 && !d->touch_down) {
                        d->touch_down = true;
                        kinora_backend_inject_event(b, (kinora_event_t){
                            .type = KINORA_EVT_TOUCH_DOWN, .x = d->cur_x, .y = d->cur_y
                        });
                    } else if (ie.value < 0 && d->touch_down) {
                        d->touch_down = false;
                        kinora_backend_inject_event(b, (kinora_event_t){
                            .type = KINORA_EVT_TOUCH_UP, .x = d->cur_x, .y = d->cur_y
                        });
                    }
                }
            } else if (ie.type == EV_KEY) {
                if (ie.code == BTN_TOUCH) {
                    if (ie.value && !d->touch_down) {
                        d->touch_down = true;
                        kinora_backend_inject_event(b, (kinora_event_t){
                            .type = KINORA_EVT_TOUCH_DOWN, .x = d->cur_x, .y = d->cur_y
                        });
                    } else if (!ie.value && d->touch_down) {
                        d->touch_down = false;
                        kinora_backend_inject_event(b, (kinora_event_t){
                            .type = KINORA_EVT_TOUCH_UP, .x = d->cur_x, .y = d->cur_y
                        });
                    }
                } else {
                    kinora_key_t k = map_linux_key(ie.code);
                    if (k != KINORA_KEY_NONE) {
                        kinora_backend_inject_event(b, (kinora_event_t){
                            .type = ie.value ? KINORA_EVT_KEY_DOWN : KINORA_EVT_KEY_UP,
                            .key = k
                        });
                    }
                }
            } else if (ie.type == EV_SYN && ie.code == SYN_REPORT && d->touch_down) {
                kinora_backend_inject_event(b, (kinora_event_t){
                    .type = KINORA_EVT_TOUCH_MOVE, .x = d->cur_x, .y = d->cur_y
                });
            }
        }
    }

    if (b->q_head != b->q_tail) {
        *evt = b->queue[b->q_head];
        b->q_head = (b->q_head + 1) % MAX_EVT_QUEUE;
        return 1;
    }
    return 0;
}

int kinora_backend_dump_ppm(const kinora_backend_t *b, const char *path) {
    if (!b || !b->surface || !b->surface->pixels || !path) return -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", b->surface->width, b->surface->height);
    for (int y = 0; y < b->surface->height; y++) {
        const uint32_t *row = &b->surface->pixels[y * b->surface->stride_px];
        for (int x = 0; x < b->surface->width; x++) {
            uint32_t p = row[x];
            uint8_t rgb[3] = {
                (uint8_t)((p >> 16) & 0xFFU),
                (uint8_t)((p >> 8) & 0xFFU),
                (uint8_t)(p & 0xFFU)
            };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    return 0;
}
