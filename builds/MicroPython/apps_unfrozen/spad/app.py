# SongPad core: blades menu, popups, text entry, autosave. Each editor screen lives in
# its own file, spad/scr_<mode>.py, and is imported only while it is open. That keeps
# this file small enough to compile on the PicoCalc and leaves RAM free for the songs.
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_SPACE,
    BUTTON_N, BUTTON_O,
)
from spad import theory, tabs, fmt
from spad import blades as bl
from spad.store import Store
from spad.ui import V, FG, YELLOW, F_HINT, F_BODY, F_BIG, SELECT, KEYS, SIGS, VERSION, SND


class App:
    def __init__(self, vm):
        self.vm = vm
        self.d = vm.draw
        self.W = self.d.size.x
        self.H = self.d.size.y
        # Fonts: body text uses the 7x12 face, menus/titles the 11x16 face,
        # key hints the 5x8 face. Sizes are passed per call so the system's
        # default font (used by the on-screen keyboard and other apps) is untouched.
        self.cw, self.ch = self.metrics(F_BODY)
        self.lh = self.ch + 3
        self.cols = self.W // self.cw
        self.bcw, bch = self.metrics(F_BIG)
        self.blh = bch + 6
        self.bcols = self.W // self.bcw
        hcw, hch = self.metrics(F_HINT)
        self.hcols = self.W // hcw
        self.hint_h = hch + 4
        self.top_h = bch + 6  # title bar height
        self.body_top = self.top_h + 6
        self.store = Store(vm.storage)
        self.cfg = self.store.settings()
        self.mode = "blades"
        self.mods = []       # loaded screen modules, newest last: [(mode, module)]
        self.bset = "home"   # which row of blades: "home" or "song" (a song is open)
        self.bi = 0          # index of the open blade
        self.bsel = {}       # remembered selection per blade ("home:songs" -> 2)
        self.bscroll = {}
        self.icache = {}     # list rows per blade, so moving around does not re-read the SD card
        self.miss = False    # the last draw had to read the card (do not time that frame)
        self.ft = 70         # measured ms to draw one blade frame (drives the animation)
        self.pop = None      # open popup: {"t": title, "i": [(label, fn)], "s": sel, "o": scroll}
        self.fedit = False   # Song blade: changing a field's value with the arrows
        self.anim = None     # running animation: (kind, from_blade, start_ms, duration_ms)
        self.stack = []
        self.sel = 0
        self.scroll = 0
        self.msg = ""
        self.dirty = True
        self.song = None
        self.secs = {}
        self.sec = None
        self.line = 0
        self.col = 0
        self.sevenths = False
        self.semis = 0
        self.tab = None
        self.tbar = self.tstep = self.trow = 0
        self.last_digit_at = -1
        self.tplay = None    # tab playback: True while playing
        self.tauto = False   # start playing as soon as the tab editor opens
        self.tnext = None    # tab playback: (time, sounds) for the second half of a step
        self.ask_cb = None
        self.ask_new = False  # a text prompt was opened this tick and is not drawn yet
        self.edited = False
        self.last_flush = 0
        self.last_snap = 0
        self.revs = []
        self.run = None      # playing through a set: {"ids": [...], "i": 0, "name": "..."}
        self.setid = None    # the set shown on the set screen
        self.pl = None       # chart play-along state
        self.bpl = 2         # play-along: bars per lyric line
        self.sound_ok = True  # False once we learn this device cannot play notes
        self.snd = None      # instrument sound files on the card? None = not looked yet
        self.vo = []         # when each instrument sound still ringing will end (ticks)
        self.wt = 0          # measured ms to start one instrument sound
        # timed runs (metronome, play-along, tab playback): see clock.py
        self.clk = None      # the running Clock, else None
        self.dt = 0          # measured ms to redraw the screen we are on (0 = not known yet)
        self.gt = 30         # measured ms to tidy memory
        self.tidied = -1     # the step after which memory was last tidied
        self.dwait = None    # since when a redraw has been waiting for a gap in a run
        self.fresh = False   # a run started in this tick (it drew the screen itself)
        self.cfg_late = False  # settings changed during a run: saved when it stops
        self.tm = None       # the last run, for About: (steps, worst ms late, lost, gap, redraw, tidy)
        # metronome
        self.bpm = 100
        self.beat = 0
        self.dots = True     # the beat dots keep up with the clicks
        self.running = False
        self.taps = []
        self.sig = "4/4"
        self.sub = 1         # clicks per beat (1 = beats only)
        self.ramp = 0        # bpm added every 4 bars (practice ramp)
        # chord helper / shapes / tuner
        self.ck = 0
        self.cminor = False
        self.ccapo = 0
        self.sh = 0          # which of the 7 chords is shown
        self.shv = 0         # which voicing of it
        self.tun = 0         # tuning notes: tuning and string
        self.tstr = 0
        self.start_anim("intro")

    # ---------------------------------------------------------- drawing
    def metrics(self, size):
        f = self.d.get_font(size)
        return max(f.width + f.spacing, 5), f.height

    def t(self, pos, text, color, size=F_BODY):
        self.d.text(pos, text, color, size)

    def pal(self, i):
        """Blade color number i (0-4) in the chosen theme."""
        th = bl.THEMES[self.cfg.get("theme", 0) % len(bl.THEMES)][1]
        return th[i % len(th)]

    def accent(self):
        """Color of the blade we are in (editors inherit it from the blade they came from)."""
        return self.blade()[2]

    def header(self, x, w, title, col, right=""):
        """Glossy title band: lighter top half, bright top edge, dark bottom edge."""
        d = self.d
        d.fill_rectangle(V(x, 0), V(w, self.top_h), col)
        d.fill_rectangle(V(x, 0), V(w, self.top_h // 2), bl.shade(col, 125))
        d.fill_rectangle(V(x, 0), V(w, 1), bl.shade(col, 160))
        d.fill_rectangle(V(x, self.top_h - 2), V(w, 2), bl.shade(col, 55))
        hcw = self.W // self.hcols
        room = w - 12 - (len(right) * hcw + 8 if right else 0)
        title = title[: max(0, room // self.bcw)]
        if title:
            self.t(V(x + 7, 4), title, bl.shade(col, 40), F_BIG)  # soft drop shadow
            self.t(V(x + 6, 3), title, FG, F_BIG)
        if right:
            self.t(V(x + w - len(right) * hcw - 6, (self.top_h - 8) // 2), right, FG, F_HINT)

    def hintbar(self, text):
        d = self.d
        y = self.H - self.hint_h
        d.fill_rectangle(V(0, y), V(self.W, self.hint_h), bl.PANEL)
        d.fill_rectangle(V(0, y), V(self.W, 1), bl.shade(self.accent(), 75))
        self.t(V(4, y + 3), text[: self.hcols - 1], bl.BARTEXT, F_HINT)

    def toast(self, x, w):
        """Status message as a small card at the bottom of columns x..x+w."""
        if not self.msg or w < 60:
            return
        d, col = self.d, self.accent()
        y = self.bottom() - self.lh - 4
        d.fill_rectangle(V(x + 4, y), V(w - 8, self.lh + 4), bl.shade(col, 55))
        d.fill_rectangle(V(x + 4, y), V(3, self.lh + 4), FG)
        self.t(V(x + 12, y + 2), self.msg[: (w - 22) // self.cw], FG)

    def begin(self, title, hint="", right=""):
        self.d.erase()
        self.header(0, self.W, title, self.accent(), right)
        if hint:
            self.hintbar(hint)
        self.toast(0, self.W)

    def end(self):
        if self.pop:
            self.draw_pop()
        self.d.swap()
        self.dirty = False

    def bottom(self):
        """First y below the usable body (top of the hint bar)."""
        return self.H - self.hint_h - 2

    def body_rows(self, top=None, lh=None):
        top = self.body_top if top is None else top
        lh = self.lh if lh is None else lh
        reserve = self.lh + 6 if self.msg else 0
        return max(1, (self.bottom() - reserve - top) // lh)

    def sel_bar(self, x, y, w, h, col):
        """Selection highlight: soft corners, a bright top edge and a white tick."""
        d = self.d
        d.fill_rectangle(V(x + 1, y), V(w - 2, h), col)
        d.fill_rectangle(V(x, y + 1), V(w, h - 2), col)
        d.fill_rectangle(V(x + 1, y), V(w - 2, 1), bl.shade(col, 150))
        d.fill_rectangle(V(x, y + 3), V(3, h - 6), FG)

    def list_view(self, items, top=None, big=True, x=0, w=None, hi=None, chev=False):
        """Draw a scrolling selectable list (big font for menus) in columns x..x+w.
        An item may carry a small right-hand note after a tab: "Verse\t2 lines"."""
        top = self.body_top if top is None else top
        w = self.W - x if w is None else w
        if w < 60:
            return
        hi = self.accent() if hi is None else hi
        lh = self.blh if big else self.lh + 4
        size, cw = (F_BIG, self.bcw) if big else (F_BODY, self.cw)
        cols = max(0, (w - 22) // cw - (2 if chev else 0))
        rows = self.body_rows(top, lh)
        self.scroll = bl.scroll_for(self.sel, self.scroll, rows)
        pad = 3 if big else 2
        plus = bl.shade(hi, 170)
        hcw = self.W // self.hcols
        for i in range(self.scroll, min(len(items), self.scroll + rows)):
            y = top + (i - self.scroll) * lh
            parts = items[i].split("\t")
            text = parts[0]
            new = text[:1] == "+"
            room = cols
            if i == self.sel:
                self.sel_bar(x + 3, y, w - 9, lh, hi)
            if len(parts) > 1:
                note = parts[1]
                nx = x + w - (cw + 18 if chev else 12) - len(note) * hcw
                if nx >= x + 12 + 4 * cw:  # only when the row still has room for a name
                    room = min(cols, (nx - x - 16) // cw)
                    self.t(V(nx, y + (lh - 8) // 2), note,
                           FG if i == self.sel else bl.MUTED, F_HINT)
            self.t(V(x + 12, y + pad), text[:room],
                   FG if i == self.sel or not new else plus, size)
            if chev and not new:
                self.t(V(x + w - cw - 12, y + pad), ">",
                       FG if i == self.sel else bl.MUTED, size)
        if len(items) > rows:  # scroll bar: dim track, accent thumb
            span = self.bottom() - top
            h = max(8, span * rows // len(items))
            y = top + (span - h) * self.scroll // max(1, len(items) - rows)
            self.d.fill_rectangle(V(x + w - 4, top), V(2, span), bl.BAR)
            self.d.fill_rectangle(V(x + w - 4, y), V(2, h), hi)

    def flash(self, text):
        self.msg = text
        self.dirty = True

    # ---------------------------------------------------------- sound
    def beep(self, lf, rf=0, ms=20):
        """Play a tone (left/right speaker Hz) and wait for it. False = no sound here."""
        if not self.sound_ok:
            return False
        self.hush()  # a tone takes over the speakers, so end any ringing sample cleanly
        try:
            # the native module, not picoware.system.audio: that wrapper's
            # __setattr__ recurses forever on the desktop simulator
            from audio import AudioNote
            a = self.vm.audio
            if a is None:
                raise OSError("no audio")
            a.play_note(AudioNote(int(lf), int(rf or lf), int(ms)))
            return True
        except Exception as e:
            print("[SongPad] sound off:", type(e).__name__, e)
            self.sound_ok = False
            return False

    # Instrument sounds: plucked-string and drum samples made by tools/make_sounds.py.
    # They start and return at once (the card plays them on its second core), unlike
    # tones, which block. Without the files everything falls back to plain tones.
    def inst_on(self):
        """True when the instrument sounds are on the card and switched on."""
        if not self.cfg.get("inst", 1) or not self.sound_ok:
            return False
        if self.snd is None:
            try:
                self.snd = bool(self.vm.storage.exists(SND + "n52.wav"))
            except Exception:
                self.snd = False
        return self.snd

    def hush(self):
        """Stop any instrument sound that is still ringing."""
        if self.vo:
            self.vo = []
            try:
                self.vm.audio.stop()
            except Exception:
                pass

    def wav(self, stems, ms, cut=False):
        """Start instrument sounds (file names without .wav) that ring for about `ms`.
        cut=True silences what is ringing first. The card plays 4 at a time, so when
        the new ones would not fit, the old ones are cleared. False = nothing played."""
        from time import ticks_add, ticks_diff
        now = self.now()
        self.vo = [e for e in self.vo if ticks_diff(e, now) > 0]
        if cut or len(self.vo) + len(stems) > 4:
            self.hush()
        ok = False
        try:
            au = self.vm.audio
            for st in stems:
                got = au.play_wav(SND + st + ".wav")
                if not got and self.vo:  # all 4 were busy after all: clear them, try again
                    self.hush()
                    got = au.play_wav(SND + st + ".wav")
                if got:
                    ok = True
                    self.vo.append(ticks_add(now, ms))
            took = self.since(now) // max(1, len(stems))
            self.wt = (self.wt * 3 + took) // 4 if self.wt else took
        except Exception as e:
            print("[SongPad] samples off:", type(e).__name__, e)
            self.snd = False
        return ok

    def strum(self, frets, capo=0, ms=45, alt=None):
        """Sound a chord shape. With the instrument sounds it is a real strum; `alt`
        is the shape to sound when a capo moves `frets` to one with no sound of its
        own. Otherwise: tones string by string, then lowest and highest together."""
        from spad import shapes
        if self.inst_on():
            fr = alt if capo else frets
            if fr and self.wav((shapes.stem(fr),), 2100, True):
                return True
        fz = shapes.freqs([f + capo if f >= 0 else f for f in frets])
        for f in fz:
            if not self.beep(f, f, ms):
                return False
        if fz:
            self.beep(fz[0], fz[-1], 240)
        return bool(fz)

    def ui_snd(self, kind):
        """Tiny menu tick (0 = flip, 1 = open), only if Menu sounds is on."""
        if self.cfg.get("uisound"):
            self.beep(1760 if kind else 1320, 0, 5)

    # ---------------------------------------------------------- screens + navigation
    def scr(self):
        """The module for the current screen, imported on first use. Only the two
        most recent screens stay loaded."""
        for m in self.mods:
            if m[0] == self.mode:
                return m[1]
        import sys
        import gc
        name = "spad.scr_" + self.mode
        gc.collect()
        __import__(name)
        mod = sys.modules[name]
        self.mods.append((self.mode, mod))
        while len(self.mods) > 2:
            old = self.mods.pop(0)[0]
            sys.modules.pop("spad.scr_" + old, None)
            try:
                delattr(sys.modules["spad"], "scr_" + old)
            except Exception:
                pass
        gc.collect()
        return mod

    def go(self, mode, push=True):
        prev = (self.mode, self.sel, self.scroll)
        self.clock_stop()  # a timed run never outlives its screen
        self.dt = 0
        self.mode = mode
        self.sel = self.scroll = 0
        try:
            m = self.scr()
            if hasattr(m, "enter"):
                m.enter(self)
        except Exception as e:
            print("[SongPad] cannot open", mode, type(e).__name__, e)
            self.mode, self.sel, self.scroll = prev
            self.flash("Could not open that (%s)" % type(e).__name__)
            return False
        if push:
            self.stack.append(prev)
        self.msg = ""
        self.icache = {}
        self.dirty = True
        return True

    def back(self):
        self.msg = ""
        self.icache = {}
        self.dirty = True
        self.clock_stop()
        self.dt = 0
        if self.stack:
            self.mode, self.sel, self.scroll = self.stack.pop()
            return True
        self.mode = "blades"
        return False

    # ---------------------------------------------------------- text entry
    def ask(self, title, initial, cb, max_chars=0):
        kb = self.vm.keyboard
        kb.reset()
        kb.title = title
        kb.response = initial
        self.ask_cb = cb
        self.ask_max = max_chars
        self.prev_mode = self.mode
        self.mode = "ask"
        # The prompt is drawn on the next tick, not here. Picoware's text screen reads
        # its key from vm.button (since late 2026), and that still holds the Enter that
        # opened this prompt until the tick is over. Drawn now, the prompt would take
        # that Enter as "save" and close itself.
        self.ask_new = True
        self.vm.input_manager.reset()

    def run_ask(self, button):
        kb = self.vm.keyboard
        if button == BUTTON_BACK:
            self.finish_ask(None)
            return
        first, self.ask_new = self.ask_new, False
        running = kb.run(force=first, max_characters=self.ask_max)
        if kb.is_finished:
            self.finish_ask(kb.response)
        elif not running:
            self.finish_ask(None)

    def finish_ask(self, text):
        self.vm.keyboard.reset()
        self.mode = self.prev_mode
        cb, self.ask_cb = self.ask_cb, None
        self.vm.input_manager.reset()
        self.icache = {}
        self.dirty = True
        if text is not None and cb:
            cb(text)
            self.touch()

    # ---------------------------------------------------------- persistence
    def save_song(self):
        if self.song:
            self.store.save_song(self.song)

    def open_song(self, sid):
        s = self.store.load_song(sid)
        if not s:
            self.flash("Could not open song")
            return
        self.song = s
        self.sec = self.tab = None
        self.edited = False
        self.last_snap = self.now()
        self.secs = self.store.load_sections(s)
        self.bpm = s.get("tempo", 100)
        self.sig = s.get("time", "4/4") if s.get("time") in SIGS else "4/4"
        for k in [k for k in self.bsel if k.startswith("song:")]:
            del self.bsel[k]
        for k in [k for k in self.bscroll if k.startswith("song:")]:
            del self.bscroll[k]
        self.bset, self.bi, self.fedit, self.msg = "song", 0, False, ""
        self.icache = {}
        self.start_anim("intro")
        self.dirty = True

    def close_song(self):
        self.flush(True, "closed song")
        sid = self.song["id"] if self.song else None
        self.song = self.sec = self.tab = None
        self.secs = {}
        self.bset, self.bi, self.fedit = "home", 0, False
        for i, e in enumerate(self.store.songs()):  # land back on the song just closed
            if e["id"] == sid:
                self.bsel["home:songs"] = i + 1
        self.icache = {}
        self.start_anim("intro")
        self.dirty = True

    # ---------------------------------------------------------- run loop
    AUTOSAVE_MS = 3000       # flush edits to the SD card this soon after the last change
    CHECKPOINT_MS = 120000   # also keep a revision at least this often while editing

    def touch(self):
        """Mark the open song as changed; autosave picks it up."""
        if not self.edited:
            self.edited = True
            self.edit_at = self.now()

    def now(self):
        from time import ticks_ms
        return ticks_ms()

    def since(self, t0):
        from time import ticks_ms, ticks_diff
        return ticks_diff(ticks_ms(), t0)

    def wall(self):
        from time import time
        try:
            return int(time())
        except Exception:
            return 0

    def flush(self, snap=False, why="auto"):
        """Write everything dirty (current section, tab, song). Optionally keep a revision."""
        if not self.song or self.run:  # a song shown from a set is read-only
            return
        try:
            if self.sec is not None and self.sec["id"] in self.secs:
                self.store.save_section(self.song["id"], self.sec)
            if self.tab is not None:
                self.store.save_tab(self.song["id"], self.tab)
            self.store.save_song_quiet(self.song)
            if snap:
                tbs = self.store.load_tabs(self.song)
                if self.tab is not None:
                    tbs[self.tab["id"]] = self.tab
                if self.store.snapshot(self.song, self.secs, tbs, self.wall(), why):
                    self.last_snap = self.now()
            self.edited = False
            self.last_flush = self.now()
        except Exception as e:
            self.flash("Autosave failed: " + str(e)[:24])

    def autosave_tick(self):
        if not self.edited:
            return
        if self.since(self.edit_at) >= self.AUTOSAVE_MS:
            self.flush(self.since(self.last_snap) >= self.CHECKPOINT_MS, "autosave")

    def tick(self):
        b = self.vm.button
        self.fresh = False
        # (writing to the card takes long: not while a timed run is on)
        if self.song and self.clk is None and self.mode in ("lines", "tab", "blades"):
            self.autosave_tick()
        if self.mode == "ask":
            self.run_ask(b)
            return
        if self.mode == "blades":
            if self.anim:
                if b == -1:  # no key: draw the next animation frame
                    self.draw_blades()
                    return
                self.anim = None  # a key press skips the rest of the animation
        else:
            try:
                tk = getattr(self.scr(), "tick", None)
            except Exception as e:
                self.lost(e)
                return
            if tk:
                tk(self)
        if b == -1:
            if self.dirty:
                self.show()
            return
        self.vm.input_manager.reset()
        if self.pop:
            self.key_pop(b)
        elif self.mode == "blades":
            self.key_blades(b)
        else:
            self.scr().key(self, b)
            if self.mode in ("lines", "tab") and b not in (
                    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK):
                self.touch()
        if self.clk:
            self.clk.busy()
        if self.mode != "ask":
            self.dirty = True
            self.show()

    def draw(self):
        self.dwait = None
        if self.mode == "blades":
            self.draw_blades()
            return
        try:
            m = self.scr()
        except Exception as e:
            self.lost(e)
            return
        t0 = self.now()
        m.draw(self)
        took = self.since(t0)
        # this screen's own redraw time: the last one, or more while it is still
        # settling down from a slower one (the first draw may read the card)
        self.dt = max(took, (self.dt + took) // 2) if self.dt else took
        if self.clk:
            self.clk.busy()

    # ---------------------------------------------------------- timed runs
    SHOW_WAIT = 400  # ms a redraw waits for a gap in a run before it goes ahead anyway

    def clock_start(self, delay=0):
        """Start a timed run. The screen is drawn first: once the clock runs, the
        sound has the right of way and a redraw has to wait for a gap."""
        from spad.clock import Clock
        self.draw()
        self.fresh = True
        self.tidied = -1
        self.clk = Clock()
        self.clk.start(delay)
        return self.clk

    def clock_stop(self):
        c = self.clk
        if c is None:
            return
        self.clk = None
        self.dwait = None
        if c.n:
            self.tm = (c.n, c.worst, c.lost, c.gap, self.dt, self.gt)
        if self.cfg_late:
            self.cfg_late = False
            self.store.save_settings(self.cfg)

    def save_cfg(self):
        """Save the settings - after the run, if one is on (the card is slow)."""
        if self.clk is None:
            self.store.save_settings(self.cfg)
        else:
            self.cfg_late = True

    def draw_ms(self):
        """What a redraw of this screen is expected to take, with a quarter to spare."""
        est = self.dt or self.ft
        return est + est // 4

    def show(self):
        """Redraw now - unless a timed run is on and the redraw would make its next
        step late. Then it waits for a gap, but no longer than SHOW_WAIT."""
        c = self.clk
        if c is not None:
            if self.fresh:  # the run began in this very tick and drew the screen itself
                self.dirty = False
                return
            if self.dwait is None:
                self.dwait = self.now()
            if c.room() <= self.draw_ms() and self.since(self.dwait) < self.SHOW_WAIT:
                return
        self.draw()

    def spare(self, draw=True, extra=0):
        """Call right after a step of a timed run has sounded: the time until the
        next one is used for a redraw and for tidying memory, each only if it fits.
        `extra` = ms past the next step that may be used too (silent steps follow).
        True = the screen was redrawn."""
        c = self.clk
        if c is None:
            return False
        if c.n % 8 == 0:
            self.tidy(extra)  # now and then memory goes first, or it might never fit
        drew = False
        if (draw or self.dirty) and c.room() + extra > self.draw_ms():
            self.draw()
            drew = True
        self.tidy(extra)
        return drew

    def tidy(self, extra=0):
        """Collect garbage if the run leaves room for it. Done at a moment we pick,
        MicroPython does not have to do it at a moment of its own, which could be
        right before a step."""
        c = self.clk
        if c is None or c.n == self.tidied or c.room() + extra <= 2 * self.gt:
            return
        import gc
        self.tidied = c.n
        t0 = self.now()
        gc.collect()
        took = self.since(t0)
        self.gt = max(took, (self.gt + took) // 2)
        c.busy()

    def lost(self, e):
        """A screen could not be (re)loaded, e.g. no memory: fall back to the menu."""
        print("[SongPad] screen lost", self.mode, type(e).__name__, e)
        if self.run:
            self.end_run()
        self.clock_stop()
        self.mode, self.stack, self.pop = "blades", [], None
        self.flash("Screen closed (%s)" % type(e).__name__)
        self.draw_blades()

    # ================================================================ POPUPS
    # One popup system for options menus, pickers and yes/no questions.
    # Up/Down picks, Enter runs the item, Back closes. An item's fn may be None
    # (it just closes the popup). Long lists scroll.
    POP_ROWS = 8

    def popup(self, title, items):
        self.pop = {"t": title, "i": items, "s": 0, "o": 0}
        self.dirty = True

    def ask_confirm(self, text, cb):
        self.popup(text, [("No", None), ("Yes", cb)])

    def key_pop(self, b):
        p = self.pop
        n = len(p["i"])
        if b == BUTTON_UP:
            p["s"] = (p["s"] - 1) % n
        elif b == BUTTON_DOWN:
            p["s"] = (p["s"] + 1) % n
        elif b in SELECT:
            fn = p["i"][p["s"]][1]
            self.pop = None
            self.msg = ""
            self.icache = {}
            if fn:
                fn()
            self.icache = {}
        elif b == BUTTON_BACK:
            self.pop = None
        self.dirty = True

    def draw_pop(self):
        p, d = self.pop, self.d
        col = self.accent()
        lh = self.lh + 7
        n = len(p["i"])
        rows = min(n, self.POP_ROWS)
        p["o"] = bl.scroll_for(p["s"], p["o"], rows)
        x, w = 22, self.W - 44
        th = self.lh + 9  # title band
        h = th + 6 + rows * lh + 6
        y = max(6, (self.bottom() - h) // 2)
        d.fill_rectangle(V(x - 2, y - 2), V(w + 4, h + 4), bl.shade(col, 55))  # frame
        d.fill_rectangle(V(x, y), V(w, h), bl.PANEL)
        d.fill_rectangle(V(x, y), V(w, th), col)
        d.fill_rectangle(V(x, y), V(w, th // 2), bl.shade(col, 125))
        d.fill_rectangle(V(x, y + th - 1), V(w, 1), bl.shade(col, 55))
        cols = (w - 24) // self.cw
        self.t(V(x + 8, y + 5), p["t"][:cols], FG)
        for k in range(p["o"], p["o"] + rows):
            yy = y + th + 6 + (k - p["o"]) * lh
            if k == p["s"]:
                self.sel_bar(x + 5, yy, w - 14, lh - 1, col)
            self.t(V(x + 14, yy + 3), p["i"][k][0][:cols - 1], FG)
        if n > rows:
            span = rows * lh
            bh = max(8, span * rows // n)
            by = y + th + 6 + (span - bh) * p["o"] // max(1, n - rows)
            d.fill_rectangle(V(x + w - 6, y + th + 6), V(2, span), bl.BAR)
            d.fill_rectangle(V(x + w - 6, by), V(2, bh), col)

    # ================================================================ BLADES
    # Xbox 360 style: a row of colored blades. Left/Right flips between blades,
    # Up/Down picks inside the open blade, Enter opens, Space shows options,
    # Back goes up one level. Opening a song swaps in that song's own blades.
    # Each blade: (id, title, color number in the theme).
    HOME_BLADES = (("songs", "Songs", 0), ("sets", "Sets", 3), ("ideas", "Ideas", 1),
                   ("tools", "Tools", 2), ("setup", "Settings", 4))
    SONG_BLADES = (("lyrics", "Lyrics", 0), ("chart", "Chart", 1), ("tabs", "Tabs", 2),
                   ("info", "Song", 3), ("history", "History", 4))
    TOOLS = (("Chord helper", "chords"), ("Chord shapes", "shapes"),
             ("Tuning notes", "tuner"), ("Metronome", "metro"))
    BIG_LISTS = ("songs", "sets", "tools", "lyrics", "tabs")
    INFO = ("title", "key", "mode", "tempo", "capo", "time",
            "metro", "shapes", "stats", "toset", "export")
    FIELDS = ("key", "mode", "tempo", "capo", "time")  # changed in place with the arrows
    SETUP = ("anim", "theme", "uisound", "click", "inst", "examples", "about")
    ANIMS = ("smooth", "quick", "off")
    # ms for a blade flip. A key press always cuts a slide short, so a longer,
    # gentler slide never makes the menu wait.
    DUR = {"smooth": 360, "quick": 270}
    COUNT = {"songs": "song", "sets": "set", "ideas": "idea", "lyrics": "section",
             "tabs": "tab", "history": "save"}
    EMPTY = {"songs": "No songs yet. Enter starts one. Settings can add examples.",
             "sets": "A set is a list of songs to play in order, for a gig or practice.",
             "ideas": "Catch a line or a title here before it gets away.",
             "lyrics": "Press Enter to add a verse and start writing.",
             "tabs": "Press Enter to add a guitar, bass or drum tab.",
             "history": "Checkpoints you save will show up here."}

    def blade_set(self):
        return self.SONG_BLADES if self.bset == "song" else self.HOME_BLADES

    def blade(self):
        """The open blade as (id, title, color)."""
        bs = self.blade_set()
        self.bi = max(0, min(self.bi, len(bs) - 1))
        b = bs[self.bi]
        return b[0], b[1], self.pal(b[2])

    def bkey(self):
        return self.bset + ":" + self.blade_set()[self.bi][0]

    def bsel_get(self):
        return self.bsel.get(self.bkey(), 0)

    def bsel_set(self, v):
        self.bsel[self.bkey()] = v
        self.dirty = True

    def items(self, bid):
        """Rows of the open blade, cached until something changes."""
        k = self.bkey()
        v = self.icache.get(k)
        if v is None:
            v = self.icache[k] = self.blade_items(bid)
            self.miss = True
        return v

    def blade_items(self, bid):
        if bid == "songs":
            return ["+ New song"] + [e["t"] + ("\tpin" if e.get("p") else "")
                                     for e in self.store.songs()]
        if bid == "sets":
            return ["+ New set"] + ["%s\t%d song%s" % (s["name"], len(s["songs"]),
                                                      "" if len(s["songs"]) == 1 else "s")
                                    for s in self.store.sets()]
        if bid == "ideas":
            return ["+ New idea"] + [i["text"] for i in self.store.list_ideas()]
        if bid == "tools":
            return [t[0] for t in self.TOOLS]
        if bid == "lyrics":
            return ["+ New section"] + self.sec_items()
        if bid == "tabs":
            return ["+ New tab"] + self.tab_items()
        if bid == "info":
            return self.info_rows()
        if bid == "history":
            return ["+ Save checkpoint"] + [self.rev_label(r) for r in self.revs]
        if bid == "setup":
            return self.setup_rows()
        return []  # chart: drawn as a page, not a list

    def blade_hint(self, bid):
        if self.fedit:
            return "L/R or Up/Dn change   Enter or Back done"
        back = "Back close" if self.bset == "song" else "Back exit"
        if bid == "chart":
            return "L/R blade  Enter full chart + play-along  " + back
        if bid == "setup":
            return "L/R blade  Up/Dn  Enter change  " + back
        return "L/R blade  Up/Dn  Enter open  Space opts  " + back

    def start_anim(self, kind, old=0):
        """Begin a slide, unless animation is off or this device draws too slowly
        to fit even one in-between frame."""
        dur = self.DUR.get(self.cfg.get("anim"), 0)
        self.anim = (kind, old, self.now(), dur) if dur and self.ft * 2 < dur else None

    def spine(self, x, w, label, c, bot):
        """A closed blade: dimmed color, lit left edge, shadowed right edge, name down the side."""
        d = self.d
        d.fill_rectangle(V(x, 0), V(w, bot), bl.shade(c, 75))
        d.fill_rectangle(V(x, 0), V(1, bot), bl.shade(c, 125))
        d.fill_rectangle(V(x + w - 2, 0), V(2, bot), bl.shade(c, 40))
        y = 8
        for ch in label.upper():
            if y + self.ch > bot:
                break
            self.t(V(x + (w - self.cw) // 2, y), ch, FG)
            y += self.ch + 1

    def draw_blades(self):
        d = self.d
        t0 = self.now()
        self.miss = False
        bs = self.blade_set()
        bid, name, col = self.blade()
        bot = self.H - self.hint_h
        n = len(bs)
        final = bl.layout(n, self.bi, self.W)
        rects, ox = final, 0
        if self.anim:
            kind, old, start, dur = self.anim
            # aim for where the slide will be when this frame reaches the screen
            p = bl.ease(self.since(start) + self.ft, dur)
            if p >= 940:
                self.anim = None
            elif kind == "flip":
                rects = bl.slide(n, old, self.bi, self.W, p, 1000)
            else:  # intro: the whole row slides in from the right
                ox = self.W * (1000 - p) // 1000
        d.erase()
        ax, aw = 0, 0
        for i, x, w in rects:
            x += ox
            if x >= self.W:
                continue
            w = min(w, self.W - x)
            c = self.pal(bs[i][2])
            if i == self.bi:
                ax, aw = x, w
            elif w <= bl.SPINE + 2:
                self.spine(x, w, bs[i][1], c, bot)
            else:  # the blade that is closing, caught mid-slide: it keeps its name
                self.header(x, w, bs[i][1], c)
                d.fill_rectangle(V(x + w - 1, 0), V(1, bot), bl.EDGE)
        self.hintbar(self.blade_hint(bid))
        if aw <= 0:
            self.end()
            return
        # The open blade shows its content on every frame, cut to the width it has
        # right now, so nothing waits for the slide to finish.
        items = self.items(bid)
        cnt = ""
        if bid in self.COUNT and aw > 170:
            c = len(items) - 1
            cnt = "%d %s%s" % (c, self.COUNT[bid], "" if c == 1 else "s")
        self.header(ax, aw, name, col, cnt)
        d.fill_rectangle(V(ax + aw - 1, 0), V(1, bot), bl.EDGE)
        hcw = self.W // self.hcols
        clip = max(0, (aw - 24) // self.cw)          # body characters that fit right now
        cols = (final[self.bi][2] - 24) // self.cw   # ...and once the blade is fully open
        if self.song:
            s = self.song
            ctx = "%s  %s %s  %d bpm" % (s["title"], s["key"], s["mode"], s["tempo"])
        else:
            ctx = "SongPad"
        self.t(V(ax + 12, self.top_h + 5), ctx[: max(0, (aw - 20) // hcw)], bl.MUTED, F_HINT)
        top = self.top_h + self.hint_h + 8
        if bid == "chart":
            y = top
            colr = {"h": bl.shade(col, 175), "c": YELLOW, "t": FG}
            for kind, text in self.chart_rows(cols):
                if y + self.lh > self.bottom() - (self.lh + 6 if self.msg else 0):
                    break
                self.t(V(ax + 12, y), text[:clip], colr[kind])
                y += self.lh
            if y == top:
                self.t(V(ax + 12, y), "No sections yet"[:clip], bl.MUTED)
        else:
            k = self.bkey()
            self.sel = min(self.bsel.get(k, 0), max(0, len(items) - 1))
            self.scroll = self.bscroll.get(k, 0)
            if self.fedit:
                items = list(items)
                items[self.sel] = "< " + items[self.sel] + " >"
            big = bid in self.BIG_LISTS
            self.list_view(items, top=top, big=big, x=ax, w=aw,
                           hi=bl.shade(col, 55) if self.fedit else col, chev=big)
            self.bscroll[k] = self.scroll
            if len(items) == 1 and bid in self.EMPTY:
                y = top + self.blh + 10
                for part in bl.wrap(self.EMPTY[bid], cols):
                    self.t(V(ax + 12, y), part[:clip], bl.MUTED)
                    y += self.lh
        self.toast(ax, aw)
        self.end()
        if not self.miss:
            self.ft = (self.ft * 3 + self.since(t0)) // 4

    def key_blades(self, b):
        if self.fedit:
            self.key_field(b)
            return
        bs = self.blade_set()
        bid = self.blade()[0]
        items = self.items(bid)
        n = len(items)
        sel = min(self.bsel_get(), max(0, n - 1))
        if b in (BUTTON_LEFT, BUTTON_RIGHT):
            nb = bl.move(self.bi, 1 if b == BUTTON_RIGHT else -1, len(bs))
            if nb != self.bi:
                old, self.bi, self.msg = self.bi, nb, ""
                self.ui_snd(0)
                if self.blade()[0] == "history":
                    self.flush(True, "checkpoint")
                    self.revs = self.store.revisions(self.song["id"])
                    self.icache = {}
                self.start_anim("flip", old)
        elif b == BUTTON_UP and n:
            self.bsel_set((sel - 1) % n)
        elif b == BUTTON_DOWN and n:
            self.bsel_set((sel + 1) % n)
        elif b in SELECT:
            self.ui_snd(1)
            self.blade_enter(bid, sel)
        elif b in (BUTTON_SPACE, BUTTON_O):  # Space or O = options for this item
            opts = self.blade_opts(bid, sel) if n else None
            if opts:
                self.popup(items[sel].split("\t")[0], opts)
            else:
                self.flash("No options for this item")
        elif b == BUTTON_N and n and items[0][:1] == "+":
            self.blade_enter(bid, 0)
        elif b == BUTTON_BACK:
            if self.bset == "song":
                self.close_song()
            else:
                self.vm.back()
        self.dirty = True

    def blade_enter(self, bid, i):
        self.icache = {}
        if bid == "songs":
            if i == 0:
                self.ask("Song title", "", self.made_song, 40)
            else:
                self.open_song(self.store.songs()[i - 1]["id"])
        elif bid == "sets":
            if i == 0:
                self.ask("Set name", "", self.made_set, 30)
            else:
                self.open_set(i - 1)
        elif bid == "ideas":
            if i == 0:
                self.ask("New idea", "", self.add_idea, 120)
            else:
                self.show_idea(i - 1)
        elif bid == "tools":
            self.sh = self.shv = 0
            self.go(self.TOOLS[i][1])
        elif bid == "chart":
            self.semis = 0
            self.go("chart")
        elif bid == "lyrics":
            if i == 0:
                self.add_section()
            else:
                self.edit_section(i - 1)
        elif bid == "tabs":
            if i == 0:
                self.popup("New tab for", [
                    ("Guitar", lambda: self.add_tab("guitar")),
                    ("Bass", lambda: self.add_tab("bass")),
                    ("Drums", lambda: self.add_tab("drums"))])
            else:
                self.edit_tab(i - 1)
        elif bid == "info":
            self.info_enter(self.INFO[i])
        elif bid == "history":
            if i == 0:
                self.flush(True, "manual")
                self.revs = self.store.revisions(self.song["id"])
                self.bsel_set(1 if self.revs else 0)
                self.flash("Checkpoint saved")
            else:
                seq = self.revs[i - 1]["seq"]
                self.ask_confirm("Restore #%d?" % seq, lambda: self.do_restore(seq))
        elif bid == "setup":
            self.setup_change(self.SETUP[i])

    def blade_opts(self, bid, i):
        """Options popup items for the selected row, or None."""
        if i == 0 and bid not in ("tools", "info", "setup"):
            return None
        k = i - 1
        if bid == "songs":
            e = self.store.songs()[k]
            sid, t, pin = e["id"], e["t"], e.get("p")
            return [("Open", lambda: self.open_song(sid)),
                    ("Rename", lambda: self.ask("Song title", t,
                                                lambda x: self.rename_song(sid, x), 40)),
                    ("Unpin" if pin else "Pin to top", lambda: self.pin_song(sid, not pin)),
                    ("Duplicate", lambda: self.dup_song(sid)),
                    ("Add to a set", lambda: self.add_to_set(sid)),
                    ("Delete", lambda: self.ask_confirm("Delete %s?" % t[:16],
                                                        lambda: self.del_song(sid)))]
        if bid == "sets":
            name = self.store.sets()[k]["name"]
            return [("Open", lambda: self.open_set(k)),
                    ("Play from the top", lambda: self.play_set(k)),
                    ("Rename", lambda: self.ask("Set name", name,
                                                lambda x: self.rename_set(k, x), 30)),
                    ("Delete", lambda: self.ask_confirm("Delete set %s?" % name[:12],
                                                        lambda: self.del_set(k)))]
        if bid == "lyrics":
            return [("Edit lines", lambda: self.edit_section(k)),
                    ("Change type", lambda: self.cycle_type(k)),
                    ("Move up", lambda: self.move_section(k, -1)),
                    ("Move down", lambda: self.move_section(k, 1)),
                    ("Repeat at end", lambda: self.repeat_section(k)),
                    ("Remove", lambda: self.ask_confirm("Remove section?",
                                                        lambda: self.del_section(k)))]
        if bid == "tabs":
            return [("Edit", lambda: self.edit_tab(k)),
                    ("Play", lambda: self.edit_tab(k, True)),
                    ("Rename", lambda: self.rename_tab(k)),
                    ("Delete", lambda: self.ask_confirm("Delete tab?", lambda: self.del_tab(k)))]
        if bid == "ideas":
            return [("View", lambda: self.show_idea(k)),
                    ("Start a song from it", lambda: self.idea_to_song(k)),
                    ("Delete", lambda: self.ask_confirm("Delete this idea?",
                                                        lambda: self.del_idea(k)))]
        if bid == "history":
            seq = self.revs[k]["seq"]
            return [("Restore", lambda: self.ask_confirm("Restore #%d?" % seq,
                                                         lambda: self.do_restore(seq)))]
        return None

    # ---- songs + ideas
    def made_song(self, t):
        s = self.store.new_song(t.strip() or "Untitled")
        self.open_song(s["id"])

    def rename_song(self, sid, t):
        s = self.store.load_song(sid)
        if s and t.strip():
            s["title"] = t.strip()
            self.store.save_song(s)

    def rename_open(self, t):
        self.song["title"] = t.strip() or self.song["title"]
        self.save_song()

    def del_song(self, sid):
        self.store.delete_song(sid)
        self.bsel_set(max(0, self.bsel_get() - 1))

    def pin_song(self, sid, on):
        self.store.set_pin(sid, on)
        for i, e in enumerate(self.store.songs()):  # follow the song to its new row
            if e["id"] == sid:
                self.bsel_set(i + 1)
        self.flash("Pinned to the top" if on else "Unpinned")

    def dup_song(self, sid):
        new = self.store.duplicate_song(sid)
        if new:
            self.bsel_set(len(self.store.index()))
            self.flash("Copied as " + new["title"][:20])
        else:
            self.flash("Could not copy song")

    def idea_to_song(self, k):
        ideas = self.store.list_ideas()
        if k >= len(ideas):
            return
        text = ideas[k]["text"]
        s = self.store.new_song(text[:30])
        sec = self.store.new_section(s, "verse")
        sec["lines"][0]["t"] = text[:80]
        self.store.save_section(s["id"], sec)
        self.store.save_song(s)
        self.open_song(s["id"])

    def del_idea(self, k):
        ideas = self.store.list_ideas()
        if k < len(ideas):
            self.store.delete_idea(ideas[k]["id"])
            self.bsel_set(max(0, min(k + 1, len(ideas) - 1)))

    def add_idea(self, t):
        if t.strip():
            from time import time, gmtime
            g = gmtime(time())
            self.store.add_idea(t.strip(), int(time()), "%04d-%02d" % (g[0], g[1]))

    def show_idea(self, k):
        ideas = self.store.list_ideas()
        if k < len(ideas):
            lines = bl.wrap(ideas[k]["text"], (self.W - 44) // self.cw - 5)
            self.popup("Idea", [(ln, None) for ln in lines])

    # ---- sets (set lists)
    def made_set(self, t):
        st = self.store.new_set(t.strip() or "Set")
        self.setid = st["id"]
        self.bsel_set(len(self.store.sets()))
        self.go("set")

    def open_set(self, k):
        sets = self.store.sets()
        if k < len(sets):
            self.setid = sets[k]["id"]
            self.go("set")

    def rename_set(self, k, t):
        sets = self.store.sets()
        if k < len(sets) and t.strip():
            sets[k]["name"] = t.strip()
            self.store.save_sets(sets)

    def del_set(self, k):
        sets = self.store.sets()
        if k < len(sets):
            sets.pop(k)
            self.store.save_sets(sets)
            self.bsel_set(max(0, min(k + 1, len(sets))))

    def play_set(self, k, start=0):
        sets = self.store.sets()
        if k < len(sets):
            self.start_run(sets[k], start)

    def add_to_set(self, sid):
        opts = []
        for i, st in enumerate(self.store.sets()):
            opts.append((st["name"], lambda i=i: self.put_in_set(i, sid)))
        opts.append(("+ New set", lambda: self.ask(
            "Set name", "", lambda t: self.put_in_set(-1, sid, t), 30)))
        self.popup("Add to which set?", opts)

    def put_in_set(self, k, sid, new_name=None):
        if new_name is not None:
            self.store.new_set(new_name.strip() or "Set")
        sets = self.store.sets()
        st = sets[k]
        if sid in st["songs"]:
            self.flash("Already in " + st["name"][:18])
            return
        st["songs"].append(sid)
        self.store.save_sets(sets)
        self.flash("Added to " + st["name"][:20])

    # Playing a set: its songs open one after another as read-only charts.
    def start_run(self, st, i=0):
        have = set(e["id"] for e in self.store.index())
        ids = [x for x in st["songs"] if x in have]
        if not ids:
            self.flash("This set has no songs yet")
            return
        self.run = {"ids": ids, "i": max(0, min(i, len(ids) - 1)), "name": st["name"]}
        if not (self.load_run() and self.go("chart")):
            self.end_run()

    def load_run(self):
        r = self.run
        s = self.store.load_song(r["ids"][r["i"]])
        if not s:
            self.flash("Could not open song")
            return False
        self.song, self.secs = s, self.store.load_sections(s)
        self.semis = self.sel = 0
        self.pl = None
        self.clock_stop()
        self.bpm = s.get("tempo", 100)
        self.sig = s.get("time", "4/4") if s.get("time") in SIGS else "4/4"
        self.icache = {}
        return True

    def end_run(self):
        self.clock_stop()
        self.run = self.song = self.sec = self.tab = self.pl = None
        self.secs = {}

    # ---- Song blade
    def info_rows(self):
        s = self.song
        return ["Title: " + s["title"], "Key: %s" % s["key"], "Mode: " + s["mode"],
                "Tempo: %d bpm" % s["tempo"],
                "Capo: %d (play %s shapes)" % (s["capo"], theory.capo_shapes(s["key"], s["capo"])),
                "Time: " + s.get("time", "4/4"),
                "Metronome at song tempo", "Chord shapes in this key", "Song stats",
                "Add to a set", "Export ChordPro + TXT"]

    def info_enter(self, f):
        s = self.song
        if f == "title":
            self.ask("Song title", s["title"], self.rename_open, 40)
        elif f in self.FIELDS:
            self.fedit = True
        elif f == "metro":
            self.bpm = s["tempo"]
            self.go("metro")
        elif f == "shapes":
            self.ck = KEYS.index(s["key"]) if s["key"] in KEYS else 0
            self.cminor = s["mode"] == "minor"
            self.ccapo = s["capo"]
            self.sh = self.shv = 0
            self.go("shapes")
        elif f == "stats":
            st = fmt.stats(s, self.secs)
            rows = ["Sections: %d" % st["sections"] + (
                        " (%d with repeats)" % st["parts"] if st["parts"] != st["sections"] else ""),
                    "Lines: %d" % st["lines"], "Words: %d" % st["words"], "Tabs: %d" % st["tabs"]]
            rows += bl.wrap("Chords: " + (" ".join(st["chords"]) or "none yet"),
                            (self.W - 44) // self.cw - 5)
            self.popup("Song stats", [(r, None) for r in rows])
        elif f == "toset":
            self.add_to_set(s["id"])
        elif f == "export":
            self.do_export()

    def key_field(self, b):
        """Song blade: arrows change the selected field (key, mode, tempo, capo, time)."""
        s = self.song
        f = self.INFO[self.bsel_get()]
        if b in (BUTTON_LEFT, BUTTON_RIGHT, BUTTON_UP, BUTTON_DOWN):
            d = 1 if b in (BUTTON_RIGHT, BUTTON_UP) else -1
            if f == "key":
                i = KEYS.index(s["key"]) if s["key"] in KEYS else 0
                s["key"] = KEYS[(i + d) % len(KEYS)]
            elif f == "mode":
                s["mode"] = "minor" if s["mode"] == "major" else "major"
            elif f == "tempo":
                s["tempo"] = max(30, min(260, s["tempo"] + d * 2))
                self.bpm = s["tempo"]
            elif f == "capo":
                s["capo"] = max(0, min(12, s["capo"] + d))
            elif f == "time":
                i = SIGS.index(s.get("time", "4/4")) if s.get("time", "4/4") in SIGS else 2
                s["time"] = self.sig = SIGS[(i + d) % len(SIGS)]
            self.touch()
        elif b in SELECT or b == BUTTON_BACK:
            self.fedit = False
            self.save_song()
        self.icache = {}
        self.dirty = True

    def do_export(self):
        s = self.song
        tbs = self.store.load_tabs(s)
        base = "%s/exports/%s" % (self.store.root, "".join(
            c if c.isalpha() or c.isdigit() else "_" for c in s["title"])[:24] or s["id"])
        self.store.write_text(base + ".cho", fmt.to_chordpro(s, self.secs, tbs))
        self.store.write_text(base + ".txt", fmt.to_text(s, self.secs, tbs))
        self.flash("Saved " + base.split("/")[-1] + ".cho/.txt")

    # ---- Settings blade
    def setup_rows(self):
        c = self.cfg
        an = c.get("anim", "smooth")
        return ["Animation: " + an[:1].upper() + an[1:],
                "Theme: " + bl.THEMES[c.get("theme", 0) % len(bl.THEMES)][0],
                "Menu sounds: " + ("On" if c.get("uisound") else "Off"),
                "Metronome click: " + ("On" if c.get("click") else "Off"),
                "Instrument sounds: " + ("Off" if not c.get("inst", 1) else
                                         "On" if self.inst_on() else "Not on card"),
                "Add example songs",
                "About SongPad"]

    def setup_change(self, key):
        c = self.cfg
        if key == "about":
            import gc
            gc.collect()
            rows = ["SongPad " + VERSION, "Offline songwriting notebook",
                    "Files: /picoware/songpad/",
                    "Free memory: %d KB" % (gc.mem_free() // 1024),
                    "Screen redraw: %d ms" % self.ft]
            if self.wt:
                rows.append("Sound start: %d ms" % self.wt)
            if self.tm:  # how well the last metronome / play-along / tab run kept time
                rows.append("Last run: %d steps" % self.tm[0])
                rows.append(" latest %d ms, lost %d" % (self.tm[1], self.tm[2]))
                rows.append(" gap %d draw %d tidy %d" % (self.tm[3], self.tm[4], self.tm[5]))
            self.popup("About", [(r, None) for r in rows])
            return
        if key == "examples":
            self.add_examples()
            return
        if key == "anim":
            i = self.ANIMS.index(c["anim"]) if c.get("anim") in self.ANIMS else 0
            c["anim"] = self.ANIMS[(i + 1) % len(self.ANIMS)]
        elif key == "theme":
            c["theme"] = (c.get("theme", 0) + 1) % len(bl.THEMES)
        elif key == "inst":
            self.hush()
            c["inst"] = 0 if c.get("inst", 1) else 1
            self.snd = None  # look on the card again
        else:  # uisound, click: on/off
            c[key] = 0 if c.get(key) else 1
        self.store.save_settings(c)
        if key == "uisound":
            self.ui_snd(1)

    def add_examples(self):
        """Copy the example songs into the song list (ones already there are skipped)."""
        import sys
        self.msg = "Adding example songs..."
        self.draw_blades()
        try:
            from spad import examples
            n = examples.add(self.store)
        except Exception as e:
            print("[SongPad] examples:", type(e).__name__, e)
            n = -1
        sys.modules.pop("spad.examples", None)
        try:
            delattr(sys.modules["spad"], "examples")
        except Exception:
            pass
        self.icache = {}
        self.flash("Could not add the examples" if n < 0 else
                   "Examples are already here" if n == 0 else
                   "Added %d example song%s" % (n, "" if n == 1 else "s"))

    # ================================================================ SECTIONS (Lyrics blade)
    # Section k is song["order"][k]; on the blade it is row k + 1 (row 0 = "+ New").
    def sec_items(self):
        out = []
        for sid in self.song["order"]:
            sc = self.secs.get(sid)
            n = len(sc["lines"]) if sc else 0
            out.append("%d. %s\t%d line%s" % (len(out) + 1, sc["label"] if sc else "?",
                                              n, "" if n == 1 else "s"))
        return out

    def add_section(self):
        order = self.song["order"]
        typ = "verse" if not order else (
            "chorus" if self.secs[order[-1]]["type"] == "verse" else "verse")
        sc = self.store.new_section(self.song, typ)
        if not sc:
            self.flash("Song is full: %d sections" % len(self.secs))
            return
        self.secs[sc["id"]] = sc
        self.save_song()
        self.bsel_set(len(order))

    def edit_section(self, k):
        self.sec = self.secs.get(self.song["order"][k])
        if self.sec:
            self.line = self.col = 0
            self.go("lines")

    def cycle_type(self, k):
        sc = self.secs[self.song["order"][k]]
        ts = fmt.SECTION_TYPES
        sc["type"] = ts[(ts.index(sc["type"]) + 1) % len(ts)]
        sc["label"] = sc["type"][:1].upper() + sc["type"][1:]
        self.store.save_section(self.song["id"], sc)

    def move_section(self, k, d):
        order = self.song["order"]
        j = k + d
        if 0 <= j < len(order):
            order[k], order[j] = order[j], order[k]
            self.save_song()
            self.bsel_set(j + 1)

    def repeat_section(self, k):
        self.song["order"].append(self.song["order"][k])
        self.save_song()
        self.flash("Added a repeat at the end")

    def del_section(self, k):
        order = self.song["order"]
        sid = order.pop(k)
        self.sec = None
        if sid not in order:
            self.store.delete_section(self.song, sid)
            self.secs.pop(sid, None)
        self.bsel_set(max(0, min(k + 1, len(order))))
        self.save_song()

    # ================================================================ CHART
    def chart_rows(self, width=None):
        """The whole song as (kind, text) rows: h = section heading, c = chords, t = lyric."""
        width = self.cols - 2 if width is None else width
        k = "rows:%d:%d" % (width, self.semis)
        rows = self.icache.get(k)
        if rows is not None:
            return rows
        rows = []
        flats = theory.uses_flats(self.song["key"])
        for sid in self.song["order"]:
            sc = self.secs.get(sid)
            if not sc:
                continue
            rows.append(("h", "[%s]" % sc["label"]))
            rows.extend(fmt.chart_lines(sc, self.semis, flats, width))
            rows.append(("t", ""))
        self.icache[k] = rows
        return rows

    # ================================================================ TABS (Tabs blade)
    # Tab k is song["tabs"][k]; on the blade it is row k + 1 (row 0 = "+ New tab").
    def tab_items(self):
        items = []
        for tid in self.song["tabs"]:
            t = self.store.load_tab(self.song["id"], tid)
            if t:
                nb = len(t["bars"])
                items.append("%s\t%d bar%s" % (t.get("name", "?"), nb, "" if nb == 1 else "s"))
            else:
                items.append("?")
        return items

    def add_tab(self, inst):
        if not self.store.new_tab(self.song, tabs.new_tab(inst, 1)):
            self.flash("Song is full: %d tabs" % len(self.song["tabs"]))
            return
        self.save_song()
        self.bsel_set(len(self.song["tabs"]))

    def edit_tab(self, k, play=False):
        self.tab = self.store.load_tab(self.song["id"], self.song["tabs"][k])
        if self.tab:
            self.tbar = self.tstep = self.trow = 0
            self.tauto = play
            self.go("tab")
        else:
            self.flash("Could not open tab")

    def rename_tab(self, k):
        sid, tid = self.song["id"], self.song["tabs"][k]
        t = self.store.load_tab(sid, tid)
        if not t:
            return

        def ren(name):
            if name.strip():
                t["name"] = name.strip()
                self.store.save_tab(sid, t)
                self.tab = None  # drop the editor's older copy so autosave cannot undo this
        self.ask("Tab name", t.get("name", ""), ren, 24)

    def del_tab(self, k):
        self.tab = None
        self.store.delete_tab(self.song, self.song["tabs"][k])
        self.bsel_set(max(0, min(k + 1, len(self.song["tabs"]))))
        self.save_song()

    # ================================================================ HISTORY
    def rev_label(self, r):
        ts = r.get("ts", 0)
        if ts > 1700000000:
            from time import gmtime
            g = gmtime(ts)
            when = "%02d-%02d %02d:%02d" % (g[1], g[2], g[3], g[4])
        else:
            when = "no clock"
        return "#%d %s %s %dsec/%dtab" % (r["seq"], when, r.get("why", "")[:12], r.get("ns", 0), r.get("nt", 0))

    def do_restore(self, seq):
        tbs = self.store.load_tabs(self.song)
        got = self.store.restore(self.song, self.secs, tbs, seq, self.wall())
        if not got:
            self.flash("Revision missing")
            return
        self.song, self.secs = got[0], got[1]
        self.sec = self.tab = None
        self.edited = False
        self.revs = self.store.revisions(self.song["id"])
        self.icache = {}
        self.bsel_set(1 if self.revs else 0)
        self.flash("Restored #%d (undo = newest)" % seq)
