# Full chord chart: scroll, transpose, play-along (the current line is marked in time
# with the song's tempo), and stepping through a set's songs.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_SPACE,
    BUTTON_N, BUTTON_P, BUTTON_M, BUTTON_PLUS, BUTTON_EQUAL, BUTTON_MINUS,
)
from spad import theory
from spad import blades as bl
from spad.clock import LATE_MAX
from spad.ui import V, FG, YELLOW, SELECT

BPL = (1, 2, 4)  # bars each lyric line lasts in play-along


def enter(a):
    a.pl = None


def lyric_rows(rows):
    """Indexes of the rows that hold words (the lines play-along steps through)."""
    return [i for i in range(len(rows)) if rows[i][0] == "t" and rows[i][1].strip()]


def nbeats(a):
    return int(a.sig.split("/")[0])


def draw(a):
    s, r, p = a.song, a.run, a.pl
    key = theory.transpose_chord(s["key"], a.semis, theory.uses_flats(s["key"])) if a.semis else s["key"]
    title = "%d/%d %s" % (r["i"] + 1, len(r["ids"]), s["title"]) if r else s["title"]
    if p:
        hint = "Enter stop  Up/Dn re-sync  +/- bars/line %d  M click" % a.bpl
        j = p["k"] - nbeats(a)
        right = "count %d" % max(1, p["k"] + 1) if j < 0 else "beat %d" % (j % nbeats(a) + 1)
    else:
        hint = "Up/Dn scroll  L/R key  Enter play-along" + ("  N/P song" if r else "")
        right = "key " + key
    a.begin(title, hint, right)
    rows = a.chart_rows()
    n = a.body_rows()
    cur = -1
    if p and p["k"] >= nbeats(a):
        cur = p["rows"][p["li"]]
        a.sel = cur - n // 3  # keep the current line a third of the way down
    a.sel = max(0, min(a.sel, max(0, len(rows) - n)))
    y = a.body_top
    col = a.accent()
    colr = {"h": bl.shade(col, 175), "c": YELLOW, "t": FG}
    for i in range(a.sel, min(len(rows), a.sel + n)):
        kind, text = rows[i]
        if i == cur:
            a.sel_bar(1, y - 1, a.W - 2, a.lh, bl.shade(col, 75))
        a.t(V(8, y), text, colr[kind])
        y += a.lh
    if not rows:
        a.t(V(8, y), "No sections yet", bl.MUTED)
    a.end()


def tick(a):
    p, c = a.pl, a.clk
    if not p or c is None:
        return
    k = c.step(max(1, 60000 // a.bpm))
    if not k:
        return
    nb = nbeats(a)
    click = a.cfg.get("click")
    if click and k > 1:
        c.lost += k - 1  # beats whose time went by unheard
    p["k"] += k
    k = p["k"]
    if click and c.late > LATE_MAX:
        c.lost += 1
    elif click:
        a.beep(1760 if k % nb == 0 else 880, 0, 16)
        c.heard()
    j = k - nb  # beats since the one-bar count-in ended
    if j >= 0:
        li = j // (nb * a.bpl)
        if li >= len(p["rows"]):
            finish(a)
            a.flash("End of the song")
            return
        p["li"] = li
    a.spare(True, 0 if click else 1000)  # the marker moves if that fits before the next beat


def finish(a):
    a.pl = None
    a.clock_stop()


def step_run(a, d):
    r = a.run
    j = r["i"] + d
    if 0 <= j < len(r["ids"]):
        r["i"] = j
        if not a.load_run():
            r["i"] = j - d
            a.load_run()
    else:
        a.flash("That was the last song" if d > 0 else "This is the first song")


def key(a, b):
    p = a.pl
    if b == BUTTON_SPACE or b in SELECT:
        if p:
            finish(a)
        else:
            rows = lyric_rows(a.chart_rows())
            if rows:
                a.pl = {"k": -1, "li": 0, "rows": rows}
                a.clock_start()
            else:
                a.flash("No lyrics to follow yet")
    elif b in (BUTTON_PLUS, BUTTON_EQUAL, BUTTON_MINUS):
        i = BPL.index(a.bpl) if a.bpl in BPL else 1
        a.bpl = BPL[max(0, min(len(BPL) - 1, i + (-1 if b == BUTTON_MINUS else 1)))]
    elif b == BUTTON_M:
        a.cfg["click"] = 0 if a.cfg.get("click") else 1
        a.save_cfg()
        a.flash("Click on" if a.cfg["click"] else "Click off")
    elif p and b in (BUTTON_UP, BUTTON_DOWN):
        # the marker jumps a line; the beat itself carries on undisturbed
        p["k"] += nbeats(a) * a.bpl * (-1 if b == BUTTON_UP else 1)
    elif b == BUTTON_UP:
        a.sel = max(0, a.sel - 3)
    elif b == BUTTON_DOWN:
        a.sel += 3
    elif b in (BUTTON_LEFT, BUTTON_RIGHT) and not p:
        a.semis = (a.semis + (1 if b == BUTTON_RIGHT else -1) + 6) % 12 - 6
    elif a.run and not p and b in (BUTTON_N, BUTTON_P):
        step_run(a, 1 if b == BUTTON_N else -1)
    elif b == BUTTON_BACK:
        a.semis = 0
        finish(a)
        if a.run:
            a.end_run()
        a.back()
