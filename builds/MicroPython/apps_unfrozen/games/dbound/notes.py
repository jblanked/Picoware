# dbound/notes.py - Field Notes (track S.1, docs/SURVIVAL.md): real survival lessons the world
# hands you, kept in a collection like the dex. The lesson text lives in notes.txt beside this
# file, one note per line ("id|line|line|..."), and is read from the SD card only when a note is
# shown, so the notes cost almost no heap: the game keeps just where each line starts.
# The table of notes (title, source, where to find it) is data.NOTES. A found note is the flag
# "note:<id>", so saves need no new format.
STORE = "picoware/apps/games/dbound/notes.txt"     # storage path (no leading slash), beside the code
CHUNK = 256
SMUDGED = ["This note is smudged", "and can't be read."]
_at = None                                   # id -> (offset, length), built on first use


def _scan(storage):
    """Read notes.txt in small chunks and note where each line starts (ASCII only, so a byte
    offset is a character offset)."""
    at, pos, carry = {}, 0, ""
    start = 0
    while True:
        s = storage.read(STORE, "r", pos, CHUNK)
        if not s:
            break
        pos += len(s)
        carry += s
        while "\n" in carry:
            ln, carry = carry.split("\n", 1)
            if ln:
                at[ln.split("|", 1)[0]] = (start, len(ln))
            start += len(ln) + 1
        if len(s) < CHUNK:
            break
    if carry:
        at[carry.split("|", 1)[0]] = (start, len(carry))
    return at


def lines(storage, nid):
    """The note's text lines, or SMUDGED when the card can't be read. Picoware's Storage.read
    returns "" instead of raising on a read error, so an empty, short or stale read counts as a
    failure too, and the index is dropped so the next call scans the card again."""
    global _at
    try:
        if not _at:                          # (an empty scan is never kept)
            _at = _scan(storage) or None
        off, n = _at[nid]
        t = storage.read(STORE, "r", off, n)
        if t.startswith(nid + "|"):
            return t.split("|")[1:] or SMUDGED
    except Exception:
        pass
    _at = None
    return SMUDGED


def forget():
    """Drop the index (tests, or after the card changes)."""
    global _at
    _at = None
