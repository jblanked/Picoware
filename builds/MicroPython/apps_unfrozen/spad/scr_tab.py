# Tab editor for guitar, bass and drums, with playback through the speakers.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_SPACE,
    BUTTON_BACKSPACE, BUTTON_DELETE, BUTTON_N, BUTTON_COMMA, BUTTON_PERIOD,
    BUTTON_H, BUTTON_P, BUTTON_S, BUTTON_L, BUTTON_B, BUTTON_R, BUTTON_V, BUTTON_X,
    BUTTON_O, BUTTON_G, BUTTON_F, BUTTON_D, BUTTON_C, BUTTON_AT, BUTTON_HASH,
    BUTTON_PLUS, BUTTON_EQUAL,
)
from spad import tabs
from spad import blades as bl
from spad.ui import V, FG, HI, YELLOW, SELECT, DIGITS


NOTE_MS = 700  # a plucked note or drum hit rings 0.6 s at most; a little spare


def enter(a):
    a.tplay = None
    a.tnext = None
    if a.tauto:
        a.tauto = False
        start(a)


def draw(a):
    t, d = a.tab, a.d
    drums = t["inst"] == "drums"
    a.begin(t["name"],
            "Enter hit  x o X g f d @ #  Bksp  N bar  Space play" if drums
            else "0-9 fret  h p s l b r v x  Bksp  N bar  Space play",
            "bar %d/%d" % (a.tbar + 1, len(t["bars"])))
    steps = t["steps"]
    x0 = 4 + a.cw * 3
    cw = (a.W - x0 - 4) // steps
    y0 = a.body_top + 4
    labels = tabs.row_labels(t)
    nr = tabs.n_rows(t)
    rh = min(a.lh * 2, (a.bottom() - y0 - a.lh * 2) // nr)
    col = a.accent()
    if a.tplay is not None:  # playhead: light the whole column being played
        d.fill_rectangle(V(x0 + a.tstep * cw, y0 - 1), V(cw, nr * rh), bl.shade(col, 55))
    for r in range(nr):
        y = y0 + r * rh
        ty = y + (rh - a.ch) // 2
        a.t(V(4, ty), labels[r], HI)
        for s in range(steps):
            x = x0 + s * cw
            tok = tabs.get_cell(t, a.tbar, s, r)
            if s == a.tstep and r == a.trow and a.tplay is None:
                d.fill_rectangle(V(x, y - 1), V(cw, rh), col)
            a.t(V(x + 2, ty), tok if tok else ("-" if not drums else "."), FG if tok else bl.MUTED)
        d.fill_rectangle(V(x0 - 3, y - 1), V(1, rh), bl.MUTED)
    y = y0 + nr * rh + 6
    if a.tplay is not None:
        a.t(V(4, y), "Playing at %d bpm - any key stops" % a.bpm, YELLOW)
    elif drums:
        a.t(V(4, y), "x o X g f d @ #   Enter = hit   + = add row", YELLOW)
    else:
        cell = tabs.get_cell(t, a.tbar, a.tstep, a.trow)
        a.t(V(4, y), "step %d  string %s  [%s]" % (a.tstep + 1, labels[a.trow].strip(), cell), YELLOW)
    a.end()


# ---- playback: one step per tick, timed by the shared clock (clock.py). The sound
# comes first: the playhead is redrawn only when that is done before the next note.
# With the instrument sounds a note starts and rings on its own; plain tones block
# for their length, so then there is only time to draw during silent steps.
def step_ms(a):
    nb = int(a.sig.split("/")[0])
    return max(40, nb * 60000 // max(30, a.bpm) // a.tab["steps"])


def start(a):
    if not a.sound_ok:
        a.flash("No sound on this device")
        return
    a.tstep = 0
    a.tplay = True
    a.tnext = None
    a.msg = ""
    a.clock_start()


def stop(a):
    a.tplay = None
    a.tnext = None
    a.clock_stop()
    a.dirty = True


def advance(a):
    """Move the playhead one step on. False = that was the last step: playback ends."""
    a.tstep += 1
    if a.tstep >= a.tab["steps"]:
        a.tstep = 0
        if a.tbar + 1 >= len(a.tab["bars"]):
            stop(a)
            return False
        a.tbar += 1
    return True


def quiet_after(a, most=8):
    """How many steps after the current one are silent (the end of the tab counts
    as silence): a redraw may run on through those."""
    t, bar, st, n = a.tab, a.tbar, a.tstep, 0
    while n < most:
        st += 1
        if st >= t["steps"]:
            st = 0
            bar += 1
            if bar >= len(t["bars"]):
                return most
        if not tabs.silent(t, bar, st):
            break
        n += 1
    return n


def tick(a):
    c = a.clk
    if a.tplay is None or c is None:
        return
    if a.tnext is not None and c.at(a.tnext[0]):
        a.wav(a.tnext[1], NOTE_MS)  # second half of a hammer-on, pull-off or slide
        a.tnext = None
    sm = step_ms(a)
    k = c.step(sm)
    if not k:
        return
    t = a.tab
    while k > 1:  # steps whose time went by: pass them over, the rest stays in time
        if not tabs.silent(t, a.tbar, a.tstep):
            c.lost += 1
        if not advance(a):
            return
        k -= 1
    free = True  # nothing blocked during this step, so there may be time to draw
    ph = tabs.step_notes(t, a.tbar, a.tstep) if a.inst_on() else None
    if ph and a.wav(ph[0], NOTE_MS):
        c.heard()
        if len(ph) > 1:  # the second sound comes half a step after this step's time
            a.tnext = (c.was_due(sm - sm // 2), ph[1])
    elif ph is None or ph:  # no instrument sounds, or this one would not start: tones
        snd = tabs.step_sound(t, a.tbar, a.tstep)
        if snd:
            free = False
            c.heard()
            each = max(10, (sm - 12) // len(snd))
            for lf, rf in snd:
                if not a.beep(lf, rf, each):
                    stop(a)
                    a.flash("No sound on this device")
                    return
    if a.tnext is None:  # (with a second sound still to come there is no time to spare)
        q = quiet_after(a)
        a.spare(free or q > 0, q * sm)
    advance(a)


def tab_set(a, token):
    tabs.set_cell(a.tab, a.tbar, a.tstep, a.trow, token)


def key(a, b):
    t = a.tab
    if a.tplay is not None:  # any key stops playback; Space and Back do nothing more
        stop(a)
        if b in (BUTTON_SPACE, BUTTON_BACK):
            return
    drums = t["inst"] == "drums"
    steps, rows = t["steps"], tabs.n_rows(t)
    if b == BUTTON_LEFT:
        a.tstep = (a.tstep - 1) % steps
    elif b == BUTTON_RIGHT:
        a.tstep = (a.tstep + 1) % steps
    elif b == BUTTON_UP:
        a.trow = (a.trow - 1) % rows
    elif b == BUTTON_DOWN:
        a.trow = (a.trow + 1) % rows
    elif b == BUTTON_SPACE:
        start(a)
    elif b in (BUTTON_BACKSPACE, BUTTON_DELETE):
        tab_set(a, "")
    elif b == BUTTON_N:
        if a.tbar == len(t["bars"]) - 1:
            tabs.add_bar(t)
        a.tbar += 1
    elif b == BUTTON_COMMA:
        a.tbar = max(0, a.tbar - 1)
    elif b == BUTTON_PERIOD:
        a.tbar = min(len(t["bars"]) - 1, a.tbar + 1)
    elif b == BUTTON_BACK:
        a.flush(True, "edited tab")
        a.tab = None  # saved: nothing stale left for a later autosave to write back
        a.back()
        return
    elif drums:
        key_drum(a, b)
    elif b in DIGITS:
        cur = tabs.get_cell(t, a.tbar, a.tstep, a.trow)
        k = str(DIGITS[b])
        now = a.now()
        i = len(cur)
        while i > 0 and cur[i - 1].isdigit():
            i -= 1
        head, tail = cur[:i], cur[i:]
        fast = a.last_digit_at != -1 and a.since(a.last_digit_at) < 900
        if head and head[-1] in "hp/\\br" and not tail:
            k = head + k  # 5h then 7 -> 5h7
        elif len(tail) == 1 and fast and int(tail + k) <= 24:
            k = head + tail + k  # quick second digit: 1 then 2 -> 12
        a.last_digit_at = now
        tab_set(a, k)
        return
    else:
        tech = {BUTTON_H: "h", BUTTON_P: "p", BUTTON_S: "/", BUTTON_L: "\\",
                BUTTON_B: "b", BUTTON_R: "r", BUTTON_V: "~", BUTTON_X: "x"}.get(b)
        if tech:
            cur = tabs.get_cell(t, a.tbar, a.tstep, a.trow)
            tab_set(a, "x" if tech == "x" else (cur + tech if cur else cur))
    a.last_digit_at = -1


def key_drum(a, b):
    t = a.tab
    name = t["rows"][a.trow]
    if b in SELECT:
        cur = tabs.get_cell(t, a.tbar, a.tstep, a.trow)
        tab_set(a, "" if cur else ("x" if name in ("CC", "HH", "Rd", "Hf") else "o"))
        return
    ch = {BUTTON_X: "x", BUTTON_O: "o", BUTTON_G: "g", BUTTON_F: "f", BUTTON_D: "d",
          BUTTON_AT: "@", BUTTON_HASH: "#"}.get(b)
    if ch:
        tab_set(a, ch)
    elif b == BUTTON_PLUS or b == BUTTON_EQUAL:
        for r in tabs.DRUM_ROWS:
            if r not in t["rows"]:
                tabs.add_drum_row(t, r)
                break
    elif b == BUTTON_C:
        tab_set(a, "X")
