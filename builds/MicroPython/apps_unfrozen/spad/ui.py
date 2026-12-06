# Shared UI constants for the app core and its screen modules (spad/scr_*.py).
from picoware.system.vector import Vector
from picoware.system.colors import TFT_BLACK, TFT_WHITE, TFT_CYAN, TFT_YELLOW, TFT_GREEN
from picoware.system.buttons import (
    BUTTON_CENTER, BUTTON_OK, BUTTON_ENTER,
    BUTTON_0, BUTTON_1, BUTTON_2, BUTTON_3, BUTTON_4, BUTTON_5, BUTTON_6, BUTTON_7, BUTTON_8, BUTTON_9,
)

VERSION = "1.5"
SND = "/picoware/apps/spad/snd/"  # instrument sounds (tools/make_sounds.py)
SELECT = (BUTTON_CENTER, BUTTON_OK, BUTTON_ENTER)
DIGITS = {BUTTON_0: 0, BUTTON_1: 1, BUTTON_2: 2, BUTTON_3: 3, BUTTON_4: 4,
          BUTTON_5: 5, BUTTON_6: 6, BUTTON_7: 7, BUTTON_8: 8, BUTTON_9: 9}
KEYS = ("C", "G", "D", "A", "E", "B", "F#", "F", "Bb", "Eb", "Ab", "Db")
SIGS = ("2/4", "3/4", "4/4", "6/8")
FG, BG, HI, YELLOW, GREEN = TFT_WHITE, TFT_BLACK, TFT_CYAN, TFT_YELLOW, TFT_GREEN
F_HINT, F_BODY, F_BIG, F_HUGE = 0, 1, 2, 4  # Picoware font sizes 5x8, 7x12, 11x16, 17x24


def V(x, y):
    return Vector(x, y)
