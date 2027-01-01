import math
import sim_runtime
import sim_font
import ustruct
import framebuf

try:
    from sim_raster import fill_triangle as _native_fill_triangle
except ImportError:
    _native_fill_triangle = None


try:
    from sim_raster import fill_polygon as _native_fill_polygon
except ImportError:
    _native_fill_polygon = None


def default_font_for_board(board_id, boards=None):
    """Return the firmware's compile-time default font for a board."""
    if boards is None:
        import picoware_boards as boards
    if board_id in (boards.BOARD_CARDPUTER, boards.BOARD_WAVESHARE_2_06):
        return 1
    if board_id in (
        boards.BOARD_WAVESHARE_1_43_RP2350,
        boards.BOARD_WAVESHARE_3_49_RP2350,
    ):
        return 2
    return 0


def _float32(value):
    # lcd_mp.c rounds both the scale and the product to single precision.
    return ustruct.unpack("<f", ustruct.pack("<f", value))[0]


def _scale_int(value, factor):
    return int(value) if factor == 1.0 else int(_float32(value * factor))


def _rgb565_to_rgb(color):
    color = int(color) & 0xFFFF
    r = ((color >> 11) & 31) * 255 // 31
    g = ((color >> 5) & 63) * 255 // 63
    b = (color & 31) * 255 // 31
    return r, g, b


def _lcd_points(points):
    """Convert a sequence of Vectors into (x, y) tuples."""
    return [(int(point.x), int(point.y)) for point in points]


class LCD:
    width = 320
    height = 320

    FONT_DEFAULT = 0
    FONT_XTRA_SMALL = 0
    FONT_SMALL = 1
    FONT_MEDIUM = 2
    FONT_LARGE = 3
    FONT_XTRA_LARGE = 4

    MODE_HEAP = 0
    MODE_PSRAM = 1

    def __init__(self, scale_x=1.0, scale_y=1.0, scale_position=False, lcd_mode=0):
        self._initialized = True
        self._is_flipper = False
        try:
            import picoware_boards

            self.width, self.height = picoware_boards.get_current_display_size()
            self.FONT_DEFAULT = default_font_for_board(
                picoware_boards.BOARD_ID, picoware_boards
            )
            self._is_flipper = (
                picoware_boards.BOARD_ID == picoware_boards.BOARD_FLIPPER_ZERO
            )
        except Exception:
            self.width, self.height = 320, 320
        self.set_scaling(scale_x, scale_y, scale_position)
        self._mode = lcd_mode
        self._brightness = 100
        self._rgb_led = (0, 0, 0)
        self._sim_fg = 0xFFFF
        self._sim_bg = 0x0000
        self._sim_lvgl = False
        try:
            import sim_psram

            self._buffer = sim_psram.framebuffer(self.width * self.height * 2)
        except ImportError:
            self._buffer = bytearray(self.width * self.height * 2)
        self._clear_buffer = self._buffer
        self._framebuffer = framebuf.FrameBuffer(
            self._buffer, self.width, self.height, framebuf.RGB565
        )
        self._sdl = None
        self._sdl_initialized = False
        self._window = 0
        self._renderer = 0
        self._texture = 0
        self._event = bytearray(64)
        self._use_sdl = False
        if not sim_runtime.headless:
            self._init_sdl()
        sim_runtime.set_lcd(self)

    def _require_initialized(self):
        if not self._initialized:
            raise ValueError("LCD object is not initialized")

    def deinit(self):
        """Match firmware LCD teardown and release the simulator display."""
        self._require_initialized()
        self._initialized = False
        if self._sdl_initialized:
            for field, destroy in (
                ("_texture", self._SDL_DestroyTexture),
                ("_renderer", self._SDL_DestroyRenderer),
                ("_window", self._SDL_DestroyWindow),
            ):
                resource = getattr(self, field)
                if resource:
                    destroy(resource)
                    setattr(self, field, 0)
            self._SDL_QuitSubSystem(32)
            self._sdl_initialized = False
        self._use_sdl = False
        if sim_runtime.get_lcd() is self:
            sim_runtime.set_lcd(None)

    def _init_sdl(self):
        try:
            import ffi

            lib = None
            for name in (
                "libSDL2-2.0.so.0",
                "libSDL2-2.0.dylib",
                "libSDL2.dylib",
                "/opt/homebrew/lib/libSDL2-2.0.dylib",
                "/usr/local/lib/libSDL2-2.0.dylib",
            ):
                try:
                    lib = ffi.open(name)
                    break
                except Exception:
                    pass
            if lib is None:
                raise OSError("SDL2 library not found")
            self._sdl = lib
            self._SDL_Init = lib.func("i", "SDL_Init", "i")
            self._SDL_CreateWindow = lib.func("p", "SDL_CreateWindow", "siiiii")
            self._SDL_CreateRenderer = lib.func("p", "SDL_CreateRenderer", "pii")
            self._SDL_CreateTexture = lib.func("p", "SDL_CreateTexture", "piiii")
            self._SDL_UpdateTexture = lib.func("i", "SDL_UpdateTexture", "pppi")
            self._SDL_RenderClear = lib.func("i", "SDL_RenderClear", "p")
            self._SDL_RenderCopy = lib.func("i", "SDL_RenderCopy", "pppp")
            self._SDL_RenderPresent = lib.func("v", "SDL_RenderPresent", "p")
            self._SDL_SetRenderDrawColor = lib.func(
                "i", "SDL_SetRenderDrawColor", "piiii"
            )
            self._SDL_PollEvent = lib.func("i", "SDL_PollEvent", "p")
            self._SDL_DestroyTexture = lib.func("v", "SDL_DestroyTexture", "p")
            self._SDL_DestroyRenderer = lib.func("v", "SDL_DestroyRenderer", "p")
            self._SDL_DestroyWindow = lib.func("v", "SDL_DestroyWindow", "p")
            self._SDL_QuitSubSystem = lib.func("v", "SDL_QuitSubSystem", "i")
            self._SDL_Init(32)
            self._sdl_initialized = True
            s = sim_runtime.scale
            self._window = self._SDL_CreateWindow(
                "Picoware MicroPython Simulator",
                100,
                100,
                self.width * s,
                self.height * s,
                0,
            )
            if not self._window:
                print("SDL window unavailable, using headless LCD")
                return
            self._renderer = self._SDL_CreateRenderer(self._window, -1, 0)
            if not self._renderer:
                print("SDL renderer unavailable, using headless LCD")
                return
            # SDL_PIXELFORMAT_RGB565 = 0x15151002, SDL_TEXTUREACCESS_STREAMING = 1
            self._texture = self._SDL_CreateTexture(
                self._renderer, 0x15151002, 1, self.width, self.height
            )
            if not self._texture:
                print("SDL texture unavailable, using headless LCD")
                return
            self._use_sdl = True
        except Exception as e:
            print("SDL unavailable, using headless LCD:", e)

    def _offset(self, x, y):
        return (int(y) * self.width + int(x)) * 2

    def _display_color(self, color):
        color = int(color) & 0xFFFF
        if self._is_flipper:
            # Match color_to_mono() in Flipper/lcd/lcd.c.
            luminance = (
                ((color >> 11) & 31) * 299
                + ((color >> 5) & 63) * 587
                + (color & 31) * 114
            )
            return 0xFFFF if luminance > 44800 else 0
        return color

    def _set_pixel(self, x, y, color):
        x = int(x)
        y = int(y)
        if 0 <= x < self.width and 0 <= y < self.height:
            off = self._offset(x, y)
            color = (
                self._display_color(color) if self._is_flipper else int(color) & 0xFFFF
            )
            self._buffer[off] = color & 0xFF
            self._buffer[off + 1] = (color >> 8) & 0xFF

    def _get_pixel(self, x, y):
        x = int(x)
        y = int(y)
        if not (0 <= x < self.width and 0 <= y < self.height):
            return 0
        off = self._offset(x, y)
        return self._buffer[off] | (self._buffer[off + 1] << 8)

    def _read_row(self, y):
        """Return one framebuffer row in the shared RGB332 format."""
        y = int(y)
        if y < 0 or y >= self.height:
            return b""
        row = bytearray(self.width)
        for x in range(self.width):
            color = self._get_pixel(x, y)
            r3 = ((color >> 11) & 31) >> 2
            g3 = ((color >> 5) & 63) >> 3
            b2 = (color & 31) >> 3
            row[x] = (r3 << 5) | (g3 << 2) | b2
        return bytes(row)

    def _clear(self, color=0):
        self._require_initialized()
        color = self._display_color(color)
        if self._clear_buffer is not self._buffer:
            self._clear_buffer = self._buffer
            self._framebuffer = framebuf.FrameBuffer(
                self._buffer, self.width, self.height, framebuf.RGB565
            )
        # Fill the existing allocation in place, without a temporary framebuffer.
        self._framebuffer.fill(color)

    @property
    def scale_set(self):
        return self._scale_x_factor != 1.0 or self._scale_y_factor != 1.0

    def _scaled(self, x, y):
        return _scale_int(x, self._scale_x_factor), _scale_int(y, self._scale_y_factor)

    def _position(self, x, y):
        return self._scaled(x, y) if self.scale_position else (int(x), int(y))

    def _pixel(self, x, y, color):
        self._require_initialized()
        # The raw firmware API always scales, unlike pixel(Vector, color).
        if self.scale_set:
            x, y = self._scaled(x, y)
        self._set_pixel(x, y, color)

    def _line(self, x1, y1, x2, y2, color):
        self._require_initialized()
        if self.scale_position:
            x1, y1 = self._scaled(x1, y1)
            x2, y2 = self._scaled(x2, y2)
        self._raw_line(x1, y1, x2, y2, color)

    def _raw_line(self, x1, y1, x2, y2, color):
        x1 = int(x1)
        y1 = int(y1)
        x2 = int(x2)
        y2 = int(y2)
        dx = abs(x2 - x1)
        dy = -abs(y2 - y1)
        sx = 1 if x1 < x2 else -1
        sy = 1 if y1 < y2 else -1
        err = dx + dy
        x = x1
        y = y1
        while True:
            self._set_pixel(x, y, color)
            if x == x2 and y == y2:
                break
            e2 = 2 * err
            if e2 >= dy:
                err += dy
                x += sx
            if e2 <= dx:
                err += dx
                y += sy

    def _rectangle(self, x, y, w, h, color):
        self._require_initialized()
        if self.scale_set:
            x, y = self._position(x, y)
            w, h = self._scaled(w, h)
        if self._is_flipper:
            # Flipper lcd_draw_rect() includes the border in width and height.
            w -= 1
            h -= 1
        self._raw_line(x, y, x + w, y, color)
        self._raw_line(x, y, x, y + h, color)
        self._raw_line(x + w, y, x + w, y + h, color)
        self._raw_line(x, y + h, x + w, y + h, color)

    def _fill_rectangle(self, x, y, w, h, color):
        self._require_initialized()
        if self.scale_set:
            x, y = self._position(x, y)
            w, h = self._scaled(w, h)
        self._raw_fill_rectangle(x, y, w, h, color)

    def _raw_fill_rectangle(self, x, y, w, h, color):
        x = int(x)
        y = int(y)
        w = int(w)
        h = int(h)
        if w <= 0 or h <= 0:
            return
        x0 = max(0, x)
        y0 = max(0, y)
        x1 = min(self.width, x + w)
        y1 = min(self.height, y + h)
        if x0 >= x1 or y0 >= y1:
            return
        color = self._display_color(color)
        lo = color & 0xFF
        hi = (color >> 8) & 0xFF
        row = bytes((lo, hi)) * (x1 - x0)
        row_bytes = len(row)
        for yy in range(y0, y1):
            off = self._offset(x0, yy)
            self._buffer[off : off + row_bytes] = row

    def _circle(self, x, y, radius, color):
        self._require_initialized()
        x, y = self._position(x, y)
        radius = _scale_int(radius, self._mean_scale)
        xx = radius
        yy = 0
        err = 0
        while xx >= yy:
            pts = (
                (x + xx, y + yy),
                (x + yy, y + xx),
                (x - yy, y + xx),
                (x - xx, y + yy),
                (x - xx, y - yy),
                (x - yy, y - xx),
                (x + yy, y - xx),
                (x + xx, y - yy),
            )
            for p in pts:
                self._set_pixel(p[0], p[1], color)
            yy += 1
            if err <= 0:
                err += 2 * yy + 1
            if err > 0:
                xx -= 1
                err -= 2 * xx + 1

    def _fill_circle(self, x, y, radius, color):
        self._require_initialized()
        x, y = self._position(x, y)
        radius = _scale_int(radius, self._mean_scale)
        for yy in range(y - radius, y + radius + 1):
            for xx in range(x - radius, x + radius + 1):
                if (xx - x) * (xx - x) + (yy - y) * (yy - y) <= radius * radius:
                    self._set_pixel(xx, yy, color)

    def _triangle(self, x1, y1, x2, y2, x3, y3, color):
        self._require_initialized()
        self._line(x1, y1, x2, y2, color)
        self._line(x2, y2, x3, y3, color)
        self._line(x3, y3, x1, y1, color)

    def _polygon_points(self, points):
        # Match lcd_mp.c: position scaling precedes the polygon's mean scale.
        scale = self._mean_scale
        result = []
        for x, y in points:
            x, y = int(x) & 0xFFFF, int(y) & 0xFFFF
            if self.scale_position:
                x, y = self._scaled(x, y)
                x, y = x & 0xFFFF, y & 0xFFFF
            result.append((_scale_int(x, scale) & 0xFFFF, _scale_int(y, scale) & 0xFFFF))
        return result

    def _polygon(self, points, color):
        self._require_initialized()
        points = self._polygon_points(points)
        count = len(points)
        if count < 2:
            return
        for index in range(count):
            first = points[index]
            second = points[(index + 1) % count]
            self._raw_line(first[0], first[1], second[0], second[1], color)

    def _fill_triangle(self, x1, y1, x2, y2, x3, y3, color):
        self._require_initialized()
        self._fill_triangle_alpha(x1, y1, x2, y2, x3, y3, color, 255)

    def _fill_polygon(self, points, color):
        self._require_initialized()
        self._fill_polygon_alpha(points, color, 255)

    def _fill_polygon_alpha(self, points, color, alpha):
        self._require_initialized()
        alpha = int(alpha) & 0xFF
        if len(points) < 3 or alpha == 0:
            return
        points = self._polygon_points(points)
        if _native_fill_polygon is not None and _native_fill_polygon(
            self._buffer,
            self.width,
            self.height,
            points,
            color,
            alpha,
            self._is_flipper,
        ):
            return
        edges = []
        for index, (x0, y0) in enumerate(points):
            x1, y1 = points[(index + 1) % len(points)]
            if y0 == y1:
                continue
            if y0 > y1:
                x0, y0, x1, y1 = x1, y1, x0, y0
            # Firmware uses 14.14 fixed point and C's truncating division.
            delta = (x1 - x0) << 14
            step = abs(delta) // (y1 - y0)
            if delta < 0:
                step = -step
            edges.append((y0, y1, x0 << 14, step))
        if not edges:
            return
        color = int(color) & 0xFFFF
        start = max(0, min(edge[0] for edge in edges))
        stop = min(self.height, max(edge[1] for edge in edges))
        for y in range(start, stop):
            crossings = sorted(
                (x + (y - top) * step) >> 14
                for top, bottom, x, step in edges
                if top <= y < bottom
            )
            last = -1
            for index in range(0, len(crossings) - 1, 2):
                left = max(0, crossings[index], last + 1)
                right = min(self.width - 1, crossings[index + 1])
                if left > right:
                    continue
                if alpha == 255:
                    self._raw_fill_rectangle(left, y, right - left + 1, 1, color)
                else:
                    for x in range(left, right + 1):
                        self._set_pixel(
                            x,
                            y,
                            self._blend_rgb565(color, self._get_pixel(x, y), alpha),
                        )
                last = right

    def _fill_triangle_alpha(self, x1, y1, x2, y2, x3, y3, color, alpha):
        self._require_initialized()
        points = (
            [int(x1), int(y1)],
            [int(x2), int(y2)],
            [int(x3), int(y3)],
        )
        if self.scale_position:
            for point in points:
                point[0], point[1] = self._scaled(point[0], point[1])

        alpha = int(alpha) & 0xFF
        if alpha == 0:
            return

        x1, y1 = points[0]
        x2, y2 = points[1]
        x3, y3 = points[2]
        if _native_fill_triangle is not None and all(
            -1000000 <= value <= 1000000 for value in (x1, y1, x2, y2, x3, y3)
        ):
            _native_fill_triangle(
                self._buffer,
                self.width,
                self.height,
                x1,
                y1,
                x2,
                y2,
                x3,
                y3,
                int(color) & 0xFFFF,
                alpha,
                self._is_flipper,
            )
            return
        area = self._triangle_edge(x1, y1, x2, y2, x3, y3)
        if area == 0:
            return

        min_x = max(0, min(x1, x2, x3))
        max_x = min(self.width - 1, max(x1, x2, x3))
        min_y = max(0, min(y1, y2, y3))
        max_y = min(self.height - 1, max(y1, y2, y3))
        positive = area > 0
        color = int(color) & 0xFFFF

        for y in range(min_y, max_y + 1):
            for x in range(min_x, max_x + 1):
                e1 = self._triangle_edge(x1, y1, x2, y2, x, y)
                e2 = self._triangle_edge(x2, y2, x3, y3, x, y)
                e3 = self._triangle_edge(x3, y3, x1, y1, x, y)
                inside = e1 >= 0 and e2 >= 0 and e3 >= 0
                if not positive:
                    inside = e1 <= 0 and e2 <= 0 and e3 <= 0
                if inside:
                    if alpha == 255:
                        blended = color
                    else:
                        blended = self._blend_rgb565(
                            color, self._get_pixel(x, y), alpha
                        )
                    self._set_pixel(x, y, blended)

    def _triangle_edge(self, ax, ay, bx, by, px, py):
        return (px - ax) * (by - ay) - (py - ay) * (bx - ax)

    def _blend_rgb565(self, source, destination, alpha):
        inverse = 255 - alpha
        sr = (source >> 11) & 0x1F
        sg = (source >> 5) & 0x3F
        sb = source & 0x1F
        dr = (destination >> 11) & 0x1F
        dg = (destination >> 5) & 0x3F
        db = destination & 0x1F
        red = (sr * alpha + dr * inverse) // 255
        green = (sg * alpha + dg * inverse) // 255
        blue = (sb * alpha + db * inverse) // 255
        return (red << 11) | (green << 5) | blue

    def _fill_round_rectangle(self, x, y, w, h, radius, color):
        self._require_initialized()
        self._fill_rectangle(x, y, w, h, color)

    def _font_metrics(self, font_size):
        if font_size is None:
            font_size = self.FONT_DEFAULT
        return sim_font.METRICS[font_size if 0 <= font_size < 5 else 0]

    def _draw_glyph(self, x, y, ch, color, width, height):
        size = (8, 12, 16, 20, 24).index(height)
        data = sim_font.font_data(size)
        code = ord(ch)
        if not 32 <= code <= 126:
            code = ord("?")
        row_bytes = (width + 7) // 8
        offset = (code - 32) * height * row_bytes
        for dy in range(height):
            for dx in range(width):
                if data[offset + dy * row_bytes + dx // 8] & (0x80 >> (dx % 8)):
                    self._set_pixel(x + dx, y + dy, color)

    def _text(self, x, y, text, color, font_size=None):
        self._require_initialized()
        if self.scale_position:
            x, y = self._scaled(x, y)
        try:
            sim_runtime.note_text(text)
        except Exception:
            pass
        w, h, spacing = self._font_metrics(font_size)
        if self._is_flipper:
            # Firmware uses uint16_t text coordinates and skips whole glyphs
            # outside the display. This matters for overwide keyboard labels.
            start_x = int(x) & 0xFFFF
            xx, yy = start_x, int(y) & 0xFFFF
            for code in str(text).encode():
                if code == 0:
                    break
                if code == 10:
                    xx = start_x
                    yy = (yy + h + 2) & 0xFFFF
                    continue
                if 32 <= code <= 126 and xx + w <= self.width and yy + h <= self.height:
                    self._draw_glyph(xx, yy, chr(code), color, w, h)
                xx = (xx + w + 1) & 0xFFFF
            return
        xx = int(x)
        yy = int(y)
        for ch in str(text):
            if ch == "\n":
                xx = int(x)
                yy += h
                continue
            if ch != " ":
                self._draw_glyph(xx, yy, ch, color, w, h)
            xx += w + spacing

    def _char(self, x, y, char, color, font_size=None):
        self._require_initialized()
        self._text(x, y, char, color, font_size)

    def _bytearray(self, x, y, w, h, data, invert=False):
        self._require_initialized()
        width = int(w)
        height = int(h)
        pixel_count = width * height
        data_len = len(data)
        if data_len < pixel_count:
            raise ValueError("buffer too small for blit operation")

        is_16bit = data_len >= pixel_count * 2
        dst_x, dst_y = self._position(x, y)
        dst_w, dst_h = self._scaled(width, height)
        if dst_w <= 0 or dst_h <= 0:
            return

        for dy in range(dst_h):
            sy = dy * height // dst_h
            for dx in range(dst_w):
                sx = dx * width // dst_w
                index = sy * width + sx
                if is_16bit:
                    offset = index * 2
                    value = int(data[offset]) | (int(data[offset + 1]) << 8)
                    if invert:
                        if value == 0xFFFF:
                            value = 0x0000
                        elif value == 0x0000:
                            value = 0xFFFF
                    color = value
                else:
                    value = int(data[index])
                    if invert:
                        if value == 0xFF:
                            value = 0x00
                        elif value == 0x00:
                            value = 0xFF
                    color = self._rgb332_to_565(value)
                self._set_pixel(dst_x + dx, dst_y + dy, color)

    def _rgb332_to_565(self, value):
        value = int(value) & 0xFF
        r3 = (value >> 5) & 0x07
        g3 = (value >> 2) & 0x07
        b2 = value & 0x03
        r8 = (r3 * 255) // 7
        g8 = (g3 * 255) // 7
        b8 = (b2 * 255) // 3
        return self._rgb_to_565(r8, g8, b8)

    def _bmp(self, x, y, path):
        self._require_initialized()
        try:
            data = self._read_file(path)
            if len(data) < 54 or data[0:2] != b"BM":
                return False
            off = self._u32(data, 10)
            dib = self._u32(data, 14)
            if dib < 40:
                return False
            width = self._i32(data, 18)
            height_raw = self._i32(data, 22)
            planes = self._u16(data, 26)
            bpp = self._u16(data, 28)
            compression = self._u32(data, 30)
            colors_used = self._u32(data, 46) if len(data) >= 50 else 0
            if planes != 1 or compression not in (0, 3):
                return False
            if width <= 0 or height_raw == 0:
                return False
            top_down = height_raw < 0
            height = -height_raw if top_down else height_raw
            palette = []
            if bpp <= 8:
                count = colors_used if colors_used else (1 << bpp)
                pos = 14 + dib
                for _ in range(count):
                    if pos + 4 > len(data):
                        break
                    b = data[pos]
                    g = data[pos + 1]
                    r = data[pos + 2]
                    palette.append(self._rgb_to_565(r, g, b))
                    pos += 4
            row_bits = width * bpp
            row_bytes = ((row_bits + 31) // 32) * 4
            x, y = self._position(x, y)
            for row in range(height):
                src_y = row if top_down else height - 1 - row
                row_start = off + src_y * row_bytes
                if row_start >= len(data):
                    break
                for col in range(width):
                    color = self._bmp_pixel(data, row_start, col, bpp, palette)
                    if color is not None:
                        self._set_pixel(x + col, y + row, color)
            return True
        except Exception as e:
            print("[sim:lcd] BMP decode failed:", e)
            return False

    def _psram(self, x, y, w, h, addr):
        self._require_initialized()
        try:
            import picoware_psram

            data = picoware_psram.read(addr, int(w) * int(h) * 2)
            if self.scale_set:
                self._bytearray(x, y, w, h, data)
                return True
            idx = 0
            for yy in range(int(h)):
                dst = self._offset(int(x), int(y) + yy)
                row_len = int(w) * 2
                self._buffer[dst : dst + row_len] = data[idx : idx + row_len]
                idx += row_len
            return True
        except Exception as e:
            print("[sim:lcd] PSRAM render failed:", e)
            return False

    def _read_file(self, path):
        try:
            import sim_runtime

            host = sim_runtime.host_path(path)
            try:
                with open(host, "rb") as handle:
                    return handle.read()
            except OSError:
                pass
        except Exception:
            pass
        with open(path, "rb") as handle:
            return handle.read()

    def _u16(self, data, offset):
        return int(data[offset]) | (int(data[offset + 1]) << 8)

    def _u32(self, data, offset):
        return self._u16(data, offset) | (self._u16(data, offset + 2) << 16)

    def _i32(self, data, offset):
        value = self._u32(data, offset)
        if value & 0x80000000:
            value -= 0x100000000
        return value

    def _rgb_to_565(self, r, g, b):
        return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)

    def _bmp_pixel(self, data, row_start, col, bpp, palette):
        if bpp == 24:
            pos = row_start + col * 3
            if pos + 2 >= len(data):
                return None
            return self._rgb_to_565(data[pos + 2], data[pos + 1], data[pos])
        if bpp == 32:
            pos = row_start + col * 4
            if pos + 2 >= len(data):
                return None
            return self._rgb_to_565(data[pos + 2], data[pos + 1], data[pos])
        if bpp == 16:
            pos = row_start + col * 2
            if pos + 1 >= len(data):
                return None
            return self._u16(data, pos)
        if bpp == 8:
            pos = row_start + col
            if pos >= len(data):
                return None
            idx = data[pos]
            return palette[idx] if idx < len(palette) else 0
        if bpp == 4:
            pos = row_start + col // 2
            if pos >= len(data):
                return None
            value = data[pos]
            idx = (value >> 4) if col % 2 == 0 else (value & 0x0F)
            return palette[idx] if idx < len(palette) else 0
        if bpp == 1:
            pos = row_start + col // 8
            if pos >= len(data):
                return None
            idx = (data[pos] >> (7 - (col % 8))) & 1
            return palette[idx] if idx < len(palette) else (0xFFFF if idx else 0)
        return None

    def set_mode(self, mode):
        self._require_initialized()
        self._mode = mode

    def set_brightness(self, level):
        self._require_initialized()
        self._brightness = max(0, min(100, int(level)))

    def set_rgb_led(self, red, green, blue):
        self._require_initialized()
        self._rgb_led = (
            int(red) & 0xFF,
            int(green) & 0xFF,
            int(blue) & 0xFF,
        )

    def set_scaling(self, scale_x, scale_y, scale_position=None):
        self._require_initialized()
        # Unknown DEVICE_IDs have zero display dimensions in the board table.
        scale_x, scale_y = _float32(scale_x), _float32(scale_y)
        if not math.isfinite(scale_x) or not math.isfinite(scale_y):
            scale_x = scale_y = 1.0
            scale_position = False
        self._scale_x_factor = scale_x
        self._scale_y_factor = scale_y
        self._mean_scale = _float32(scale_x + scale_y) * 0.5
        if scale_position is not None:
            self.scale_position = bool(scale_position)

    def set_foreground(self, color):
        self._require_initialized()
        self._sim_fg = int(color)

    def set_background(self, color):
        self._require_initialized()
        self._sim_bg = int(color)

    def set_use_lvgl(self, state):
        self._require_initialized()
        self._sim_lvgl = bool(state)

    def get_mode(self):
        self._require_initialized()
        return self._mode

    @property
    def foreground(self):
        return self._sim_fg

    @foreground.setter
    def foreground(self, color):
        self.set_foreground(color)

    @property
    def _foreground(self):
        return self._sim_fg

    @_foreground.setter
    def _foreground(self, color):
        self.set_foreground(color)

    @property
    def background(self):
        return self._sim_bg

    @background.setter
    def background(self, color):
        self.set_background(color)

    @property
    def _background(self):
        return self._sim_bg

    @_background.setter
    def _background(self, color):
        self.set_background(color)

    @property
    def use_lvgl(self):
        return self._sim_lvgl

    @use_lvgl.setter
    def use_lvgl(self, state):
        self.set_use_lvgl(state)

    @property
    def _use_lvgl(self):
        return self._sim_lvgl

    @_use_lvgl.setter
    def _use_lvgl(self, state):
        self.set_use_lvgl(state)

    @property
    def mode(self):
        return self._mode

    @mode.setter
    def mode(self, value):
        self.set_mode(value)

    def erase(self):
        self._require_initialized()
        self._clear(self._background)

    def clear(self, position=None, size=None, color=None):
        self._require_initialized()
        px = int(position.x) if position is not None else 0
        py = int(position.y) if position is not None else 0
        width = int(size.x) if size is not None else self.width
        height = int(size.y) if size is not None else self.height
        color = int(color) if color is not None else self._background
        if px == 0 and py == 0 and width >= self.width and height >= self.height:
            self._clear(color)
            return
        self._fill_rectangle(px, py, width, height, color)

    def fill_screen(self, color=None):
        self._require_initialized()
        self._clear(int(color) if color is not None else self._background)

    def fill_rectangle(self, position, size, color=None):
        self._require_initialized()
        self._fill_rectangle(
            int(position.x),
            int(position.y),
            int(size.x),
            int(size.y),
            int(color) if color is not None else self._foreground,
        )

    def fill_round_rectangle(self, position, size, radius, color=None):
        self._require_initialized()
        self._fill_round_rectangle(
            int(position.x),
            int(position.y),
            int(size.x),
            int(size.y),
            int(radius),
            int(color) if color is not None else self._foreground,
        )

    def fill_circle(self, center, radius, color=None):
        self._require_initialized()
        self._fill_circle(
            int(center.x),
            int(center.y),
            int(radius),
            int(color) if color is not None else self._foreground,
        )

    def fill_polygon(self, points, color=None):
        self._require_initialized()
        self._fill_polygon(
            _lcd_points(points), int(color) if color is not None else self._foreground
        )

    def fill_polygon_alpha(self, points, color=None, alpha=255):
        self._require_initialized()
        self._fill_polygon_alpha(
            _lcd_points(points),
            int(color) if color is not None else self._foreground,
            int(alpha),
        )

    def fill_triangle(self, point1, point2, point3, color=None):
        self._require_initialized()
        self._fill_triangle(
            int(point1.x),
            int(point1.y),
            int(point2.x),
            int(point2.y),
            int(point3.x),
            int(point3.y),
            int(color) if color is not None else self._foreground,
        )

    def fill_triangle_alpha(self, point1, point2, point3, color=None, alpha=255):
        self._require_initialized()
        self._fill_triangle_alpha(
            int(point1.x),
            int(point1.y),
            int(point2.x),
            int(point2.y),
            int(point3.x),
            int(point3.y),
            int(color) if color is not None else self._foreground,
            int(alpha),
        )

    def line(self, position, size, color=None):
        self._require_initialized()
        self._line(
            int(position.x),
            int(position.y),
            int(size.x),
            int(size.y),
            int(color) if color is not None else self._foreground,
        )

    def line_custom(self, point_1, point_2, color=None):
        self._require_initialized()
        self._line(
            int(point_1.x),
            int(point_1.y),
            int(point_2.x),
            int(point_2.y),
            int(color) if color is not None else self._foreground,
        )

    def pixel(self, position, color=None):
        self._require_initialized()
        x, y = self._position(position.x, position.y)
        self._set_pixel(x, y, int(color) if color is not None else self._foreground)

    def rect(self, position, size, color=None):
        self._require_initialized()
        if int(size.x) <= 0 or int(size.y) <= 0:
            return
        self._rectangle(
            int(position.x),
            int(position.y),
            int(size.x),
            int(size.y),
            int(color) if color is not None else self._foreground,
        )

    def polygon(self, points, color=None):
        self._require_initialized()
        self._polygon(
            _lcd_points(points), int(color) if color is not None else self._foreground
        )

    def circle(self, center, radius, color=None):
        self._require_initialized()
        self._circle(
            int(center.x),
            int(center.y),
            int(radius),
            int(color) if color is not None else self._foreground,
        )

    def triangle(self, point1, point2, point3, color=None):
        self._require_initialized()
        self._triangle(
            int(point1.x),
            int(point1.y),
            int(point2.x),
            int(point2.y),
            int(point3.x),
            int(point3.y),
            int(color) if color is not None else self._foreground,
        )

    def char(self, position, char, color=None, font_size=None):
        self._require_initialized()
        self._char(
            int(position.x),
            int(position.y),
            char,
            int(color) if color is not None else self._foreground,
            font_size,
        )

    def text(self, position, text, color=None, font_size=None):
        self._require_initialized()
        self._text(
            int(position.x),
            int(position.y),
            text,
            int(color) if color is not None else self._foreground,
            font_size,
        )

    def image_bmp(self, position, file_path):
        self._require_initialized()
        return self._bmp(int(position.x), int(position.y), file_path)

    def image_bytearray(self, position, size, byte_data, invert=False):
        self._require_initialized()
        self._bytearray(
            int(position.x),
            int(position.y),
            int(size.x),
            int(size.y),
            byte_data,
            invert,
        )

    def psram(self, position, size, addr):
        self._require_initialized()
        self._psram(int(position.x), int(position.y), int(size.x), int(size.y), addr)

    def scale_x(self, value, screen_width=320):
        """Convert a layout coordinate from the reference display width."""
        self._require_initialized()
        scaled = 0.0 if value == 0 else value * self.width / float(screen_width)
        return int(scaled) if isinstance(value, int) else scaled

    def scale_y(self, value, screen_height=320):
        """Convert a layout coordinate from the reference display height."""
        self._require_initialized()
        scaled = 0.0 if value == 0 else value * self.height / float(screen_height)
        return int(scaled) if isinstance(value, int) else scaled

    def scale(self, x, y, screen_width=320, screen_height=320):
        self._require_initialized()
        return int(self.scale_x(x, screen_width)), int(self.scale_y(y, screen_height))

    def scale_vector(self, position, screen_width=320, screen_height=320):
        self._require_initialized()
        x = self.scale_x(float(position.x), screen_width)
        y = self.scale_y(float(position.y), screen_height)
        # The native Vector exposes its integer mode through coordinate types.
        return (int(x), int(y)) if isinstance(position.x, int) else (x, y)

    def _check_region(self, box):
        x, y, w, h = box
        if (
            x < 0
            or y < 0
            or w <= 0
            or h <= 0
            or x + w > self.width
            or y + h > self.height
        ):
            raise ValueError("Region outside framebuffer")

    def frame_cache(self):
        return bytearray(len(self._buffer))

    def _cache_region(self, cache, box, restore):
        self._check_region(box)
        if len(cache) != len(self._buffer):
            raise ValueError("Invalid framebuffer cache")
        source, target = (cache, self._buffer) if restore else (self._buffer, cache)
        x, y, w, h = box
        for row in range(y, y + h):
            offset = (row * self.width + x) * 2
            target[offset : offset + w * 2] = memoryview(source)[
                offset : offset + w * 2
            ]
        return True

    def swap_regions(self, regions):
        if len(regions) > 32:
            raise ValueError("Too many display regions")
        for box in regions:
            self._check_region(box)
        if regions:
            self.swap()

    def swap(self):
        self._require_initialized()
        self.poll_events()
        if sim_runtime.viewer and sim_runtime.viewer_frame_path:
            self._write_raw_frame(sim_runtime.viewer_frame_path)
        if self._use_sdl:
            self._SDL_UpdateTexture(self._texture, 0, self._buffer, self.width * 2)
            self._SDL_RenderClear(self._renderer)
            self._SDL_RenderCopy(self._renderer, self._texture, 0, 0)
            self._SDL_RenderPresent(self._renderer)
        sim_runtime.frame_swapped()

    def _write_raw_frame(self, file_path):
        tmp_path = file_path + ".tmp"
        with open(tmp_path, "wb") as handle:
            handle.write(self._buffer)
        try:
            import os

            os.rename(tmp_path, file_path)
        except Exception:
            pass

    def poll_events(self):
        if not self._use_sdl:
            return
        import ustruct

        while self._SDL_PollEvent(self._event):
            event_type = ustruct.unpack_from("I", self._event, 0)[0]
            if event_type == 0x100:
                raise SystemExit
            if event_type == 0x300:
                sym = ustruct.unpack_from("i", self._event, 20)[0]
                key = self._map_sdl_key(sym)
                if key is not None:
                    sim_runtime.push_key(key)

    def _map_sdl_key(self, sym):
        if sym == 1073741906:
            return 0xB5
        if sym == 1073741905:
            return 0xB6
        if sym == 1073741904:
            return 0xB4
        if sym == 1073741903:
            return 0xB7
        if sym == 27:
            return 0xB1
        if sym == 8:
            return 8
        if sym in (13, 10):
            return 13
        if sym == 9:
            return 9
        if sym == 1073741898:
            return 0xD2
        if sym == 127:
            return 0xD4
        if sym == 1073741901:
            return 0xD5
        if 1073741882 <= sym <= 1073741891:
            return 0x81 + (sym - 1073741882)
        if 0 <= sym < 128:
            return sym
        return None

    def screenshot(self, file_path):
        self._require_initialized()
        return self._screenshot_host(sim_runtime.host_path(file_path))

    def _screenshot_host(self, file_path):
        """Write a host-side capture requested by the simulator UI or CLI."""
        row_bytes = self.width * 3
        padding = (4 - row_bytes % 4) % 4
        pixel_size = (row_bytes + padding) * self.height
        file_size = 54 + pixel_size
        with open(file_path, "wb") as handle:
            handle.write(b"BM")
            handle.write(ustruct.pack("<IHHI", file_size, 0, 0, 54))
            handle.write(
                ustruct.pack(
                    "<IIIHHIIIIII",
                    40,
                    self.width,
                    self.height,
                    1,
                    24,
                    0,
                    pixel_size,
                    2835,
                    2835,
                    0,
                    0,
                )
            )
            for y in range(self.height - 1, -1, -1):
                for x in range(self.width):
                    off = self._offset(x, y)
                    color = self._buffer[off] | (self._buffer[off + 1] << 8)
                    r, g, b = _rgb565_to_rgb(color)
                    handle.write(bytes((b, g, r)))
                if padding:
                    handle.write(b"\x00" * padding)
        return True
