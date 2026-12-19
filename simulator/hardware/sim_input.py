"""Host keyboard transport for the firmware-native input module and engine."""

import picoware_keyboard
import sim_runtime
import picoware_boards
from waveshare_touch import (
    TOUCH_GESTURE_CLICK, TOUCH_GESTURE_DOWN, TOUCH_GESTURE_LEFT,
    TOUCH_GESTURE_LONG_PRESS, TOUCH_GESTURE_RIGHT, TOUCH_GESTURE_UP,
)

_GESTURE_BUTTONS = {
    TOUCH_GESTURE_UP: 0, TOUCH_GESTURE_DOWN: 1, TOUCH_GESTURE_RIGHT: 2,
    TOUCH_GESTURE_LEFT: 3, TOUCH_GESTURE_CLICK: 4, TOUCH_GESTURE_LONG_PRESS: 5,
}

_gesture_poll_ms = None
_last_touch_ms = None
_touch_sample = (0, 0, 0, False)


def init():
    global _last_touch_ms, _touch_sample, _gesture_poll_ms
    _last_touch_ms = None
    _touch_sample = (0, 0, 0, False)
    _gesture_poll_ms = None
    if picoware_boards.BOARD_ID == picoware_boards.BOARD_WAVESHARE_2_06:
        import gpio_buttons
        gpio_buttons.init()
    picoware_keyboard.init()
    return True


def deinit():
    if picoware_boards.BOARD_ID == picoware_boards.BOARD_WAVESHARE_2_06:
        import gpio_buttons
        gpio_buttons.deinit()
    picoware_keyboard.deinit()


def touch_state():
    return _touch_sample


def _touch_button(x, y):
    width, height = picoware_boards.get_display_size(picoware_boards.BOARD_ID)
    if x <= width * 15 // 100 and y <= height * 12 // 100:
        return 5
    if x >= width * 85 // 100 and height * 30 // 100 <= y <= height * 70 // 100:
        return 2
    if x <= width * 15 // 100 and height * 30 // 100 <= y <= height * 70 // 100:
        return 3
    if width * 20 // 100 <= x <= width * 80 // 100 and y <= height * 20 // 100:
        return 0
    if width * 20 // 100 <= x <= width * 80 // 100 and y >= height * 80 // 100:
        return 1
    if width * 40 // 100 <= x <= width * 60 // 100 and height * 40 // 100 <= y <= height * 60 // 100:
        return 4
    return -1


def read():
    global _last_touch_ms, _touch_sample, _gesture_poll_ms
    # Native games poll here without returning to Python Input.button.
    sim_runtime.input_polled()
    if picoware_boards.BOARD_HAS_TOUCH:
        waveshare_s3 = picoware_boards.BOARD_ID == picoware_boards.BOARD_WAVESHARE_2_06
        if waveshare_s3:
            import gpio_buttons
            key = gpio_buttons.get_key()
            if key:
                _touch_sample = None  # GPIO took priority, no new touch sample.
                return key
        x, y = sim_runtime.touch_point()
        gesture_board = picoware_boards.BOARD_ID == picoware_boards.BOARD_WAVESHARE_1_28_RP2350
        if gesture_board:
            now = sim_runtime._ticks_ms()
            gesture = 0
            if _gesture_poll_ms is None or sim_runtime._ticks_diff(now, _gesture_poll_ms) >= 100:
                _gesture_poll_ms = now
                gesture = sim_runtime.take_touch_gesture()
            if gesture:
                _touch_sample = (x, y, gesture, True)
                return _GESTURE_BUTTONS.get(gesture, -1)
            _touch_sample = (0, 0, 0, False)
        else:
            pressed = (x, y) != (0, 0)
            _touch_sample = (x, y, 0, pressed)
            if not pressed:
                _last_touch_ms = None
            else:
                now = sim_runtime._ticks_ms()
                if _last_touch_ms is None or (
                    waveshare_s3 and sim_runtime._ticks_diff(now, _last_touch_ms) >= 100
                ):
                    _last_touch_ms = now
                    return _touch_button(x, y)
    else:
        _touch_sample = (0, 0, 0, False)
    key = picoware_keyboard.get_key_nonblocking()
    return -1 if key is None else key
