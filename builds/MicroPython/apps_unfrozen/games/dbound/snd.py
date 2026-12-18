# dbound/snd.py - music + sound effects through Picoware's WAV mixer.
#
# Hardware path (see docs/HARDWARE.md): vm.audio -> native Audio -> PWM on GPIO 26/27 (PicoCalc
# speakers / headphone jack). play_wav() streams from the SD card and returns immediately; the
# native mixer runs up to 4 WAV streams at once on core 1, so effects layer over music.
# WAVs are 8-bit mono 11025 Hz (same as Pico Bomber, which ships on the PicoCalc). There is no
# native looping, so music is re-triggered just before its known length runs out (sndinfo.py),
# exactly the pattern Pico Bomber uses. Every call is guarded: no audio, no SD pack -> silent.
from utime import ticks_ms, ticks_diff
from dbound import sndinfo

ROOT = "/picoware/apps/games/dbound/wav/"         # play_wav path (SD root)
STORE = "picoware/apps/games/dbound/wav/"         # storage path (no leading slash)
GUARD_MS = 35                               # restart a loop this early to hide the seam
RETRY_MS = 120                              # mixer full -> retry soon instead of going silent


class Sound:
    def __init__(self, vm):
        self.a = None
        self.music_on = True
        self.sfx_on = True
        self.volume = 60          # 1.6: the default (playtests settled on 60)
        self.cur = ""          # track that should be playing ("" = none)
        self.t0 = 0            # (re)start it once ticks_diff(now, t0) >= wait
        self.wait = 0
        self.playing = ""      # track actually started
        self.last = ""
        self.last_at = 0
        try:
            if vm.has_audio and vm.storage.exists(STORE + "town.wav"):
                self.a = vm.audio
        except Exception:
            self.a = None
        self.sys_vol = None             # the mixer's volume before the game set its own
        try:
            self.sys_vol = self.a.volume
        except Exception:
            pass
        self.set_volume(self.volume)    # without options.json the default must reach the mixer too

    def _at(self, ms):
        """Schedule the next (re)start ms from now (start+length; never ticks_add, which
        breaks in the desktop simulator where ticks_ms() is unmasked)."""
        self.t0 = ticks_ms()
        self.wait = ms

    @property
    def ok(self):
        return self.a is not None

    def _play(self, name):
        try:
            return bool(self.a.play_wav(ROOT + name + ".wav"))
        except Exception:
            return False

    def _stop(self):
        try:
            self.a.stop()
        except Exception:
            pass
        self.playing = ""

    def set_volume(self, v):
        self.volume = max(0, min(100, v))
        if self.a is not None:
            try:
                self.a.set_volume(self.volume)
            except Exception:
                pass

    # ---- music
    def music(self, name):
        """Switch the background track (no-op if it is already the one playing)."""
        if self.a is None or name == self.cur:
            return
        self.cur = name
        self._stop()
        self._at(0)
        self.update()

    def jingle(self, name, then=None):
        """Play a one-shot tune (victory, heal) and resume `then` (default: current) after it."""
        if self.a is None:
            return
        self._stop()
        if self.music_on:
            self._play(name)
        self.cur = self.cur if then is None else then
        self._at(sndinfo.MUSIC_MS.get(name, 1000))

    def update(self):
        """Call every frame: keeps the current track looping."""
        if self.a is None or not self.music_on or not self.cur:
            return
        if ticks_diff(ticks_ms(), self.t0) < self.wait:
            return
        if self._play(self.cur):
            self.playing = self.cur
            if self.cur in sndinfo.LOOPING:
                self._at(sndinfo.MUSIC_MS[self.cur] - GUARD_MS)
            else:
                self._at(1 << 29)
        else:
            self._at(RETRY_MS)

    def toggle_music(self):
        self.music_on = not self.music_on
        if self.a is not None:
            if self.music_on:
                self._at(0)
            else:
                self._stop()

    # ---- effects
    def sfx(self, name):
        if self.a is None or not self.sfx_on:
            return
        now = ticks_ms()
        if name == self.last and ticks_diff(now, self.last_at) < 90:
            return
        if self._play(name):
            self.last, self.last_at = name, now

    def stop(self):
        if self.a is not None:
            self._stop()
            if self.sys_vol is not None:    # leaving the game: give the other apps theirs back
                try:
                    self.a.set_volume(self.sys_vol)
                except Exception:
                    pass
        self.cur = ""
