#include <zephyr/kernel.h>
#include "util.h"

void fill_background(lv_obj_t *canvas) {
    lv_canvas_fill_bg(canvas, LVGL_BACKGROUND, LV_OPA_COVER);
}

void init_line_dsc(lv_draw_line_dsc_t *line_dsc, lv_color_t color, uint8_t width) {
    lv_draw_line_dsc_init(line_dsc);
    line_dsc->color = color;
    line_dsc->width = width;
}

void canvas_draw_line(lv_obj_t *canvas, const lv_point_t *points, uint32_t point_cnt,
                      lv_draw_line_dsc_t *line_dsc) {
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    for (uint32_t i = 1; i < point_cnt; i++) {
        line_dsc->p1.x = points[i - 1].x;
        line_dsc->p1.y = points[i - 1].y;
        line_dsc->p2.x = points[i].x;
        line_dsc->p2.y = points[i].y;
        lv_draw_line(&layer, line_dsc);
    }

    lv_canvas_finish_layer(canvas, &layer);
}

void canvas_draw_img(lv_obj_t *canvas, int32_t x, int32_t y, const void *src,
                     lv_draw_image_dsc_t *img_dsc) {
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    const lv_image_dsc_t *img_src = (const lv_image_dsc_t *)src;
    img_dsc->src = img_src;
    lv_area_t coords = {x, y, x + img_src->header.w - 1, y + img_src->header.h - 1};
    lv_draw_image(&layer, img_dsc, &coords);

    lv_canvas_finish_layer(canvas, &layer);
}
