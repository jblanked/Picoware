#pragma once
#include "../PicoCalc/picoware_lcd/picoware_lcd.h"
#include "pico-game-engine/engine/draw.hpp"
#include <string.h>

// The game stores 8x8 RGB332 art. TileLayer clips in source pixels,
// then this Draw adapter scales the visible rows directly to the LCD.
namespace tile_plane {
struct Draw {
    int ox, oy, right, cell, offset, visible, height, bias;
    Vector getDisplaySize() const noexcept { return Vector(visible, height); }

    void image(int x, int y, const uint8_t *pixels, int width, int rows) const {
        const int base = ox - offset;
        const int begin = base + (x * cell + bias) / 8;
        const int left = begin < ox ? ox : begin;
        uint8_t row[DISPLAY_WIDTH];
        for (int v = 0; v < rows; ++v, ++y, pixels += width) {
            int end = left;
            for (int u = 0; u < width && end < right; ++u) {
                int next = base + ((x + u + 1) * cell + bias) / 8;
                if (next > right) next = right;
                while (end < next) row[end++ - left] = pixels[u];
            }
            if (end == left) continue;
            const int bottom = oy + ((y + 1) * cell + bias) / 8;
            for (int dy = oy + (y * cell + bias) / 8; dy < bottom; ++dy)
                picocalc_lcd_blit(left, dy, end - left, 1, row);
        }
    }
};
#include "pico-game-engine/engine/tile_layer.hpp"

// draw_tile_plane(cells, rgb332, columns, cell, x, y, window_columns, scroll_px, foreground)
static mp_obj_t render(size_t, const mp_obj_t *args) {
    mp_buffer_info_t cells, art;
    mp_get_buffer_raise(args[0], &cells, MP_BUFFER_READ);
    mp_get_buffer_raise(args[1], &art, MP_BUFFER_READ);
    int cols = mp_obj_get_int(args[2]), cell = mp_obj_get_int(args[3]);
    int x = mp_obj_get_int(args[4]), y = mp_obj_get_int(args[5]);
    int view = mp_obj_get_int(args[6]), scroll = mp_obj_get_int(args[7]);
    bool front = mp_obj_is_true(args[8]);
    if (cols < 1 || cols > 65535 || cell < 8 || cell > 32 || !cells.len ||
        cells.len % cols || cells.len / cols > static_cast<size_t>(DISPLAY_HEIGHT / cell) ||
        !art.len || art.len % 64 || art.len > 255 * 64 ||
        view < 1 || view > cols || x < 0 || x > DISPLAY_WIDTH - view * cell ||
        y < 0 || y > DISPLAY_HEIGHT - int(cells.len / cols) * cell ||
        scroll < 0 || scroll > (cols - view) * cell)
        mp_raise_ValueError(MP_ERROR_TEXT("invalid tile plane"));
    const int rows = cells.len / cols;
    // The background uses nearest-neighbor sampling. Foreground boundaries
    // use floor, matching sprites, and move with the exact camera position.
    const int offset = front ? scroll % cell : 0;
    const int sourceX = front ? scroll / cell * 8 : (scroll * 8 + cell / 2) / cell;
    Draw draw{x, y, x + view * cell, cell, offset, (view + (offset != 0)) * 8, rows * 8, front ? 0 : 7};
    const auto mode = lcd_get_mode() ? TileLayer::BlitMode::Direct : TileLayer::BlitMode::Batched;
    TileLayer layer(static_cast<const uint8_t *>(cells.buf), cells.len, cols, rows, 8, mode);
    layer.render(draw, static_cast<const uint8_t *>(art.buf), art.len, -sourceX, 0, front ? 0 : -1);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(render_obj,9,9,render);
}
