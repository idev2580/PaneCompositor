// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <libei.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static uint64_t now_usec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)(ts.tv_nsec / 1000ULL);
}

static struct ei_device *g_pointer_abs = NULL;
static struct ei_device *g_touch = NULL;
static struct ei_device *g_keyboard = NULL;
static bool g_pointer_ready = false;
static bool g_touch_ready = false;
static bool g_keyboard_ready = false;
static struct ei_touch *g_touches[16] = {0};

static void pump_ei(struct ei *ei) {
    ei_dispatch(ei);
    struct ei_event *ev;
    while ((ev = ei_get_event(ei)) != NULL) {
        enum ei_event_type type = ei_event_get_type(ev);
        if (type == EI_EVENT_SEAT_ADDED) {
            struct ei_seat *seat = ei_event_get_seat(ev);
            ei_seat_bind_capabilities(seat, EI_DEVICE_CAP_POINTER, EI_DEVICE_CAP_POINTER_ABSOLUTE,
                                      EI_DEVICE_CAP_BUTTON, EI_DEVICE_CAP_SCROLL,
                                      EI_DEVICE_CAP_KEYBOARD, EI_DEVICE_CAP_TEXT,
                                      EI_DEVICE_CAP_TOUCH, NULL);
        } else if (type == EI_EVENT_DEVICE_ADDED) {
            struct ei_device *dev = ei_event_get_device(ev);
            if (ei_device_has_capability(dev, EI_DEVICE_CAP_POINTER_ABSOLUTE) && !g_pointer_abs) {
                g_pointer_abs = ei_device_ref(dev);
            }
            if (ei_device_has_capability(dev, EI_DEVICE_CAP_TOUCH) && !g_touch) {
                g_touch = ei_device_ref(dev);
            }
            if (ei_device_has_capability(dev, EI_DEVICE_CAP_KEYBOARD) && !g_keyboard) {
                g_keyboard = ei_device_ref(dev);
            }
        } else if (type == EI_EVENT_DEVICE_RESUMED) {
            struct ei_device *dev = ei_event_get_device(ev);
            if (dev == g_pointer_abs)
                g_pointer_ready = true;
            if (dev == g_touch)
                g_touch_ready = true;
            if (dev == g_keyboard)
                g_keyboard_ready = true;
        } else if (type == EI_EVENT_DEVICE_PAUSED) {
            struct ei_device *dev = ei_event_get_device(ev);
            if (dev == g_pointer_abs)
                g_pointer_ready = false;
            if (dev == g_touch)
                g_touch_ready = false;
            if (dev == g_keyboard)
                g_keyboard_ready = false;
        }
        ei_event_unref(ev);
    }
}

static bool wait_ready(struct ei *ei, int timeout_ms) {
    uint64_t start = now_usec() / 1000ULL;
    while (!g_pointer_ready || !g_touch_ready || !g_keyboard_ready) {
        struct pollfd pfd = {.fd = ei_get_fd(ei), .events = POLLIN};
        int elapsed = (int)(now_usec() / 1000ULL - start);
        int rem = timeout_ms - elapsed;
        if (rem <= 0)
            break;
        poll(&pfd, 1, rem > 50 ? 50 : rem);
        pump_ei(ei);
    }
    return g_pointer_ready && g_touch_ready && g_keyboard_ready;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <eis_fd>\n", argv[0]);
        return 2;
    }
    int fd = atoi(argv[1]);
    struct ei *ei = ei_new_sender(NULL);
    if (!ei) {
        fprintf(stderr, "ei_new_sender failed\n");
        return 1;
    }
    ei_configure_name(ei, "pane-42296-ei-driver");
    int rc = ei_setup_backend_fd(ei, fd);
    if (rc < 0) {
        fprintf(stderr, "ei_setup_backend_fd failed: %s\n", strerror(-rc));
        return 1;
    }
    if (!wait_ready(ei, 5000)) {
        fprintf(stderr, "timed out waiting for EI devices (ptr=%d touch=%d kb=%d)\n",
                g_pointer_ready, g_touch_ready, g_keyboard_ready);
        return 1;
    }
    ei_device_start_emulating(g_pointer_abs, 1);
    ei_device_start_emulating(g_touch, 1);
    ei_device_start_emulating(g_keyboard, 1);
    pump_ei(ei);
    printf("READY ptr=%d touch=%d kb=%d\n", g_pointer_ready, g_touch_ready, g_keyboard_ready);
    fflush(stdout);

    char line[256];
    while (fgets(line, sizeof(line), stdin)) {
        pump_ei(ei);
        char cmd[64];
        if (sscanf(line, "%63s", cmd) != 1)
            continue;
        if (strcmp(cmd, "QUIT") == 0) {
            printf("OK QUIT\n");
            fflush(stdout);
            break;
        } else if (strcmp(cmd, "MOVE") == 0) {
            double x = 0, y = 0;
            sscanf(line, "%*s %lf %lf", &x, &y);
            ei_device_pointer_motion_absolute(g_pointer_abs, x, y);
            ei_device_frame(g_pointer_abs, now_usec());
            printf("OK MOVE %.1f %.1f\n", x, y);
        } else if (strcmp(cmd, "BTN") == 0) {
            char which[16];
            int press = 0;
            sscanf(line, "%*s %15s %d", which, &press);
            uint32_t code = (strcmp(which, "right") == 0) ? BTN_RIGHT : BTN_LEFT;
            ei_device_button_button(g_pointer_abs, code, press != 0);
            ei_device_frame(g_pointer_abs, now_usec());
            printf("OK BTN %s %d\n", which, press);
        } else if (strcmp(cmd, "TDOWN") == 0) {
            int id = 0;
            double x = 0, y = 0;
            sscanf(line, "%*s %d %lf %lf", &id, &x, &y);
            if (id >= 0 && id < 16) {
                if (g_touches[id])
                    ei_touch_unref(g_touches[id]);
                g_touches[id] = ei_device_touch_new(g_touch);
                ei_touch_down(g_touches[id], x, y);
                ei_device_frame(g_touch, now_usec());
                printf("OK TDOWN %d %.1f %.1f\n", id, x, y);
            } else {
                printf("ERR TDOWN bad id\n");
            }
        } else if (strcmp(cmd, "TMOVE") == 0) {
            int id = 0;
            double x = 0, y = 0;
            sscanf(line, "%*s %d %lf %lf", &id, &x, &y);
            if (id >= 0 && id < 16 && g_touches[id]) {
                ei_touch_motion(g_touches[id], x, y);
                ei_device_frame(g_touch, now_usec());
                printf("OK TMOVE %d %.1f %.1f\n", id, x, y);
            } else {
                printf("ERR TMOVE no touch\n");
            }
        } else if (strcmp(cmd, "TUP") == 0) {
            int id = 0;
            sscanf(line, "%*s %d", &id);
            if (id >= 0 && id < 16 && g_touches[id]) {
                ei_touch_up(g_touches[id]);
                ei_device_frame(g_touch, now_usec());
                ei_touch_unref(g_touches[id]);
                g_touches[id] = NULL;
                printf("OK TUP %d\n", id);
            } else {
                printf("ERR TUP no touch\n");
            }
        } else if (strcmp(cmd, "TCANCEL") == 0) {
            int id = 0;
            sscanf(line, "%*s %d", &id);
            if (id >= 0 && id < 16 && g_touches[id]) {
                ei_touch_cancel(g_touches[id]);
                ei_device_frame(g_touch, now_usec());
                ei_touch_unref(g_touches[id]);
                g_touches[id] = NULL;
                printf("OK TCANCEL %d\n", id);
            } else {
                printf("ERR TCANCEL no touch\n");
            }
        } else if (strcmp(cmd, "KEY") == 0) {
            uint32_t code = 0;
            int press = 0;
            if (sscanf(line, "%*s %u %d", &code, &press) == 2 && g_keyboard) {
                ei_device_keyboard_key(g_keyboard, code, press != 0);
                ei_device_frame(g_keyboard, now_usec());
                printf("OK KEY %u %d\n", code, press);
            } else {
                printf("ERR KEY bad args or no keyboard\n");
            }
        } else if (strcmp(cmd, "PING") == 0) {
            printf("OK PING\n");
        } else {
            printf("ERR UNKNOWN %s\n", cmd);
        }
        fflush(stdout);
    }
    for (int i = 0; i < 16; ++i) {
        if (g_touches[i])
            ei_touch_unref(g_touches[i]);
    }
    if (g_pointer_abs) {
        ei_device_stop_emulating(g_pointer_abs);
        ei_device_unref(g_pointer_abs);
    }
    if (g_touch) {
        ei_device_stop_emulating(g_touch);
        ei_device_unref(g_touch);
    }
    if (g_keyboard) {
        ei_device_stop_emulating(g_keyboard);
        ei_device_unref(g_keyboard);
    }
    ei_unref(ei);
    return 0;
}
