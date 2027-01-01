#include <ctype.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/wpm_state_changed.h>
#include <zmk/battery.h>
#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/keymap.h>
#include <zmk/usb.h>
#include <zmk/wpm.h>

#include "screen.h"

LV_IMG_DECLARE(bg_light03);

LV_IMG_DECLARE(digit_0);
LV_IMG_DECLARE(digit_1);
LV_IMG_DECLARE(digit_2);
LV_IMG_DECLARE(digit_3);
LV_IMG_DECLARE(digit_4);
LV_IMG_DECLARE(digit_5);
LV_IMG_DECLARE(digit_6);
LV_IMG_DECLARE(digit_7);
LV_IMG_DECLARE(digit_8);
LV_IMG_DECLARE(digit_9);

LV_IMG_DECLARE(profile_0);
LV_IMG_DECLARE(profile_1);
LV_IMG_DECLARE(profile_2);
LV_IMG_DECLARE(profile_3);
LV_IMG_DECLARE(profile_4);
LV_IMG_DECLARE(profile_5);

LV_IMG_DECLARE(layer_b);
LV_IMG_DECLARE(layer_l);
LV_IMG_DECLARE(layer_r);
LV_IMG_DECLARE(layer_s);

LV_IMG_DECLARE(bat_up);
LV_IMG_DECLARE(bat_down);
LV_IMG_DECLARE(bat_idle);

LV_IMG_DECLARE(bat_cell_0);
LV_IMG_DECLARE(bat_cell_1);
LV_IMG_DECLARE(bat_cell_2);
LV_IMG_DECLARE(bat_cell_3);
LV_IMG_DECLARE(bat_cell_4);

LV_IMG_DECLARE(out_bt);
LV_IMG_DECLARE(out_usb);

static const lv_img_dsc_t *digits[10] = {
    &digit_0, &digit_1, &digit_2, &digit_3, &digit_4,
    &digit_5, &digit_6, &digit_7, &digit_8, &digit_9,
};

static const lv_img_dsc_t *profiles[6] = {
    &profile_0, &profile_1, &profile_2, &profile_3, &profile_4, &profile_5,
};

static const lv_img_dsc_t *bat_cells[5] = {
    &bat_cell_0, &bat_cell_1, &bat_cell_2, &bat_cell_3, &bat_cell_4,
};

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

static const lv_img_dsc_t *resolve_layer_img(const struct status_state *state) {
    if (state->layer_label != NULL && state->layer_label[0] != '\0') {
        char c = (char)toupper((unsigned char)state->layer_label[0]);
        if (c == 'L') {
            return &layer_l;
        }
        if (c == 'R') {
            return &layer_r;
        }
        if (c == 'S') {
            return &layer_s;
        }
        if (c == 'B' || c == 'D') {
            return &layer_b;
        }
    }
    switch (state->layer_index) {
    case 1:
        return &layer_l;
    case 2:
        return &layer_r;
    case 3:
        return &layer_s;
    default:
        return &layer_b;
    }
}

static void draw_wpm_track(lv_obj_t *canvas, const struct status_state *state) {
    lv_draw_line_dsc_t line_dsc;
    init_line_dsc(&line_dsc, LVGL_FOREGROUND, 2);

    int max = CONFIG_NICE_VIEW_LIGHT03_WPM_MAX;
    if (max <= 0) {
        max = 100;
    }

    const int x_start = 81;
    const int width = 47; /* x: 81 .. 128 */
    const int baseline_y = 33;
    const int max_h = 17; /* y: 16 .. 33 */

    lv_point_t points[10];
    for (int i = 0; i < 10; i++) {
        int val = state->wpm[i];
        if (val < 0) {
            val = 0;
        }
        if (val > max) {
            val = max;
        }
        points[i].x = x_start + (i * width + 4) / 9;
        points[i].y = baseline_y - (val * max_h) / max;
    }

    canvas_draw_line(canvas, points, 10, &line_dsc);
}

static void draw_screen(lv_obj_t *canvas, const struct status_state *state) {
    lv_draw_image_dsc_t img_dsc;
    lv_draw_image_dsc_init(&img_dsc);

    fill_background(canvas);

    /* 1. 靜態底圖（LIGHT_03 + BT 膠囊 + 空電芯外框 + %） */
    canvas_draw_img(canvas, 0, 0, &bg_light03, &img_dsc);

    /* 2. BT 頻道徽章 (1~5，其餘顯示 0) */
    int p_num = state->active_profile_index + 1;
    if (p_num < 1 || p_num > 5) {
        p_num = 0;
    }
    canvas_draw_img(canvas, 35, 36, profiles[p_num], &img_dsc);

    /* 3. Layer 層級框 (B / L / R / S) */
    canvas_draw_img(canvas, 55, 41, resolve_layer_img(state), &img_dsc);

    /* 4. WPM 動態折線軌道 */
    draw_wpm_track(canvas, state);

    /* 5. 5 段階梯電芯 (0/4 ~ 4/4) */
    uint8_t bat = state->battery > 100 ? 100 : state->battery;
    int cell_idx = (bat == 0) ? 0 : ((bat - 1) / 25 + 1);
    if (cell_idx > 4) {
        cell_idx = 4;
    }
    canvas_draw_img(canvas, 134, 2, bat_cells[cell_idx], &img_dsc);

    /* 6. 充放電指示箭頭 (↑ 充電 / ↓ 放電 / — 滿電) */
    const lv_img_dsc_t *arrow_img = &bat_down;
    if (state->charging) {
        arrow_img = (bat >= 100) ? &bat_idle : &bat_up;
    }
    canvas_draw_img(canvas, 122, 41, arrow_img, &img_dsc);

    /* 7. 右對齊電量百分比數字 (高位為 0 時留白) */
    if (bat >= 100) {
        canvas_draw_img(canvas, 86, 52, digits[1], &img_dsc);
        canvas_draw_img(canvas, 98, 52, digits[0], &img_dsc);
        canvas_draw_img(canvas, 110, 52, digits[0], &img_dsc);
    } else if (bat >= 10) {
        canvas_draw_img(canvas, 98, 52, digits[bat / 10], &img_dsc);
        canvas_draw_img(canvas, 110, 52, digits[bat % 10], &img_dsc);
    } else {
        canvas_draw_img(canvas, 110, 52, digits[bat], &img_dsc);
    }

    /* 8. 供電/連線模式徽章 (USB 插線 vs. 電池 BT) */
    canvas_draw_img(canvas, 134, 41, state->charging ? &out_usb : &out_bt, &img_dsc);

    /* 9. 配合機構安裝方向執行 180 度畫面旋轉 */
    uint8_t *cbuf = lv_canvas_get_draw_buf(canvas)->data;
    const int32_t stride = lv_draw_buf_width_to_stride(SCREEN_WIDTH, CANVAS_COLOR_FORMAT);
    for (int y = 0; y < SCREEN_HEIGHT / 2; y++) {
        uint8_t *row_top = cbuf + y * stride;
        uint8_t *row_bot = cbuf + (SCREEN_HEIGHT - 1 - y) * stride;
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            uint8_t tmp = row_top[x];
            row_top[x] = row_bot[SCREEN_WIDTH - 1 - x];
            row_bot[SCREEN_WIDTH - 1 - x] = tmp;
        }
    }
    lv_obj_invalidate(canvas);
}

struct battery_status_state {
    uint8_t level;
    bool usb_present;
};

static void battery_status_update_cb(struct battery_status_state state) {
    struct zmk_widget_screen *widget;
    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        widget->state.battery = state.level;
        widget->state.charging = state.usb_present;
        draw_screen(widget->obj, &widget->state);
    }
}

static struct battery_status_state battery_status_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);
    return (struct battery_status_state){
        .level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_present = zmk_usb_is_powered(),
#else
        .usb_present = false,
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_battery_status, struct battery_status_state,
                            battery_status_update_cb, battery_status_get_state);
ZMK_SUBSCRIPTION(widget_battery_status, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_battery_status, zmk_usb_conn_state_changed);
#endif

struct layer_status_state {
    uint8_t index;
    const char *label;
};

static void layer_status_update_cb(struct layer_status_state state) {
    struct zmk_widget_screen *widget;
    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        widget->state.layer_index = state.index;
        widget->state.layer_label = state.label;
        draw_screen(widget->obj, &widget->state);
    }
}

static struct layer_status_state layer_status_get_state(const zmk_event_t *eh) {
    uint8_t index = zmk_keymap_highest_layer_active();
    return (struct layer_status_state){
        .index = index,
        .label = zmk_keymap_layer_name(index),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_status, struct layer_status_state,
                            layer_status_update_cb, layer_status_get_state);
ZMK_SUBSCRIPTION(widget_layer_status, zmk_layer_state_changed);

struct output_status_state {
    int active_profile_index;
    bool usb_present;
};

static void output_status_update_cb(struct output_status_state state) {
    struct zmk_widget_screen *widget;
    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        widget->state.active_profile_index = state.active_profile_index;
        widget->state.charging = state.usb_present;
        draw_screen(widget->obj, &widget->state);
    }
}

static struct output_status_state output_status_get_state(const zmk_event_t *eh) {
    return (struct output_status_state){
        .active_profile_index = zmk_ble_active_profile_index(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_present = zmk_usb_is_powered(),
#else
        .usb_present = false,
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_output_status, struct output_status_state,
                            output_status_update_cb, output_status_get_state);
ZMK_SUBSCRIPTION(widget_output_status, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_output_status, zmk_usb_conn_state_changed);
#endif
#if defined(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(widget_output_status, zmk_ble_active_profile_changed);
#endif

struct wpm_status_state {
    uint8_t wpm;
};

static void wpm_status_update_cb(struct wpm_status_state state) {
    struct zmk_widget_screen *widget;
    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        for (int i = 0; i < 9; i++) {
            widget->state.wpm[i] = widget->state.wpm[i + 1];
        }
        widget->state.wpm[9] = state.wpm;
        draw_screen(widget->obj, &widget->state);
    }
}

static struct wpm_status_state wpm_status_get_state(const zmk_event_t *eh) {
    return (struct wpm_status_state){
        .wpm = zmk_wpm_get_state(),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_wpm_status, struct wpm_status_state,
                            wpm_status_update_cb, wpm_status_get_state);
ZMK_SUBSCRIPTION(widget_wpm_status, zmk_wpm_state_changed);

int zmk_widget_screen_init(struct zmk_widget_screen *widget, lv_obj_t *parent) {
    widget->obj = lv_canvas_create(parent);
    lv_canvas_set_buffer(widget->obj, widget->cbuf, SCREEN_WIDTH, SCREEN_HEIGHT, CANVAS_COLOR_FORMAT);

    sys_slist_append(&widgets, &widget->node);
    widget_battery_status_init();
    widget_layer_status_init();
    widget_output_status_init();
    widget_wpm_status_init();

    return 0;
}

lv_obj_t *zmk_widget_screen_obj(struct zmk_widget_screen *widget) {
    return widget->obj;
}
