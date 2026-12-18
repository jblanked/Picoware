"""Draw - Drawing primitives for the display."""

import lcd
from picoware.system.vector import Vector
from picoware.system.font import FontSize


class Draw(lcd.LCD):
    """Class for drawing shapes and text on the display.

    Methods:
        _bmp(x: int, y: int, file_path: str): Draw a 24-bit BMP image from a file path
        _bytearray(x: int, y: int, width: int, height: int, buffer, invert: bool = False): Draw an image from 8-bit byte data
        _char(x: int, y: int, char, color: int = None, font_size: int = -1): Draw a single character
        char(position: Vector, char, color: int = None, font_size: int = -1): Draw a single character
        _circle(x: int, y: int, radius: int, color: int = None): Draw a circle outline
        circle(position: Vector, radius: int, color: int = None): Draw a circle outline
        _clear(color: int): Clear the entire display with the specified color.
        clear(position=Vector(0, 0), size=Vector(320, 320), color=None): Fill a rectangular area with a color
        erase(): Erase the display by filling with background color
        _fill_circle(center_x: int, center_y: int, radius: int, color: int = None): Draw a filled circle
        fill_circle(center: Vector, radius, color=None): Draw a filled circle
        _fill_polygon(points, color: int): Draw a filled polygon from a tuple of (x, y) pairs
        fill_polygon(points, color=None): Draw a filled polygon
        _fill_polygon_alpha(points, color: int, alpha: int): Draw a filled polygon with alpha blending
        fill_polygon_alpha(points, color=None, alpha=255): Draw a filled polygon with alpha blending
        _fill_rectangle(x: int, y: int, width: int, height: int, color: int): Fill a rectangle
        fill_rectangle(position, size, color=None): Draw a filled rectangle
        _fill_round_rectangle(x: int, y: int, width: int, height: int, radius: int, color: int): Fill a rounded rectangle
        fill_round_rectangle(position, size, radius, color=None): Draw a filled rounded rectangle
        fill_screen(color=None): Fill the entire screen with a color
        _fill_triangle(x1: int, y1: int, x2: int, y2: int, x3: int, y3: int, color: int): Fill a triangle
        fill_triangle(point1, point2, point3, color=None): Draw a filled triangle
        _fill_triangle_alpha(x1: int, y1: int, x2: int, y2: int, x3: int, y3: int, color: int, alpha: int): Fill a triangle with alpha blending
        fill_triangle_alpha(point1, point2, point3, color=None, alpha=255): Draw a filled triangle with alpha blending
        get_font(font_size=0): Get the FontSize object for a given font size
        get_mode(): Get the current LCD mode (PSRAM or HEAP)
        image(position, img): Draw an image object to the back buffer
        image_bmp(position, path): Draw a 24-bit BMP image from a file path
        image_jpeg(position, path, storage=None): Draw a JPEG image from a file path
        image_jpeg_buffer(position, buf): Draw a JPEG image from bytes data in a buffer
        image_bytearray(position, size, byte_data, invert=False): Draw an image from 8-bit byte data (bytes or bytearray)
        image_bytearray_1bit(position, size, byte_data): Draw a 1-bit bitmap from packed byte_data (8 pixels per byte, row-aligned)
        image_bytearray_path(position, size, path, storage=None, seek=0, chunk_size=0, mount_vfs=True): Draw an image from an 8-bit bytearray file stored on disk
        len(text, font_size=0): Calculate the pixel width of a text string for a given font size
        _line(x1: int, y1: int, x2: int, y2: int, color: int): Draw a line between two points
        line(position, size, color=None): Draw a line from position to the size point
        line_custom(point_1, point_2, color=None): Draw a line between two points
        _pixel(x: int, y: int, color: int = None): Draw a single pixel
        pixel(position, color=None): Draw a single pixel
        _polygon(points, color: int): Draw a polygon outline from a tuple of (x, y) pairs
        polygon(points, color=None): Draw a polygon outline
        _psram(x: int, y: int, width: int, height: int, addr: int): Draw pixel data from PSRAM
        psram(position, size, addr): Draw pixel data directly from PSRAM at the specified address and length
        _rectangle(x: int, y: int, width: int, height: int, color: int): Draw a rectangle outline
        rect(position, size, color=None): Draw a rectangle outline
        screenshot(file_path): Take a screenshot of the current display and save it to the specified file path (.bmp)
        set_brightness(level): Set the display brightness (0-100)
        set_mode(mode): Set the LCD mode (PSRAM or HEAP)
        set_scaling(scale_x, scale_y, scale_position=False): Set the LCD scaling parameters
        swap(): Update the display with the current framebuffer contents
        _text(x: int, y: int, text: str, color: int, font_size: int = -1): Draw text on the display
        text(position, text, color=None, font_size=-1): Draw text on the display
        _triangle(x1: int, y1: int, x2: int, y2: int, x3: int, y3: int, color: int): Draw a triangle outline
        triangle(point1, point2, point3, color=None): Draw a triangle outline

    Attributes:
        foreground (int): The current foreground color.
        background (int): The current background color.
        font (int): The default font size.
        font_size (Vector): The size of the font as a Vector.
        mode (int): The current LCD mode (PSRAM or HEAP).
        size (Vector): The size of the display as a Vector.
        use_lvgl (bool): Whether the LVGL library is being used for drawing.
    """

    def __init__(
        self,
        foreground: int = 0xFFFF,
        background: int = 0x0000,
        scale_x: float = 1.0,
        scale_y: float = 1.0,
        scale_position: bool = False,
        lcd_mode: int = 0,
    ) -> None:
        """Initialize the drawing context with colors and scaling.

        Args:
            foreground (int): The default color for drawing. Defaults to 0xFFFF.
            background (int): The default color for clearing. Defaults to 0x0000.
            scale_x (float): Horizontal scaling factor for drawing operations. Defaults to 1.0.
            scale_y (float): Vertical scaling factor for drawing operations. Defaults to 1.0.
            scale_position (bool): Whether to scale drawn element positions. Defaults to False.
            lcd_mode (int): The LCD mode (PSRAM or HEAP). Defaults to PSRAM.
        """
        super().__init__(scale_x, scale_y, scale_position, lcd_mode)

        self._background = background
        self._foreground = foreground

        self._size = Vector(self.width, self.height)
        self._font_default = FontSize(self.FONT_DEFAULT)
        self._font_size = Vector(
            self._font_default.width + self._font_default.spacing,
            self._font_default.height,
        )

        self.erase()

    def __del__(self):
        """Destructor to ensure cleanup on object deletion"""
        del self._size
        self._size = None
        del self._font_size
        self._font_size = None

    def __setattr__(self, name, value):
        """Set an lcd attribute, routing to the matching setter."""
        if name in ("_foreground", "foreground"):
            self.set_foreground(value)
        elif name in ("_background", "background"):
            self.set_background(value)
        elif name in ("_use_lvgl", "use_lvgl"):
            self.set_use_lvgl(value)
        else:
            super().__setattr__(name, value)

    @property
    def font(self) -> int:
        """Get the default font size"""
        return self._font_default.size

    @font.setter
    def font(self, font_size: int):
        """Set the default font size.

        Args:
            font_size (int): The new default font size.
        """
        self._font_default = FontSize(font_size)
        self._font_size.x, self._font_size.y = (
            self._font_default.width + self._font_default.spacing,
            self._font_default.height,
        )

    @property
    def font_size(self) -> Vector:
        """Get the font size"""
        return self._font_size

    @property
    def size(self) -> Vector:
        """Get the size of the display"""
        return self._size

    def get_font(self, font_size: int = -1):
        """Get the FontSize object for the specified font size.

        Args:
            font_size (int): The font size to look up. Defaults to the current font size.

        Returns:
            FontSize: The FontSize object for the given size.
        """
        return self._font_default if font_size == -1 else FontSize(font_size)

    def image(self, position: Vector, img):
        """Draw an image object to the back buffer.

        Args:
            position (Vector): The top-left position to draw the image.
            img (Image): The image object to draw.
        """
        _get_pixel = img.get_pixel
        _pixel = self._pixel
        for y in range(img.size.y):
            for x in range(img.size.x):
                color = _get_pixel(x, y)
                _pixel(position.x + x, position.y + y, color)

    def image_jpeg(self, position: Vector, path: str, storage=None, jpeg=None) -> bool:
        """Draw a JPEG image from a file path.

        Args:
            position (Vector): The top-left position to draw the image.
            path (str): The path to the JPEG file.
            storage: Storage instance for file access. Defaults to None.

        Returns:
            bool: True on success, False on failure.
        """
        _jpeg = jpeg

        try:
            if jpeg is None:
                from picoware.gui.jpeg import JPEG

                _jpeg = JPEG(screen_width=self._size.x, screen_height=self._size.y)
            return _jpeg is not None and _jpeg.draw(
                position.x, position.y, path, storage
            )
        except Exception as e:
            print("Error loading JPEG: %s" % str(e))
            return False

    def image_jpeg_buffer(self, position: Vector, buf, jpeg=None) -> bool:
        """Draw a JPEG image from bytes data into a BytesIO buffer.

        Args:
            position (Vector): The top-left position to draw the image.
            buf: Bytes data containing the JPEG image.

        Returns:
            bool: True on success, False on failure.
        """
        _jpeg = jpeg

        try:
            if jpeg is None:
                from picoware.gui.jpeg import JPEG

                _jpeg = JPEG(screen_width=self._size.x, screen_height=self._size.y)
            return _jpeg is not None and _jpeg.draw_buffer(position.x, position.y, buf)
        except Exception as e:
            print("Error loading JPEG from buffer: %s" % str(e))
            return False

    def image_bytearray_1bit(
        self, position: Vector, size: Vector, byte_data, invert: bool = False
    ) -> None:
        """Draw a 1-bit bitmap from packed byte_data (8 pixels per byte, row-aligned).

        Args:
            position (Vector): The top-left position to draw the image.
            size (Vector): The size of the image.
            byte_data: Packed 1-bit pixel data.
            invert (bool): Whether to invert the pixel values. Defaults to False.
        """
        width, height = size.x, size.y
        bytes_per_row = (width + 7) // 8  # Each row is padded to byte boundary

        # Unpack bits to 8-bit pixel values
        unpacked = bytearray(width * height)

        for y in range(height):
            row_start_byte = y * bytes_per_row
            for x in range(width):
                byte_offset = x // 8
                bit_position = 7 - (x % 8)  # MSB first
                byte_index = row_start_byte + byte_offset
                if byte_index < len(byte_data):
                    bit_value = (byte_data[byte_index] >> bit_position) & 1
                    if bit_value:  # Only write if bit is 1
                        unpacked[y * width + x] = 255

        self._bytearray(position.x, position.y, size.x, size.y, unpacked, invert)

    def image_bytearray_path(
        self,
        position: Vector,
        size: Vector,
        path: str,
        storage=None,
        seek=0,
        chunk_size=0,
        invert=False,
        loop=False,
        buffer: bytearray = None,
    ):
        """Draw an image from an 8-bit bytearray file stored on disk.

        The file holds row-major 8-bit pixel data (one byte per pixel). When the
        image is larger than a single read it is blitted in row-aligned chunks,
        each drawn at its correct offset so the whole image appears.

        Args:
            position (Vector): The top-left position to draw the image.
            size (Vector): The size of the image.
            path (str): The path to the bytearray file.
            storage: Storage instance for file access. Defaults to None.
            seek (int): Byte offset to start reading from. Defaults to 0.
            chunk_size (int): Bytes to read per chunk. Defaults to 0 (read all).
            Reads are aligned to full rows so each blit is a valid rectangle.
            invert (bool): Whether to invert the pixel values. Defaults to False.
            loop (bool): If True, keep drawing chunks (wrapping to the top)
            until the entire buffer is read. If False, draw only the first
            chunk and stop. Defaults to False.
            buffer (bytearray): Optional pre-allocated buffer for reading chunks. Defaults to None.
        """
        width, height = size.x, size.y
        if width <= 0 or height <= 0:
            return
        try:
            if storage is not None and storage.exists(path):
                file = storage.file_open(path)
                row_bytes = width
                row = 0
                byte_offset = 0
                _bytearray = self._bytearray
                while True:
                    rows_left = height - row
                    if chunk_size <= 0:
                        block_bytes = rows_left * row_bytes
                    else:
                        block_bytes = min(chunk_size, rows_left * row_bytes)
                        block_bytes = (block_bytes // row_bytes) * row_bytes
                        if block_bytes == 0:
                            block_bytes = row_bytes
                    if buffer is None:
                        byte_array = storage.file_read(
                            file, seek + byte_offset, block_bytes, decode=False
                        )
                        if not byte_array:
                            break
                        rows_in_block = len(byte_array) // row_bytes
                        if rows_in_block == 0:
                            break
                        _bytearray(
                            position.x,
                            position.y + row,
                            width,
                            rows_in_block,
                            byte_array,
                            invert,
                        )
                    else:
                        _count = storage.file_readinto(file, buffer)
                        if _count <= 0:
                            break
                        rows_in_block = _count // row_bytes
                        if rows_in_block == 0:
                            break
                        _bytearray(
                            position.x,
                            position.y + row,
                            width,
                            rows_in_block,
                            buffer,
                            invert,
                        )
                    row += rows_in_block
                    byte_offset += rows_in_block * row_bytes
                    if not loop:
                        break
                    if row >= height:
                        row = 0
                storage.file_close(file)
        except Exception as e:
            print("Error loading bytearray image: %s" % str(e))

    def len(self, text: str, font_size: int = -1) -> int:
        """Calculate the pixel width of a text string for a given font size.

        Args:
            text (str): The text to measure.
            font_size (int): The font size to use. Defaults to the current font size.

        Returns:
            int: The pixel width of the text.
        """
        font = self.get_font(font_size)
        length = len(text)
        return length * (font.width + font.spacing)
