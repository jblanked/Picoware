# Metronome: click with accents, split beats, tap tempo and a practice ramp.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_SPACE,
    BUTTON_T, BUTTON_B, BUTTON_M, BUTTON_S, BUTTON_R,
)
from spad import blades as bl
from spad.ui import V, FG, F_HINT, F_HUGE, SELECT, SIGS

TEMPI = ((60, "Largo"), (76, "Adagio"), (108, "Andante"), (120, "Moderato"),
         (156, "Allegro"), (176, "Vivace"), (999, "Presto"))
SUBS = ((1, "beats"), (2, "8ths"), (3, "triplets"), (4, "16ths"))
RAMPS = (0, 2, 5, 10)  # bpm added every 4 bars


def enter(a):
    a.running = False
    a.mk = 0       # clicks since start (beats x split)
    a.bars = 0
    a.rbase = 0    # tempo to return to when a ramp run stops


def nbeats(a):
    return int(a.sig.split("/")[0])


def halt(a):
    a.running = False
    if a.rbase:
        a.bpm, a.rbase = a.rbase, 0


def tick(a):
    if not a.running:
        return
    iv = max(1, 60000 // a.bpm // a.sub)
    late = a.since(a.beat_at)
    if late < iv:
        return
    from time import ticks_add
    # step from the planned time, not from "now", so the tempo does not drift
    a.beat_at = a.now() if late > 2 * iv else ticks_add(a.beat_at, iv)
    a.mk += 1
    click = a.cfg.get("click")
    if a.mk % a.sub:
        if click:
            a.beep(660, 0, 8)  # a soft tick between beats
        return
    a.beat = (a.beat + 1) % nbeats(a)
    if a.beat == 0:
        a.bars += 1
        if a.ramp and a.bars > 1 and (a.bars - 1) % 4 == 0:
            a.bpm = min(260, a.bpm + a.ramp)
    if click:
        if a.beat == 0:
            a.beep(1760, 0, 22)
        else:
            a.beep(1320 if a.sig == "6/8" and a.beat == 3 else 880, 0, 16)
    # Redrawing the dots takes a while. When the next click is due sooner than a
    # redraw (fast tempos with split beats) the sound comes first: the dots then
    # only move once a bar, or not at all if even that would upset the timing.
    if iv > a.ft + 25 or (a.beat == 0 and 2 * iv > a.ft + 25):
        a.dirty = True


def draw(a):
    d, col = a.d, a.accent()
    a.begin("Metronome", "Space start/stop   Back done" + ("  (saves tempo to song)" if a.song else ""))
    hcw, hch = a.metrics(F_HUGE)
    big = "%d" % a.bpm
    y = a.body_top + 18
    a.t(V((a.W - len(big) * hcw) // 2, y), big, FG, F_HUGE)
    name = "Presto"
    for top, nm in TEMPI:
        if a.bpm < top:
            name = nm
            break
    sub = "BPM  -  " + name
    a.t(V((a.W - len(sub) * a.cw) // 2, y + hch + 8), sub, bl.MUTED)
    # one dot per beat; the current beat lights up, beat 1 in white
    n = nbeats(a)
    gap = min(44, (a.W - 40) // n)
    r = min(15, gap // 2 - 4)
    x0 = (a.W - gap * (n - 1)) // 2
    cy = y + hch + 62
    for i in range(n):
        on = a.running and i == a.beat
        d.fill_circle(V(x0 + i * gap, cy), r + 2, bl.shade(col, 55))
        d.fill_circle(V(x0 + i * gap, cy), r, (FG if i == 0 else col) if on else bl.PANEL)
    snd = ("click on" if a.cfg.get("click") else "click off") if a.sound_ok else "no sound here"
    split = [s[1] for s in SUBS if s[0] == a.sub][0]
    st = "%s   %s   %s" % (a.sig, split, snd)
    a.t(V((a.W - len(st) * a.cw) // 2, cy + r + 20), st, FG)
    st = ("ramp +%d bpm every 4 bars" % a.ramp) if a.ramp else "ramp off"
    a.t(V((a.W - len(st) * a.cw) // 2, cy + r + 20 + a.lh), st, bl.BARTEXT)
    hw = a.W // a.hcols
    y = a.bottom() - 26
    for line in ("L/R tempo 5    Up/Dn tempo 1    T tap the tempo",
                 "B beats    S split beats    R ramp    M click"):
        a.t(V((a.W - len(line) * hw) // 2, y), line, bl.MUTED, F_HINT)
        y += 12
    a.end()


def key(a, b):
    if b == BUTTON_SPACE or b in SELECT:
        if a.running:
            halt(a)
        else:
            a.running = True
            a.rbase = a.bpm if a.ramp else 0
            a.beat = nbeats(a) - 1
            a.mk = -1
            a.bars = 0
            a.beat_at = a.now() - 60000 // a.bpm
    elif b == BUTTON_LEFT:
        a.bpm = max(30, a.bpm - 5)
    elif b == BUTTON_RIGHT:
        a.bpm = min(260, a.bpm + 5)
    elif b == BUTTON_UP:
        a.bpm = min(260, a.bpm + 1)
    elif b == BUTTON_DOWN:
        a.bpm = max(30, a.bpm - 1)
    elif b == BUTTON_B:
        i = SIGS.index(a.sig) if a.sig in SIGS else 2
        a.sig = SIGS[(i + 1) % len(SIGS)]
        a.beat = nbeats(a) - 1
    elif b == BUTTON_S:
        vals = [s[0] for s in SUBS]
        a.sub = vals[(vals.index(a.sub) + 1) % len(vals)] if a.sub in vals else 1
        a.mk = -1
    elif b == BUTTON_R:
        if a.running:
            halt(a)
        a.ramp = RAMPS[(RAMPS.index(a.ramp) + 1) % len(RAMPS)] if a.ramp in RAMPS else 0
    elif b == BUTTON_M:
        a.cfg["click"] = 0 if a.cfg.get("click") else 1
        a.store.save_settings(a.cfg)
    elif b == BUTTON_T:
        now = a.now()
        if a.taps and a.since(a.taps[-1]) > 2000:
            a.taps = []
        a.taps.append(now)
        a.taps = a.taps[-6:]
        if len(a.taps) >= 2:
            from time import ticks_diff
            avg = ticks_diff(a.taps[-1], a.taps[0]) / (len(a.taps) - 1)
            a.bpm = max(30, min(260, int(60000 / avg)))
    elif b == BUTTON_BACK:
        halt(a)
        if a.song and not a.run:
            a.song["tempo"] = a.bpm
            a.song["time"] = a.sig
            a.save_song()
        a.back()
