# dbound/savefile.py - saving and loading on the SD card, with a backup (pure Python: the host
# tests run it against a fake card). There are three save slots: save.json, save2.json, save3.json.
# A save first keeps the slot's previous save as save.bak if that file is whole, then writes the
# slot and checks its size, so at every moment one complete save of it is on the card even if the
# power dies mid-write. Loading tries the slot, then save.bak. The slots share that one backup: a
# save in slot 2 or 3 says so ("slot": 1 or 2), and settle() gives a damaged slot its backup back
# before another slot needs the file. The folder is only safe for seven files (docs/HARDWARE.md):
# these four, options.json and log.txt make six. Overwriting a file reuses its own place there.
from gc import collect
from json import dumps, loads
from dbound.data import ALIASES
from dbound.world import World, Flags, _rn

DIR = "picoware/dustbound"
SAVE = DIR + "/save.json"
SAVES = (SAVE, DIR + "/save2.json", DIR + "/save3.json")
BAK = DIR + "/save.bak"
STEP = 1024                         # a save is read and written in pieces of about this size: a late
                                    # one is 15 KB and more, and the PicoCalc may not have that in one piece


def whole(st, path):
    n = st.size(path) if st.exists(path) else 0
    return n > 1 and st.read(path, "r", 0, 1) == "{" and st.read(path, "r", n - 1, 1) == "}"


def _texts(st, path):
    for i in range(0, st.size(path), STEP):
        yield st.read(path, "r", i, STEP)


def _pieces(d):
    """The text of dumps(d), a little at a time. (No "}" but the last one ends a write, see _put.)"""
    sep = "{"
    for k, v in d.items():
        yield sep + dumps(k) + ": "
        sep = ", "
        if type(v) is Flags:
            t = "["
            for b in v.b:
                if len(b) > 1:
                    yield t + '"' + b[1:-1].replace("\n", '", "') + '"'
                    t = ", "
            yield "]" if t == ", " else "[]"
        elif type(v) is list and v:
            t = "["
            for x in v:
                yield t
                yield dumps(x)
                t = ", "
            yield "]"
        else:
            yield dumps(v)
    yield "}"


def _put(st, path, texts):
    """Write the texts one after the other -> True when the card holds all of them. A piece that is not
    the last never ends in "}": a save cut short there by the power would look whole."""
    buf, n, mode, size = [], 0, "w", 0
    for s in texts:
        if n + len(s) > STEP and buf and buf[-1][-1:] != "}":
            if not st.write(path, "".join(buf), mode):
                return False
            buf, n, mode = [], 0, "a"
        buf.append(s)
        n += len(s)
        size += len(s.encode())             # (size() is in bytes)
    return bool(st.write(path, "".join(buf), mode)) and st.size(path) == size


def load(st, path):
    """The save dict in a file, read a piece at a time: its "flags" are Flags, with the names of today.
    Raises ValueError when the file holds no save."""
    t, head, fl, past = "", "", None, False
    for s in _texts(st, path):
        collect()                           # (or the scraps of every piece come to lie behind the last one's)
        t += s
        if fl is None:
            i = t.find('"flags": [')
            if i < 0:
                continue
            fl, head, t = Flags(), t[:i + 10], t[i + 10:]
        if past:                            # (behind the names)
            continue
        end, i = t.find("]"), 0
        past = end >= 0
        while True:
            a = t.find('"', i, end if past else len(t))
            b = t.find('"', a + 1) if a >= 0 else -1
            if b < 0:
                break
            fl.add(_rn(t[a + 1:b]))
            i = b + 1
        t = t[end if past else i:]
    try:
        d = loads(head + t)
    except ValueError:
        d = None
    if type(d) is not dict or not d:
        raise ValueError("not a save file")
    if fl is not None:
        t = head = None
        collect()
        fl.b = ["".join((b,)) for b in fl.b]    # (once more, into the gaps at the start of the free memory)
        d["flags"] = fl
    return d


def write(st, d, slot=0):
    """Picoware Storage st, save dict d -> True when the slot holds all of it."""
    path = SAVES[slot]
    if slot:                            # (slot 1 has no mark, like every save from before v2.3)
        d["slot"] = slot
    if not st.exists(DIR):
        st.mkdir(DIR)
    if whole(st, path) and not (_put(st, BAK, _texts(st, path)) and st.size(BAK) == st.size(path)):
        return False                    # the backup didn't land: the slot still holds the good one
    return _put(st, path, _pieces(d))


def owner(st):
    """The slot save.bak belongs to, or None without a backup."""
    if not st.exists(BAK):
        return None
    t = st.read(BAK, "r", max(0, st.size(BAK) - 12), 12)    # (the slot is the last thing in a save)
    return 1 if '"slot": 1' in t else 2 if '"slot": 2' in t else 0


def info(d):
    """What the list of saves shows of save dict d: (map, critter, level, seconds, New Game+ number,
    reached the ending?). A save from before v1.3 (format 2) has no "end" flag: beating the last boss
    was the ending then, as world.migrate knows. In a newer one her "beat:" flag alone says nothing."""
    f, p = d["flags"], (d["party"] or [{"s": "", "l": 0}])[0]
    return (ALIASES.get(d["map"], d["map"]), ALIASES.get(p["s"], p["s"]), p["l"], int(d.get("t", 0)),
            int(d.get("ng", 0)), "end" in f or (d["v"] == 2 and "beat:volta" in f))


def peek(st, slot=0):
    """-> info() of the save in a slot, None when it is empty, () when nothing in it can be read."""
    out = None
    for path in (SAVES[slot], BAK):
        try:
            if st.exists(path) and (path != BAK or owner(st) == slot):
                out = ()
                return info(load(st, path))
        except Exception:
            pass
    return out


def settle(st, slot):
    """Before play in `slot` starts to use save.bak: if the backup is all that is left of another
    slot (its own file is damaged), put it back there."""
    n = owner(st)
    if n is not None and n != slot and not whole(st, SAVES[n]) and whole(st, BAK):
        _put(st, SAVES[n], _texts(st, BAK))


def copy(st, slot, to):
    """Copy a slot into an empty one -> True when it is all there."""
    for path in (SAVES[slot], BAK):
        try:
            if st.exists(path) and (path != BAK or owner(st) == slot):
                d = load(st, path)
                d.pop("slot", None)
                return write(st, d, to)
        except Exception:
            pass
    return False


def erase(st, slot):
    """Empty a slot, its backup too -> True when it is gone."""
    if owner(st) == slot:
        st.remove(BAK)
    if st.exists(SAVES[slot]):
        st.remove(SAVES[slot])
    return peek(st, slot) is None


def read(st, log=None, slot=0):
    """-> (World, True if it came from the backup), or (None, False). log(where, error) is
    told about each file that could not be loaded."""
    for path in (SAVES[slot], BAK):
        try:
            if not st.exists(path) or (path == BAK and owner(st) != slot):
                continue
            w = World.from_dict(load(st, path))
            if w.moved and log:
                log("load " + path, ValueError("position %s not on the map: moved to the clinic" % w.moved))
            return w, path == BAK
        except Exception as e:
            if log:
                log("load " + path, e)
    return None, False
