# Tuning notes: plays the pitch each string should be tuned to (tune by ear).
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_SPACE,
    BUTTON_A, BUTTON_O,
)
from spad import theory
from spad import blades as bl
from spad.ui import V, FG, F_BIG, F_HINT, F_HUGE, SELECT

# name, MIDI note of each string from the lowest
TUNINGS = (("Standard", (40, 45, 50, 55, 59, 64)), ("Drop D", (38, 45, 50, 55, 59, 64)),
           ("Half step down", (39, 44, 49, 54, 58, 63)), ("Open G", (38, 43, 50, 55, 59, 62)),
           ("DADGAD", (38, 45, 50, 55, 57, 62)), ("Bass", (28, 33, 38, 43)))


def enter(a):
    if not hasattr(a, "toct"):
        a.toct = 1  # octaves added so small speakers can carry the low strings
    a.tnow = -1     # string sounding right now (for the screen)


def notes(a):
    name, ms = TUNINGS[a.tun % len(TUNINGS)]
    a.tstr %= len(ms)
    return name, ms


def up(a, m):
    return a.toct + (1 if m < 36 else 0)  # bass strings need one more octave


def draw(a):
    d, col = a.d, a.accent()
    name, ms = notes(a)
    a.begin("Tuning notes", "L/R string  Enter hear  A all  Up/Dn tune  O octave")
    y = a.body_top + 8
    a.t(V(12, y), name, FG, F_BIG)
    a.t(V(12, y + a.blh), "tuning %d of %d" % (a.tun % len(TUNINGS) + 1, len(TUNINGS)), bl.MUTED)
    n = len(ms)
    cellw = (a.W - 16) // n
    by = y + a.blh + a.lh + 22
    hcw, hch = a.metrics(F_HUGE)
    hw = a.W // a.hcols
    for i, m in enumerate(ms):
        x = 8 + i * cellw
        if i == a.tnow:
            d.fill_rectangle(V(x + 1, by - 6), V(cellw - 4, hch + 44), FG)
            d.fill_rectangle(V(x + 3, by - 4), V(cellw - 8, hch + 40), col)
        elif i == a.tstr:
            a.sel_bar(x + 1, by - 6, cellw - 4, hch + 44, col)
        else:
            d.fill_rectangle(V(x + 1, by - 6), V(cellw - 4, hch + 44), bl.shade(col, 40))
        nm = theory.note_name(m % 12)
        a.t(V(x + (cellw - len(nm) * hcw) // 2, by), nm, FG, F_HUGE)
        hz = "%d Hz" % theory.midi_hz(m)
        a.t(V(x + (cellw - len(hz) * hw) // 2, by + hch + 8), hz, FG, F_HINT)
        st = "string %d" % (n - i)
        a.t(V(x + (cellw - len(st) * hw) // 2, by + hch + 22), st, bl.BARTEXT, F_HINT)
    y = by + hch + 54
    how = ("true pitch", "played one octave up", "played two octaves up")[min(2, a.toct)]
    a.t(V(12, y), "Sound: " + how, bl.BARTEXT)
    a.t(V(12, y + a.lh + 2), "Match the string to the note you hear.", bl.MUTED)
    if not a.sound_ok:
        a.t(V(12, y + a.lh * 2 + 6), "No sound on this device", FG)
    a.end()


def play(a, i, ms=1100):
    """Light string i on screen, then sound it (the note blocks until it ends)."""
    m = notes(a)[1][i]
    a.tnow = i
    draw(a)
    ok = a.beep(theory.midi_hz(m + 12 * up(a, m)), 0, ms)
    a.tnow = -1
    return ok


def key(a, b):
    name, ms = notes(a)
    if b == BUTTON_LEFT:
        a.tstr = (a.tstr - 1) % len(ms)
    elif b == BUTTON_RIGHT:
        a.tstr = (a.tstr + 1) % len(ms)
    elif b == BUTTON_UP:
        a.tun, a.tstr = (a.tun + 1) % len(TUNINGS), 0
    elif b == BUTTON_DOWN:
        a.tun, a.tstr = (a.tun - 1) % len(TUNINGS), 0
    elif b == BUTTON_O:
        a.toct = (a.toct + 1) % 3
    elif b == BUTTON_SPACE or b in SELECT:
        play(a, a.tstr)
    elif b == BUTTON_A:
        for i in range(len(ms)):
            if not play(a, i, 650):
                break
    elif b == BUTTON_BACK:
        a.back()
