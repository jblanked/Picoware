# Chord helper: the seven chords of a key, common progressions, capo maths.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK,
    BUTTON_S, BUTTON_PLUS, BUTTON_EQUAL, BUTTON_MINUS,
)
from spad import theory
from spad import blades as bl
from spad.ui import V, FG, YELLOW, F_BIG, SELECT, KEYS


def draw(a):
    key = KEYS[a.ck]
    mode = "minor" if a.cminor else "major"
    ch = theory.diatonic(key, mode, a.sevenths)
    a.begin("Chords: %s %s" % (key, mode), "L/R key  Up/Dn mode  S 7ths  +/- capo  Enter shapes")
    y = a.body_top
    romans = theory.ROMAN
    for i, c in enumerate(ch):
        r = romans[i] if not a.cminor else romans[i].lower() if i in (0, 3, 4) else romans[i]
        a.t(V(8, y), "%-4s  %s" % (r, c), FG, F_BIG)
        y += a.blh - 4
    y += 4
    for name, degs in theory.PROGRESSIONS[:4]:
        a.t(V(8, y), (name + ": " + " ".join(theory.progression(key, mode, degs, a.sevenths)))[: a.cols - 2], YELLOW)
        y += a.lh
    a.t(V(8, y + 4), "Capo %d -> play %s shapes" % (a.ccapo, theory.capo_shapes(key, a.ccapo)),
        bl.shade(a.accent(), 175))
    a.end()


def key(a, b):
    if b == BUTTON_LEFT:
        a.ck = (a.ck - 1) % len(KEYS)
    elif b == BUTTON_RIGHT:
        a.ck = (a.ck + 1) % len(KEYS)
    elif b in (BUTTON_UP, BUTTON_DOWN):
        a.cminor = not a.cminor
    elif b == BUTTON_S:
        a.sevenths = not a.sevenths
    elif b in (BUTTON_PLUS, BUTTON_EQUAL):
        a.ccapo = min(12, a.ccapo + 1)
    elif b == BUTTON_MINUS:
        a.ccapo = max(0, a.ccapo - 1)
    elif b in SELECT:
        a.sh = a.shv = 0
        a.go("shapes")
    elif b == BUTTON_BACK:
        a.back()
