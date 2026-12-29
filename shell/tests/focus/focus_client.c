// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>

#include "xdg-shell-client-protocol.h"

static struct wl_display *g_display = NULL;
static struct wl_compositor *g_compositor = NULL;
static struct wl_shm *g_shm = NULL;
static struct xdg_wm_base *g_wm_base = NULL;
static struct wl_seat *g_seat = NULL;
static struct wl_keyboard *g_keyboard = NULL;
static struct wl_surface *g_surface = NULL;
static struct xdg_surface *g_xdg_surface = NULL;
static struct xdg_toplevel *g_toplevel = NULL;

static const char *g_app_id = "test.app";
static const char *g_title = "Test Window";
static uint32_t g_color = 0xff3366ccU;
static int g_width = 360;
static int g_height = 240;
static bool g_focused = false;
static bool g_activated = false;
static bool g_running = true;
static bool g_mapped = false;
static FILE *g_log = NULL;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

static void log_event(const char *ev, const char *extra) {
    if (!g_log)
        return;
    fprintf(g_log,
            "{\"t_ms\":%llu,\"pid\":%d,\"app_id\":\"%s\",\"title\":\"%s\",\"event\":\"%s\"%s%s}\n",
            (unsigned long long)now_ms(), getpid(), g_app_id, g_title, ev,
            extra && extra[0] ? "," : "", extra ? extra : "");
    fflush(g_log);
}

static void draw_frame(int width, int height) {
    if (width <= 0)
        width = g_width;
    if (height <= 0)
        height = g_height;
    int stride = width * 4;
    int size = stride * height;
    int fd = memfd_create("pane-focus-client", MFD_CLOEXEC);
    if (fd < 0 || ftruncate(fd, size) < 0) {
        if (fd >= 0)
            close(fd);
        return;
    }
    uint32_t *pixels = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (pixels == MAP_FAILED) {
        close(fd);
        return;
    }
    uint32_t border = g_focused ? 0xffffffffU : 0xff222222U;
    int bw = g_focused ? 8 : 2;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            bool is_border = (x < bw || y < bw || x >= width - bw || y >= height - bw);
            pixels[y * width + x] = is_border ? border : g_color;
        }
    }
    munmap(pixels, (size_t)size);
    struct wl_shm_pool *pool = wl_shm_create_pool(g_shm, fd, size);
    struct wl_buffer *buffer =
        wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_ARGB8888);
    wl_shm_pool_destroy(pool);
    close(fd);
    wl_surface_attach(g_surface, buffer, 0, 0);
    wl_surface_damage_buffer(g_surface, 0, 0, width, height);
    wl_surface_commit(g_surface);
}

static void xdg_wm_base_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener wm_base_listener = {
    .ping = xdg_wm_base_ping,
};

static void xdg_surface_configure(void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
    (void)data;
    xdg_surface_ack_configure(xdg_surface, serial);
    draw_frame(g_width, g_height);
    if (!g_mapped) {
        g_mapped = true;
        log_event("mapped", "");
    }
}

static const struct xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_configure,
};

static void xdg_toplevel_configure(void *data, struct xdg_toplevel *toplevel, int32_t width,
                                   int32_t height, struct wl_array *states) {
    (void)data;
    (void)toplevel;
    if (width > 0)
        g_width = width;
    if (height > 0)
        g_height = height;
    bool act = false;
    uint32_t *st;
    wl_array_for_each(st, states) {
        if (*st == XDG_TOPLEVEL_STATE_ACTIVATED)
            act = true;
    }
    g_activated = act;
    char extra[128];
    snprintf(extra, sizeof(extra), "\"w\":%d,\"h\":%d,\"activated\":%s", g_width, g_height,
             act ? "true" : "false");
    log_event("toplevel_configure", extra);
}

static void xdg_toplevel_close(void *data, struct xdg_toplevel *toplevel) {
    (void)data;
    (void)toplevel;
    log_event("close", "");
    g_running = false;
}

static const struct xdg_toplevel_listener toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

static void kb_keymap(void *data, struct wl_keyboard *kb, uint32_t format, int32_t fd,
                      uint32_t size) {
    (void)data;
    (void)kb;
    (void)format;
    (void)size;
    close(fd);
}

static void kb_enter(void *data, struct wl_keyboard *kb, uint32_t serial,
                     struct wl_surface *surface, struct wl_array *keys) {
    (void)data;
    (void)kb;
    (void)keys;
    if (surface == g_surface) {
        g_focused = true;
        char extra[64];
        snprintf(extra, sizeof(extra), "\"serial\":%u", serial);
        log_event("keyboard_enter", extra);
        draw_frame(g_width, g_height);
    }
}

static void kb_leave(void *data, struct wl_keyboard *kb, uint32_t serial,
                     struct wl_surface *surface) {
    (void)data;
    (void)kb;
    if (surface == g_surface) {
        g_focused = false;
        char extra[64];
        snprintf(extra, sizeof(extra), "\"serial\":%u", serial);
        log_event("keyboard_leave", extra);
        draw_frame(g_width, g_height);
    }
}

static void popup_ready(void *data, struct xdg_surface *surface, uint32_t serial) {
    xdg_surface_ack_configure(surface, serial);
    struct wl_surface *parent = g_surface;
    g_surface = data;
    draw_frame(64, 64);
    g_surface = parent;
}
static const struct xdg_surface_listener popup_listener = {popup_ready};

static void kb_key(void *data, struct wl_keyboard *kb, uint32_t serial, uint32_t time, uint32_t key,
                   uint32_t state) {
    (void)data;
    (void)kb;
    char extra[128];
    snprintf(extra, sizeof(extra), "\"serial\":%u,\"wl_time\":%u,\"key\":%u,\"state\":\"%s\"",
             serial, time, key, state == WL_KEYBOARD_KEY_STATE_PRESSED ? "pressed" : "released");
    log_event("keyboard_key", extra);
    if (!state)
        return;
    // F2 minimizes, F3 disconnects and F4 opens a grabbing popup.
    if (key == 60)
        xdg_toplevel_set_minimized(g_toplevel);
    if (key == 61)
        g_running = false;
    if (key == 62) {
        struct wl_surface *w = wl_compositor_create_surface(g_compositor);
        struct xdg_surface *s = xdg_wm_base_get_xdg_surface(g_wm_base, w);
        xdg_surface_add_listener(s, &popup_listener, w);
        struct xdg_positioner *pos = xdg_wm_base_create_positioner(g_wm_base);
        xdg_positioner_set_size(pos, 64, 64);
        xdg_positioner_set_anchor_rect(pos, 20, 20, 80, 80);
        struct xdg_popup *popup = xdg_surface_get_popup(s, g_xdg_surface, pos);
        xdg_popup_grab(popup, g_seat, serial);
        wl_surface_commit(w);
    }
}
static void kb_modifiers(void *data, struct wl_keyboard *kb, uint32_t serial,
                         uint32_t mods_depressed, uint32_t mods_latched, uint32_t mods_locked,
                         uint32_t group) {
    (void)data;
    (void)kb;
    (void)serial;
    (void)mods_depressed;
    (void)mods_latched;
    (void)mods_locked;
    (void)group;
}
static void kb_repeat_info(void *data, struct wl_keyboard *kb, int32_t rate, int32_t delay) {
    (void)data;
    (void)kb;
    (void)rate;
    (void)delay;
}

static const struct wl_keyboard_listener kb_listener = {
    .keymap = kb_keymap,
    .enter = kb_enter,
    .leave = kb_leave,
    .key = kb_key,
    .modifiers = kb_modifiers,
    .repeat_info = kb_repeat_info,
};

static void touch_down(void *data, struct wl_touch *touch, uint32_t serial, uint32_t time,
                       struct wl_surface *surface, int32_t id, wl_fixed_t x, wl_fixed_t y) {
    log_event("touch_down", "");
}
static void touch_up(void *data, struct wl_touch *touch, uint32_t serial, uint32_t time,
                     int32_t id) {
    log_event("touch_up", "");
}
static void touch_motion(void *data, struct wl_touch *touch, uint32_t time, int32_t id,
                         wl_fixed_t x, wl_fixed_t y) {}
static void touch_frame(void *data, struct wl_touch *touch) {}
static void touch_cancel(void *data, struct wl_touch *touch) {}
static const struct wl_touch_listener touch_listener = {
    .down = touch_down,
    .up = touch_up,
    .motion = touch_motion,
    .frame = touch_frame,
    .cancel = touch_cancel,
};

static void seat_capabilities(void *data, struct wl_seat *seat, uint32_t caps) {
    (void)data;
    static struct wl_touch *touch;
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) && !touch) {
        touch = wl_seat_get_touch(seat);
        wl_touch_add_listener(touch, &touch_listener, NULL);
    }
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !g_keyboard) {
        g_keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(g_keyboard, &kb_listener, NULL);
    }
}
static void seat_name(void *data, struct wl_seat *seat, const char *name) {
    (void)data;
    (void)seat;
    (void)name;
}
static const struct wl_seat_listener seat_listener = {
    .capabilities = seat_capabilities,
    .name = seat_name,
};

static void registry_global(void *data, struct wl_registry *reg, uint32_t id, const char *iface,
                            uint32_t ver) {
    (void)data;
    (void)ver;
    if (strcmp(iface, wl_compositor_interface.name) == 0) {
        g_compositor = wl_registry_bind(reg, id, &wl_compositor_interface, 4);
    } else if (strcmp(iface, wl_shm_interface.name) == 0) {
        g_shm = wl_registry_bind(reg, id, &wl_shm_interface, 1);
    } else if (strcmp(iface, xdg_wm_base_interface.name) == 0) {
        g_wm_base = wl_registry_bind(reg, id, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(g_wm_base, &wm_base_listener, NULL);
    } else if (strcmp(iface, wl_seat_interface.name) == 0) {
        g_seat = wl_registry_bind(reg, id, &wl_seat_interface, 5);
        wl_seat_add_listener(g_seat, &seat_listener, NULL);
    }
}
static void registry_remove(void *data, struct wl_registry *reg, uint32_t id) {
    (void)data;
    (void)reg;
    (void)id;
}
static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_remove,
};

int main(int argc, char **argv) {
    const char *log_path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--app-id") == 0 && i + 1 < argc)
            g_app_id = argv[++i];
        else if (strcmp(argv[i], "--title") == 0 && i + 1 < argc)
            g_title = argv[++i];
        else if (strcmp(argv[i], "--color") == 0 && i + 1 < argc)
            g_color = 0xff000000U | (uint32_t)strtoul(argv[++i], NULL, 16);
        else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc)
            g_width = atoi(argv[++i]);
        else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc)
            g_height = atoi(argv[++i]);
        else if (strcmp(argv[i], "--log") == 0 && i + 1 < argc)
            log_path = argv[++i];
    }
    g_log = log_path ? fopen(log_path, "a") : stdout;
    if (!g_log)
        g_log = stdout;

    g_display = wl_display_connect(NULL);
    if (!g_display) {
        fprintf(stderr, "wl_display_connect failed\n");
        return 1;
    }
    struct wl_registry *reg = wl_display_get_registry(g_display);
    wl_registry_add_listener(reg, &registry_listener, NULL);
    wl_display_roundtrip(g_display);
    if (!g_compositor || !g_shm || !g_wm_base) {
        fprintf(stderr, "missing wayland globals\n");
        return 1;
    }
    g_surface = wl_compositor_create_surface(g_compositor);
    g_xdg_surface = xdg_wm_base_get_xdg_surface(g_wm_base, g_surface);
    xdg_surface_add_listener(g_xdg_surface, &xdg_surface_listener, NULL);
    g_toplevel = xdg_surface_get_toplevel(g_xdg_surface);
    xdg_toplevel_add_listener(g_toplevel, &toplevel_listener, NULL);
    xdg_toplevel_set_app_id(g_toplevel, g_app_id);
    xdg_toplevel_set_title(g_toplevel, g_title);
    wl_surface_commit(g_surface);

    while (g_running && wl_display_dispatch(g_display) != -1) {
    }
    if (g_log && g_log != stdout)
        fclose(g_log);
    wl_display_disconnect(g_display);
    return 0;
}
