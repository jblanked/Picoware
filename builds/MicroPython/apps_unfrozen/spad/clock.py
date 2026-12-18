# Steady time for the metronome, the chart play-along and tab playback.
#
# A step can only sound when the app looks at the clock, and the app is not always
# looking: one full redraw of the screen takes over 100 ms on the PicoCalc. So:
#   - steps sit on a fixed grid. The next one is due one step after the last one was
#     DUE, not after it sounded, so a late step does not push the ones after it;
#   - when a step is nearly due, step() stays and waits for its exact time instead of
#     going back to the app and returning a little late;
#   - room() says how long something slow (a redraw, tidying memory) may take before
#     the next step. The sound comes first: what does not fit is left out.
try:
    from time import ticks_ms as _ms, ticks_diff as _diff, ticks_add as _add
except ImportError:  # the Mac's Python (the tests): no wrap-around to take care of
    from time import monotonic

    def _ms():
        return int(monotonic() * 1000)

    def _diff(a, b):
        return a - b

    def _add(a, b):
        return a + b

GAP_MAX = 40  # never stay and wait longer than this for a step, ms
LATE_MAX = 40  # a click later than this is left out: off the beat is worse than silent


class Clock:
    def __init__(self):
        self.due = None   # when the next step sounds; None = stopped
        self.seen = None  # when the app last looked, if it did nothing slow since
        self.gap = 6      # longest quiet pause between two looks lately, ms
        self.late = 0     # how late the step that step() just handed out is, ms
        self.n = 0        # steps heard in this run
        self.worst = 0    # the latest of them, ms
        self.lost = 0     # steps with a sound that were passed over

    def start(self, delay=0):
        self.due = _add(_ms(), delay)
        self.seen = None
        self.n = self.worst = self.lost = self.late = 0

    def stop(self):
        self.due = None

    def busy(self):
        """The app did something slow (drew, played, read the card): the time since
        the last look says nothing about how often it looks when it is idle."""
        self.seen = None

    def step(self, iv):
        """Call on every tick; `iv` = ms from this step to the next. Returns 0 while
        no step is due. Otherwise how many steps to move on: 1, or more when whole
        steps went by unnoticed - then only the last of them is in time to sound."""
        if self.due is None:
            return 0
        now = _ms()
        if self.seen is not None:
            g = _diff(now, self.seen)
            if g > self.gap:
                self.gap = g if g < GAP_MAX else GAP_MAX
        self.seen = now
        if _diff(self.due, now) > self.gap + 2:
            return 0  # the next look will still be early enough
        while _diff(self.due, _ms()) > 0:
            pass
        late = _diff(_ms(), self.due)
        k = 1
        if late >= iv > 0:
            k += late // iv
            self.due = _add(self.due, (k - 1) * iv)
            late -= (k - 1) * iv
        self.late = late
        self.due = _add(self.due, iv)
        self.seen = None  # a sound is made now, so this is not a quiet pause
        if self.gap > 4:
            self.gap -= 1  # forget an odd long pause again, bit by bit
        return k

    def heard(self):
        """The step that step() handed out made a sound: keep score of how late."""
        self.n += 1
        if self.late > self.worst:
            self.worst = self.late

    def at(self, t):
        """True once time `t` has come; waits for it when it is close."""
        if _diff(t, _ms()) > self.gap + 2:
            return False
        while _diff(t, _ms()) > 0:
            pass
        self.seen = None
        return True

    def room(self):
        """ms that slow work may take now and still be done before the next step."""
        if self.due is None:
            return 1 << 20
        return _diff(self.due, _ms()) - self.gap - 4

    def was_due(self, iv):
        """When the step that step() handed out last was due (`iv` as given then)."""
        return _add(self.due, -iv)
