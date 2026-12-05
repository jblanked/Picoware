"""Temperature and relative humidity from a DHT11 on a configurable GPIO pin."""

from picoware.system.boards import (
    BOARD_ID, BOARD_FLIPPER_ZERO, BOARD_CROWPANEL_WATCH_2_01,
    BOARD_HAS_TOUCH, BOARD_HAS_PICOCALC, BOARD_HAS_RP2040, BOARD_HAS_RP2350,
    BOARD_WAVESHARE_1_28_RP2350, BOARD_WAVESHARE_1_43_RP2350,
)
from picoware.system.buttons import BUTTON_BACK, BUTTON_LEFT, BUTTON_ESCAPE
from picoware.system.colors import TFT_WHITE
from picoware.system.font import FONT_SMALL, FONT_MEDIUM, FONT_XTRA_LARGE

APP_NAME = "DHT11-Sensor_read"
SAMPLE_MS = 2000

# SimpleRPN's RGB565 shell, LCD and key colors.
SHELL = 0x0882
EDGE = 0x5B2C
SHADOW = 0x0041
LCD = 0xB614
LCD_INK = 0x1923
LCD_LABEL = 0x4AC9
KEY = 0x31E7
KEY_TOP = 0x4AAA
AMBER = 0xF527
MUTED = 0xA554
ERROR = 0xF32A

WAITING = "Waiting"

_reader = None
_task_id = None
_displayed = None
_pin_label = ""
_back_box = None
_touch_held = False


class _Reader:
    def __init__(self, driver, pin):
        self.sensor = driver(pin)
        self.reading = ("--", "--", WAITING)

    def sample(self):
        sensor = self.sensor
        try:
            sensor.pin.init(sensor.pin.IN, sensor.pin.PULL_UP)
            sensor.measure()
            reading = ("%d C" % sensor.temperature(), "%d %%" % sensor.humidity(), "")
        except OSError:
            reading = ("--", "--", "Retry: timeout")
        except Exception:
            # MicroPython's DHT driver raises a plain Exception on a bad checksum.
            reading = ("--", "--", "Retry: bad data")
        finally:
            sensor.pin.init(sensor.pin.IN, getattr(sensor.pin, "PULL_NONE", None))
        self.reading = reading


def _scaled_value(draw, right, center_y, value, font, scale):
    x = right - draw.len(value, font) * scale
    y = center_y - (8 + 4 * font) * scale // 2
    if scale == 1:
        draw._text(x, y, value, LCD_INK, font)
        return
    from picoware.system.font import Font

    glyphs = Font()
    w, h = glyphs.get_width(font), glyphs.get_height(font)
    step = (w + glyphs.get_spacing(font)) * scale
    stride = (w + 7) // 8
    for char in value:
        bits = glyphs.get_character(font, ord(char))
        for row in range(h):
            start = 0
            for col in range(w + 1):
                if col == w or not bits[row * stride + col // 8] & (128 >> (col % 8)):
                    if col > start:
                        draw._fill_rectangle(x + start * scale, y + row * scale,
                                             (col - start) * scale, scale, LCD_INK)
                    start = col + 1
        x += step


def _readout(draw, x, y, width, height, label, value):
    draw._fill_rectangle(x + 1, y + 2, width, height, SHADOW)
    draw._fill_rectangle(x, y, width, height, EDGE)
    draw._fill_rectangle(x + 2, y + 2, width - 4, height - 4, LCD)
    pad = min(13, max(5, width // 18))
    font = FONT_SMALL if draw.len(label, FONT_SMALL) <= width - 2 * pad else 0
    label_y = y + min(12, height // 8)
    draw._text(x + pad, label_y, label, LCD_LABEL, font)
    rule_y = label_y + (12 if font else 8) + max(3, height // 15)
    draw._fill_rectangle(x + pad, rule_y, width - 2 * pad, 1, LCD_LABEL)
    remaining = y + height - rule_y - 2
    font = FONT_XTRA_LARGE
    while font and (8 + 4 * font > remaining or draw.len(value, font) > width - 2 * pad):
        font -= 1
    scale = max(1, min(3, remaining // 48, (width - 2 * pad) // draw.len(value, font)))
    _scaled_value(draw, x + width - pad, rule_y + 1 + remaining // 2, value, font, scale)


def _draw(view_manager, reading):
    global _back_box
    draw = view_manager.draw
    temperature, humidity, status = reading
    width, height = int(draw.size.x), int(draw.size.y)
    # The two round LCDs only show the pixels inside their circular bezel.
    if BOARD_ID in (BOARD_WAVESHARE_1_28_RP2350, BOARD_WAVESHARE_1_43_RP2350):
        width = height = min(width, height) * 70 // 100
    width = min(width, 800)
    height = min(height, max(320, width * 3))
    x, y = (draw.size.x - width) // 2, (draw.size.y - height) // 2
    tiny = height <= 80
    margin = 2 if tiny else min(12, width // 24)
    left, right = x + margin, x + width - margin
    draw.fill_screen(0 if tiny else SHELL)
    title_font = 0 if tiny else FONT_MEDIUM
    pin_font = 0 if width < 240 else FONT_SMALL
    pin_width = draw.len(_pin_label, pin_font)
    while title_font and draw.len(APP_NAME, title_font) + pin_width + 6 > right - left:
        title_font -= 1
    title = APP_NAME if draw.len(APP_NAME, title_font) + pin_width + 6 <= right - left else "DHT11"
    draw._text(left, y + margin, title, TFT_WHITE, title_font)
    draw._text(right - pin_width, y + margin, _pin_label, TFT_WHITE if tiny else AMBER, pin_font)

    if tiny:
        for i, (label, value) in enumerate((("Temp", temperature), ("Humidity", humidity))):
            row_y = y + 13 + 19 * i
            draw._fill_rectangle(left, row_y, right - left, 17, TFT_WHITE)
            draw._text(left + 3, row_y + 5, label, 0, 0)
            draw._text(right - 3 - draw.len(value, FONT_SMALL), row_y + 3, value, 0, FONT_SMALL)
        bar_y, bar_height, back_width = y + height - 12, 12, 29
    else:
        bar_height = min(44, max(25, height // 7))
        bar_y = y + height - margin - bar_height
        top = y + min(48, max(24, height // 7))
        gap = min(12, max(5, height // 25))
        area = bar_y - top - gap
        if width > height:
            cell = (right - left - gap) // 2
            _readout(draw, left, top, cell, area, "TEMPERATURE", temperature)
            _readout(draw, left + cell + gap, top, cell, area, "RELATIVE HUMIDITY", humidity)
        else:
            cell = (area - gap) // 2
            _readout(draw, left, top, right - left, cell, "TEMPERATURE", temperature)
            _readout(draw, left, top + cell + gap, right - left, cell, "RELATIVE HUMIDITY", humidity)
        back_width = min(60, max(38, width // 5))
        draw._fill_rectangle(left, bar_y, right - left, 1, EDGE)

    key_x = right - back_width
    key_y = bar_y if tiny else bar_y + 3
    key_h = bar_height if tiny else bar_height - 4
    _back_box = (key_x, key_y, back_width, key_h)
    draw._fill_rectangle(key_x, key_y, back_width, key_h, TFT_WHITE if tiny else KEY)
    if not tiny:
        draw._fill_rectangle(key_x + 1, key_y + 1, back_width - 2, 1, KEY_TOP)
    font = 0 if tiny or back_width < 42 else FONT_SMALL
    draw._text(key_x + (back_width - draw.len("BACK", font)) // 2,
               key_y + (key_h - 8 - 4 * font) // 2, "BACK", 0 if tiny else TFT_WHITE, font)
    status = status or "Live / 2 s"
    color = MUTED if status == "Live / 2 s" else AMBER if status == WAITING else ERROR
    font = FONT_SMALL if not tiny and draw.len(status, FONT_SMALL) <= key_x - left - 4 else 0
    draw._text(left, key_y + (key_h - 8 - 4 * font) // 2, status, TFT_WHITE if tiny else color, font)
    draw.swap()


def _data_pin(view_manager):
    # Settings are keyed by board name so moving an SD card cannot select
    # a pin intended for different hardware.
    path = "picoware/settings/dht11.json"
    default = 28 if BOARD_HAS_PICOCALC and (BOARD_HAS_RP2040 or BOARD_HAS_RP2350) else None
    if view_manager.storage.active:
        if not view_manager.storage.exists(path):
            return default
        raw = view_manager.storage.read(path)
    else:
        try:
            with open("/" + path) as config:
                raw = config.read()
        except OSError as error:
            if error.args and error.args[0] == 2:
                return default
            raise
    from json import loads

    pins = loads(raw)
    if not isinstance(pins, dict):
        raise ValueError("Expected a mapping of board names to DATA pins")
    return pins.get(view_manager.board_name, default)


def start(view_manager):
    global _reader, _task_id, _displayed, _pin_label, _touch_held
    _reader = None
    _task_id = None
    _pin_label = ""
    _touch_held = bool(getattr(view_manager.input_manager, "touch_down", False))
    status = "Set DATA pin"
    try:
        data_pin = _data_pin(view_manager)
        if data_pin is not None:
            if type(data_pin) not in (int, str):
                raise ValueError("Invalid pin")
            from machine import Pin
            from dht import DHT11

            pin = Pin(data_pin)
            _pin_label = "GP%d" % data_pin if type(data_pin) is int else str(data_pin)[:8]
            _reader = _Reader(DHT11, pin)
    except (ImportError, AttributeError):
        status = "No DHT driver"
    except (ValueError, TypeError, OSError):
        status = "Invalid setup"

    _displayed = _reader.reading if _reader else ("--", "--", status)
    _draw(view_manager, _displayed)
    if _reader:
        _task_id = view_manager.thread_manager.every(
            APP_NAME, _reader.sample, SAMPLE_MS, threaded=BOARD_ID != BOARD_FLIPPER_ZERO
        )
    return True


def run(view_manager):
    global _displayed, _touch_held
    button = view_manager.button
    if BOARD_HAS_TOUCH or BOARD_ID == BOARD_CROWPANEL_WATCH_2_01:
        inp = view_manager.input_manager
        point = inp.point
        if point and point != (0, 0) and point[0] >= 0 and point[1] >= 0:
            x, y, w, h = _back_box
            pressed = not _touch_held and x <= point[0] < x + w and y <= point[1] < y + h
            _touch_held = True
            inp.reset()
            button = BUTTON_BACK if pressed else -1
        elif not getattr(inp, "touch_down", False):
            _touch_held = False
    if button in (BUTTON_BACK, BUTTON_LEFT, BUTTON_ESCAPE):
        view_manager.back()
        return
    if _reader and _reader.reading != _displayed:
        _displayed = _reader.reading
        _draw(view_manager, _displayed)


def stop(view_manager):
    global _reader, _task_id, _displayed
    if _task_id is not None:
        view_manager.thread_manager.remove_task(_task_id)
    _task_id = None
    _reader = None
    _displayed = None
