"""Temperature and relative humidity from a DHT11 on the PicoCalc header."""

from picoware.system.buttons import BUTTON_BACK, BUTTON_LEFT
from picoware.system.colors import TFT_WHITE
from picoware.system.font import FONT_SMALL, FONT_MEDIUM, FONT_XTRA_LARGE

APP_NAME = "DHT11-Sensor_read"
DATA_PIN = 28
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

WAITING = "Waiting for sensor"

_reader = None
_task_id = None
_displayed = None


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
            reading = ("--", "--", "No response - retrying")
        except Exception:
            # MicroPython's DHT driver raises a plain Exception on a bad checksum.
            reading = ("--", "--", "Read failed - retrying")
        finally:
            sensor.pin.init(sensor.pin.IN, None)
        self.reading = reading


def _readout(draw, top, label, value):
    width = draw.size.x - 24
    draw._fill_rectangle(14, top + 3, width, 96, SHADOW)
    draw._fill_rectangle(12, top, width, 96, EDGE)
    draw._fill_rectangle(14, top + 2, width - 4, 92, LCD)
    draw._text(25, top + 12, label, LCD_LABEL, FONT_SMALL)
    draw._fill_rectangle(25, top + 33, width - 26, 1, LCD_LABEL)
    right = 12 + width - 13
    draw._text(right - draw.len(value, FONT_XTRA_LARGE), top + 48,
               value, LCD_INK, FONT_XTRA_LARGE)


def _draw(view_manager, reading):
    draw = view_manager.draw
    temperature, humidity, status = reading
    width = draw.size.x
    draw.fill_screen(SHELL)
    draw._text(12, 14, APP_NAME, TFT_WHITE, FONT_MEDIUM)
    pin = "GP%d" % DATA_PIN
    draw._text(width - 12 - draw.len(pin, FONT_SMALL), 17, pin, AMBER, FONT_SMALL)
    _readout(draw, 48, "TEMPERATURE", temperature)
    _readout(draw, 157, "RELATIVE HUMIDITY", humidity)

    y = draw.size.y - 53
    draw._fill_rectangle(12, y, width - 24, 1, EDGE)
    status_color = ERROR if status and status != WAITING else AMBER
    draw._fill_rectangle(12, y + 23, 5, 5, status_color)
    draw._text(24, y + 19, status or "Live / %d s" % (SAMPLE_MS // 1000),
               status_color if status else MUTED, FONT_SMALL)
    x = width - 72
    draw._fill_rectangle(x + 2, y + 12, 60, 30, SHADOW)
    draw._fill_rectangle(x, y + 10, 60, 30, KEY)
    draw._fill_rectangle(x + 1, y + 11, 58, 1, KEY_TOP)
    draw._text(x + (60 - draw.len("BACK", FONT_SMALL)) // 2, y + 19,
               "BACK", TFT_WHITE, FONT_SMALL)
    draw.swap()


def start(view_manager):
    global _reader, _task_id, _displayed
    from picoware.system.boards import BOARD_ID, BOARD_PICOCALC_PICO_2W

    if BOARD_ID != BOARD_PICOCALC_PICO_2W:
        view_manager.alert("DHT11 requires a PicoCalc Pico 2 W.")
        return False
    try:
        from dht import DHT11
        from machine import Pin
    except ImportError:
        view_manager.alert("The DHT11 driver is missing.")
        return False

    _reader = _Reader(DHT11, Pin(DATA_PIN))
    _displayed = _reader.reading
    _draw(view_manager, _displayed)
    _task_id = view_manager.thread_manager.every(APP_NAME, _reader.sample, SAMPLE_MS)
    return True


def run(view_manager):
    global _displayed
    if view_manager.button in (BUTTON_BACK, BUTTON_LEFT):
        view_manager.back()
        return
    reading = _reader.reading
    if reading != _displayed:
        _draw(view_manager, reading)
        _displayed = reading


def stop(view_manager):
    global _reader, _task_id, _displayed
    if _task_id is not None:
        view_manager.thread_manager.remove_task(_task_id)
    _task_id = None
    _reader = None
    _displayed = None
