# One set list: its songs in playing order. Enter plays the set from that song.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_BACK, BUTTON_SPACE, BUTTON_N, BUTTON_O,
)
from spad import blades as bl
from spad.ui import V, SELECT


def load(a):
    """(all sets, index of the open one, titles of its songs); cached between keys."""
    got = a.icache.get("set")
    if got is None:
        sets = a.store.sets()
        k = -1
        for i, st in enumerate(sets):
            if st["id"] == a.setid:
                k = i
        title = {}
        for e in a.store.index():
            title[e["id"]] = e["t"]
        names = [title.get(x, "(missing song)") for x in sets[k]["songs"]] if k >= 0 else []
        got = a.icache["set"] = (sets, k, names)
    return got


def draw(a):
    sets, k, names = load(a)
    if k < 0:
        a.begin("Set", "Back")
        a.t(V(12, a.body_top + 8), "This set is gone.", bl.MUTED)
        a.end()
        return
    n = len(names)
    a.begin("Set: " + sets[k]["name"], "Up/Dn  Enter play from here  Space opts  N add  Back",
            "%d song%s" % (n, "" if n == 1 else "s"))
    items = ["+ Add a song"] + ["%d. %s" % (i + 1, t) for i, t in enumerate(names)]
    a.sel = max(0, min(a.sel, len(items) - 1))
    a.list_view(items, chev=True)
    if n == 0:
        y = a.body_top + a.blh + 10
        for part in bl.wrap("Press Enter to pick songs. Then Enter on a song plays the set "
                            "from there: N and P step to the next and previous song.", a.cols - 4):
            a.t(V(12, y), part, bl.MUTED)
            y += a.lh
    a.end()


def save(a, sets):
    a.store.save_sets(sets)
    a.icache = {}


def add_picker(a):
    sets, k, _names = load(a)
    have = sets[k]["songs"]
    opts = []
    for e in a.store.songs():
        if e["id"] not in have:
            opts.append((e["t"], lambda sid=e["id"]: add(a, sid)))
    if opts:
        a.popup("Add which song?", opts)
    else:
        a.flash("Every song is already in this set" if have else "Write a song first")


def add(a, sid):
    sets, k, _names = load(a)
    sets[k]["songs"].append(sid)
    save(a, sets)
    a.sel = len(sets[k]["songs"])


def options(a, i):
    sets, k, names = load(a)
    songs = sets[k]["songs"]

    def mv(d):
        j = i + d
        if 0 <= j < len(songs):
            songs[i], songs[j] = songs[j], songs[i]
            save(a, sets)
            a.sel = j + 1

    def rm():
        songs.pop(i)
        save(a, sets)
        a.sel = max(0, min(i + 1, len(songs)))
    a.popup(names[i], [("Play the set from here", lambda: a.start_run(sets[k], i)),
                       ("Move up", lambda: mv(-1)), ("Move down", lambda: mv(1)),
                       ("Remove from set", rm)])


def key(a, b):
    sets, k, names = load(a)
    n = len(names) + 1
    if k < 0 or b == BUTTON_BACK:
        a.back()
    elif b == BUTTON_UP:
        a.sel = (a.sel - 1) % n
    elif b == BUTTON_DOWN:
        a.sel = (a.sel + 1) % n
    elif b == BUTTON_N or (b in SELECT and a.sel == 0):
        add_picker(a)
    elif b in SELECT:
        a.start_run(sets[k], a.sel - 1)
    elif b in (BUTTON_SPACE, BUTTON_O):
        if a.sel > 0:
            options(a, a.sel - 1)
        else:
            a.flash("No options for this item")
