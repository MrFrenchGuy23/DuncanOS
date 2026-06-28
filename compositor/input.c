#include "input.h"
#include "seat.h"
#include <duc-log.h>
#include <libinput.h>
#include <stdlib.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_keyboard_group.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_touch.h>
#include <wlr/types/wlr_cursor.h>

static void device_destroy_handler(struct wl_listener *listener, void *data) {
    struct duc_input_device *device = wl_container_of(listener, device, destroy);
    duc_info("Input device removed: %s", device->wlr_device->name ? device->wlr_device->name : "unknown");
    wl_list_remove(&device->link);
    wl_list_remove(&device->destroy.link);
    free(device);
}

static void new_input_handler(struct wl_listener *listener, void *data) {
    struct duc_input_manager *manager = wl_container_of(listener, manager, new_input);
    struct duc_server *server = manager->server;
    struct wlr_input_device *wlr_device = data;

    struct duc_input_device *device = calloc(1, sizeof(struct duc_input_device));
    if (!device) return;
    device->server = server;
    device->wlr_device = wlr_device;
    wl_list_insert(&manager->devices, &device->link);

    device->destroy.notify = device_destroy_handler;
    wl_signal_add(&wlr_device->events.destroy, &device->destroy);

    const char *name = wlr_device->name ? wlr_device->name : "unknown";

    switch (wlr_device->type) {
    case WLR_INPUT_DEVICE_KEYBOARD: {
        struct wlr_keyboard *kb = wlr_keyboard_from_input_device(wlr_device);
        struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        if (ctx) {
            struct xkb_keymap *keymap = xkb_keymap_new_from_names(ctx, NULL,
                XKB_KEYMAP_COMPILE_NO_FLAGS);
            if (keymap) {
                wlr_keyboard_set_keymap(kb, keymap);
                xkb_keymap_unref(keymap);
            }
            xkb_context_unref(ctx);
        }
        wlr_keyboard_set_repeat_info(kb, 25, 600);

        struct wlr_keyboard_group *group = wlr_keyboard_group_create();
        if (group) {
            wlr_keyboard_group_add_keyboard(group, kb);
        }

        wl_signal_add(&kb->events.key, &server->seat->keyboard_key);
        wl_signal_add(&kb->events.modifiers, &server->seat->keyboard_modifiers);

        wlr_seat_set_keyboard(server->wlr_seat, kb);
        duc_info("New keyboard: %s", name);
        break;
    }
    case WLR_INPUT_DEVICE_POINTER: {
        wlr_cursor_attach_input_device(server->seat->cursor, wlr_device);
        duc_info("New pointer: %s", name);
        break;
    }
    case WLR_INPUT_DEVICE_TOUCH: {
        wlr_cursor_attach_input_device(server->seat->cursor, wlr_device);
        duc_info("New touch: %s", name);
        break;
    }
    default:
        duc_info("New input device (type %d): %s", wlr_device->type, name);
        break;
    }
}

struct duc_input_manager *duc_input_manager_create(struct duc_server *server) {
    struct duc_input_manager *manager = calloc(1, sizeof(struct duc_input_manager));
    if (!manager) return NULL;
    manager->server = server;
    wl_list_init(&manager->devices);

    manager->new_input.notify = new_input_handler;
    wl_signal_add(&server->backend->events.new_input, &manager->new_input);

    return manager;
}

void duc_input_manager_destroy(struct duc_input_manager *manager) {
    if (!manager) return;
    wl_list_remove(&manager->new_input.link);
    struct duc_input_device *dev, *tmp;
    wl_list_for_each_safe(dev, tmp, &manager->devices, link) {
        wl_list_remove(&dev->link);
        wl_list_remove(&dev->destroy.link);
        free(dev);
    }
    free(manager);
}
