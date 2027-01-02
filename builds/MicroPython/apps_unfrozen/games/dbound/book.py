# dbound/book.py - text kept on the SD card and read one block at a time, so writing costs almost
# no heap: the game keeps only where each block starts. A book is a plain ASCII file of blocks,
# each opened by a line "@<id>" and running to the next "@" line. Lines starting with "#" are
# comments and blank lines are skipped. Used for dialogue trees (talk.txt), the ending
# (ending.txt), pixel portraits and sprites (portraits.txt) and the maps (maps.txt, world.py).
# notes.txt keeps its older one-line format (notes.py).
from gc import collect

CHUNK = 1024
ROOT = "picoware/apps/games/dbound/"            # storage path (no leading slash), beside the code
REC = 3                                         # bytes a block takes in the index


def _tag(bid):
    h = 0
    for c in bid:
        h = (h * 31 + ord(c)) & 0xFFFF
    return (h ^ h >> 8) & 255


class Book:
    """The index is one bytearray, three bytes a block: an 8-bit tag of the block's name and how long it
    is (16 bits), in file order, after what stands before the first one. (A dict of names and offsets
    cost 58 bytes a block on the PicoCalc.) Names share tags, so the "@" line that is read back decides."""
    def __init__(self, name):
        self.path = ROOT + name
        self.at = None                      # the index, read or built on first use
        self.bad = 0                        # how often an index turned out wrong

    def _ready(self, st):
        """The index as tools/make_index.py left it in index.txt, or None if it doesn't fit the book (somebody
        edited that): then _scan has to do it. On the PicoCalc that takes 41 ms a KB, 37 s for all the books."""
        try:
            name = self.path[len(ROOT):] + " "
            for ln in st.read(ROOT + "index.txt", "r").split("\n"):
                if ln.startswith(name):
                    at, n = bytearray(bytes.fromhex(ln[len(name):].strip())), 0
                    for i in range(0, len(at), REC):
                        n += at[i + 1] << 8 | at[i + 2]
                    if n and len(st.read(self.path, "r", n - 1, 2)) == 1:       # (the book ends where its index does)
                        return at
        except Exception:
            pass
        return None

    def _scan(self, st, names=None):
        """Read the file in small chunks and note where each block starts (ASCII only, so a byte
        offset is a character offset). names: a list to add every block's name to."""
        at, pos, carry, start = bytearray(), 0, "", 0
        tag, last = 0, 0                    # the block that is open, and where it starts
        more = True
        while more:
            s = st.read(self.path, "r", pos, CHUNK)
            more = len(s) == CHUNK
            pos += len(s)
            carry += s
            i = 0
            while i < len(carry):
                j = carry.find("\n", i)
                if j < 0:
                    if more:
                        break
                    j = len(carry)
                if carry[i] == "@":
                    bid = carry[i + 1:j].strip()
                    self._add(at, tag, start + i - last)
                    tag, last = _tag(bid), start + i
                    if names is not None:
                        names.append(bid)
                i = j + 1
            start += min(i, len(carry))
            carry = carry[i:]
        if at:
            self._add(at, tag, pos - last)
        return at

    @staticmethod
    def _add(at, tag, n):
        if n > 65535:
            raise ValueError("block too long")
        at.append(tag)
        at.append(n >> 8)
        at.append(n & 255)

    def block(self, st, bid):
        """The block's lines without its "@" line, comments or blank lines, or None when the
        block doesn't exist or the card can't be read. Picoware's Storage.read returns "" instead
        of raising on a read error, so a short or stale read counts as a failure and the index is
        dropped, to be scanned again next time."""
        try:
            if not self.at:
                at = self.bad < 2 and self._ready(st) or self._scan(st)
                collect()                   # the scan leaves the heap full of scraps: the index stays,
                self.at = bytearray(at) or None     # so it goes into the gap they leave, not above them
            at, tag, off, head = self.at, _tag(bid), self.at[1] << 8 | self.at[2], "@" + bid
            for i in range(REC, len(at), REC):
                n = at[i + 1] << 8 | at[i + 2]
                if at[i] == tag:
                    t = st.read(self.path, "r", off, min(n, len(head) + 8))     # (its first line, before all of it)
                    if t[:1] != "@":
                        raise ValueError("stale")
                    if t.split("\n")[0].strip() == head:
                        t = st.read(self.path, "r", off, n)
                        if len(t) != n or t[:len(head)] != head:
                            raise ValueError("stale")
                        return [ln.strip() for ln in t.split("\n")[1:] if ln.strip() and ln.strip()[0] != "#"]
                    if _tag(t.split("\n")[0][1:].strip()) != tag and "\n" in t:
                        raise ValueError("stale")
                off += n
            return None
        except Exception:
            pass
        self.at = None
        self.bad += 1
        return None

    def ids(self, st):
        """Every block's name, in file order. Tools and tests only: it reads the whole file."""
        names = []
        self.at = self._scan(st, names) or None
        return names

    def forget(self):
        self.at = None


class FileCard:
    """Desktop stand-in for Picoware's Storage: reads the game's files from the repo (tools and
    tests). read(path, mode, index, count) like Storage.read; count 0 reads to the end."""
    def __init__(self, apps_dir=None):
        if apps_dir is None:                # the apps folder this module lies in
            import os
            apps_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        self.apps = apps_dir

    def read(self, path, mode="r", index=0, count=0):
        pre = "picoware/apps/games/"
        p = self.apps + "/" + path[len(pre):] if path.startswith(pre) else path
        with open(p) as f:
            f.seek(index)
            return f.read() if count == 0 else f.read(count)

    def exists(self, path):
        try:
            self.read(path, "r", 0, 1)
            return True
        except OSError:
            return False
