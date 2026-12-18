# Chord shapes: fingering diagrams for the seven chords of a key. Hear them, flip
# between voicings, and with a capo see the shape you actually finger.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_SPACE,
    BUTTON_M, BUTTON_S, BUTTON_V, BUTTON_PLUS, BUTTON_EQUAL, BUTTON_MINUS,
)
from spad import theory, shapes
from spad import blades as bl
from spad.ui import V, FG, F_HINT, F_HUGE, SELECT, KEYS


def current(a):
    """(chord name, name of the shape to finger, its voicings) for the shown chord."""
    key = KEYS[a.ck]
    ch = theory.diatonic(key, "minor" if a.cminor else "major", a.sevenths)
    a.sh %= 7
    name = ch[a.sh]
    fing = theory.everyday(theory.transpose_chord(name, -a.ccapo)) if a.ccapo else name
    return ch, name, fing, shapes.voicings(fing)


def draw(a):
    d, col = a.d, a.accent()
    ch, name, fing, vs = current(a)
    a.begin("Shapes: %s %s" % (KEYS[a.ck], "minor" if a.cminor else "major"),
            "L/R chord  Up/Dn key  Enter hear  V shape  +/- capo",
            "capo %d" % a.ccapo if a.ccapo else "")
    # the seven chords of the key across the top
    y = a.body_top
    cellw = (a.W - 8) // 7
    hw = a.W // a.hcols
    for i, c in enumerate(ch):
        x = 4 + i * cellw
        if i == a.sh:
            a.sel_bar(x, y - 3, cellw - 2, a.lh + 5, col)
        a.t(V(x + 5, y + 2), c[: (cellw - 7) // hw], FG if i == a.sh else bl.BARTEXT, F_HINT)
    hcw, hch = a.metrics(F_HUGE)
    ny = y + a.lh + 26
    a.t(V(12, ny), name[: 150 // hcw], FG, F_HUGE)
    ty = ny + hch + 8
    a.t(V(12, ty), "chord %s" % theory.ROMAN[a.sh], bl.MUTED)
    if a.ccapo:
        a.t(V(12, ty + a.lh), "finger it as %s" % fing, bl.shade(col, 175))
    a.t(V(12, a.bottom() - a.lh - 2), "M major/minor   S sevenths", bl.MUTED)
    if not vs:
        a.t(V(12, ty + a.lh * 3), "No shape for this chord", bl.MUTED)
        a.end()
        return
    a.shv %= len(vs)
    fr = vs[a.shv]
    a.t(V(12, ty + a.lh * 3), shapes.label(fr), bl.shade(col, 175))
    a.t(V(12, ty + a.lh * 4), "E A D G B E", bl.MUTED)
    a.t(V(12, ty + a.lh * 6), "shape %d of %d" % (a.shv + 1, len(vs)), bl.BARTEXT)
    # fretboard: 6 strings across, 5 frets down
    gx, gy, sw, fh = 172, ny + 22, 24, 30
    first = shapes.window(fr)
    if first == 1:
        d.fill_rectangle(V(gx - 1, gy - 4), V(5 * sw + 3, 5), FG)  # the nut
    else:
        a.t(V(gx - 5 * a.cw, gy + fh // 2 - 6), "%dfr" % first, bl.BARTEXT)
    for k in range(6):
        d.fill_rectangle(V(gx, gy + k * fh), V(5 * sw + 1, 1), bl.MUTED)
    for s in range(6):
        d.fill_rectangle(V(gx + s * sw, gy), V(2 if s < 3 else 1, 5 * fh), bl.BARTEXT)
    for s, f in enumerate(fr):
        x = gx + s * sw
        if f < 0:
            a.t(V(x - a.cw // 2 + 1, gy - 20), "x", bl.MUTED)
        elif f == 0:
            d.circle(V(x, gy - 13), 5, FG)
        else:
            cy = gy + (f - first) * fh + fh // 2
            d.fill_circle(V(x, cy), 10, bl.shade(col, 150))
            d.fill_circle(V(x, cy), 8, col)
    a.end()


def key(a, b):
    if b == BUTTON_LEFT:
        a.sh, a.shv = (a.sh - 1) % 7, 0
    elif b == BUTTON_RIGHT:
        a.sh, a.shv = (a.sh + 1) % 7, 0
    elif b == BUTTON_UP:
        a.ck, a.shv = (a.ck + 1) % len(KEYS), 0
    elif b == BUTTON_DOWN:
        a.ck, a.shv = (a.ck - 1) % len(KEYS), 0
    elif b == BUTTON_M:
        a.cminor, a.shv = not a.cminor, 0
    elif b == BUTTON_S:
        a.sevenths, a.shv = not a.sevenths, 0
    elif b == BUTTON_V:
        a.shv += 1
    elif b in (BUTTON_PLUS, BUTTON_EQUAL):
        a.ccapo, a.shv = min(12, a.ccapo + 1), 0
    elif b == BUTTON_MINUS:
        a.ccapo, a.shv = max(0, a.ccapo - 1), 0
    elif b == BUTTON_SPACE or b in SELECT:
        _ch, name, _fing, vs = current(a)
        if vs and not a.strum(vs[a.shv % len(vs)], a.ccapo, alt=shapes.shape(name)):
            a.flash("No sound on this device")
    elif b == BUTTON_BACK:
        a.back()
