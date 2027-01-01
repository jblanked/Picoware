"""Image - Native 2D image structure for the game engine.

Args:
    size (Vector): Image width and height.
    is_8bit (bool): Whether the image uses 8-bit graphics.
    data (bytes-like or None): Optional raw pixel data. Defaults to None.
    path (str): Optional file path for image data. Defaults to "".
    mask (bytes-like or None): Optional 1-bit transparency mask.
    psram_address (int or None): Optional PSRAM address for image data. Defaults to None.
    psram_mask_address (int or None): Optional PSRAM address for the image mask. Defaults to None.

Pixel data, masks, and paths are copied into native-owned storage, so the
original Python buffers and strings do not need to remain alive.

Attributes:
    size (Vector): Image size in pixels. Writable.

Methods:
    - open_storage(path, buffer_size=2048, buffer=None): Set path to stream from storage with optional buffer size and buffer. Returns True on success.
    - set_size(size): Set the image size.
    - __del__(): Release the native image resources.
"""

from engine import Image
