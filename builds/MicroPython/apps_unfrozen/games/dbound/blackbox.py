# dbound/blackbox.py - a small diagnostic log on the SD card: picoware/dustbound/log.txt.
# Picoware writes its own log.txt only in debug mode, so a crash on the PicoCalc used to leave
# no trace. Each line is appended and the file is closed at once, so the lines survive a crash
# or a flat battery. When a session starts, a long file is cut back to its newest part.
# Heap numbers are taken after a collection: free and used bytes, and "big", the largest single
# block the heap can still hand out (an allocation bigger than that fails even when "free" is
# large). Logging never stops the game: every failure in here is swallowed.
from gc import collect, mem_free, mem_alloc
from utime import ticks_ms, ticks_diff

LOG = "picoware/dustbound/log.txt"
MAX = 16384             # cut back at the start of a session once the file is bigger than this
KEEP = 6144             # ...to about this much of its end
_st = None
_t0 = 0


def begin(storage):
    """Start a session (once, before the rest of the game is imported). Its line carries the
    heap at that moment. apps/Dustbound.py logs "unloaded" with the heap once the game is gone
    again, so two launches in one power-on show whether anything stays behind between them."""
    global _st, _t0
    _st, _t0 = storage, ticks_ms()
    try:
        n = storage.size(LOG) if storage.exists(LOG) else 0
        if n > MAX:
            tail = storage.read(LOG, "r", n - KEEP, KEEP)
            storage.write(LOG, "(older lines removed)\n" + tail[tail.find("\n") + 1:])
    except Exception:
        pass
    try:                # the heap before the rest of the game is imported (see mark "unloaded")
        _put("== start, %ds after power-on | %s" % (ticks_ms() // 1000, heap()))
    except Exception:
        _put("== start, %ds after power-on" % (ticks_ms() // 1000))


def _put(s):
    if _st is not None:
        try:
            _st.write(LOG, s + "\n", "a")
        except Exception:
            pass


def line(s):
    """One line, stamped with the seconds since the session started."""
    _put("%5d %s" % (ticks_diff(ticks_ms(), _t0) // 1000, s))


def largest():
    """The largest block the heap can hand out now, in bytes (256-byte steps)."""
    lo, hi = 0, min(mem_free(), 196608)
    while hi - lo > 256:
        mid = (lo + hi) // 2
        try:
            b = bytearray(mid)
            b = None
            lo = mid
        except MemoryError:
            hi = mid
    return lo


def heap():
    collect()
    big = largest()
    collect()
    return "free %d used %d big %d" % (mem_free(), mem_alloc(), big)


def mark(what):
    """An event, with the heap numbers at that moment."""
    try:
        line(what + " | " + heap())
    except Exception:
        pass


def error(where, e):
    """A caught exception: one line with the heap numbers, then its traceback."""
    try:
        collect()
        line("ERROR in %s: %s: %s | %s" % (where, type(e).__name__, e, heap()))
        from io import StringIO
        from sys import print_exception
        buf = StringIO()
        print_exception(e, buf)
        _put("\n".join("      " + s for s in buf.getvalue().split("\n") if s))
    except Exception:
        pass
