# dbound/app.py - Dustbound: a Game Boy-style critter-catching RPG for Picoware / PicoCalc.
#
# Controls (PicoCalc keyboard):
#   arrows (or W A S D) = d-pad      Enter / Space / Z = A      Backspace / Esc / X = B
#   M or Tab = START menu
#
# The app is a small script engine: self.q holds steps ("say" text, "anim" generators that
# draw frames, "do" callbacks, sound cues, waits). Input only reaches the current screen
# (self.mode) when the queue is idle, which keeps every scripted sequence - doors, trainers,
# battle turns - in order without nested callbacks.
from gc import collect
from utime import ticks_ms, ticks_diff
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER, BUTTON_BACK, BUTTON_START,
    BUTTON_W, BUTTON_A, BUTTON_S, BUTTON_D, BUTTON_ENTER, BUTTON_SPACE, BUTTON_Z, BUTTON_J,
    BUTTON_BACKSPACE, BUTTON_ESCAPE, BUTTON_X, BUTTON_K, BUTTON_M, BUTTON_TAB,
)
from dbound import data, art, blackbox, savefile, notes
from dbound.ui import Gfx, pages, S0, S1, S2, S3, F_S, F_M, F_B, F_XL
from dbound.scene import Overworld, BattleView
from dbound.world import World, DIRS
from dbound.mon import Mon
from dbound.snd import Sound
from dbound.menus import Menus
from dbound.fight import Fight
from dbound.box import Box

KEYS = {
    BUTTON_UP: "up", BUTTON_W: "up", BUTTON_DOWN: "down", BUTTON_S: "down",
    BUTTON_LEFT: "left", BUTTON_A: "left", BUTTON_RIGHT: "right", BUTTON_D: "right",
    BUTTON_ENTER: "a", BUTTON_CENTER: "a", BUTTON_SPACE: "a", BUTTON_Z: "a", BUTTON_J: "a",
    BUTTON_BACKSPACE: "b", BUTTON_BACK: "b", BUTTON_ESCAPE: "b", BUTTON_X: "b", BUTTON_K: "b",
    BUTTON_M: "start", BUTTON_TAB: "start", BUTTON_START: "start",
}
SAVE_DIR = savefile.DIR
OPTS = SAVE_DIR + "/options.json"
FRAME_MS = 45            # minimum time an animation frame stays on screen
LOW_BATT = 6             # % - autosave below this (southbridge battery gauge)
BATT_MS = 30000          # read the gauge this often (the southbridge refreshes it every 20 s)
VERSION = data.VERSION
# What Doc says before and after handing over each Field Note (track S.1)
DOC_SAYS = {"exhaustion": ["Doc: Heat gets couriers", "as fast as critters."],
            "bleeding": ["Doc: One more thing", "every courier needs."],
            "snakebite": ["Doc: Met a Rattler out", "there, eh? Listen up."]}
DOC_AFTER = {"snakebite": ["Antidote's for critters.", "A bitten person needs a", "doctor, fast."]}


class App(Menus, Fight, Box):
    def __init__(self, vm):
        self.vm = vm
        self.g = Gfx(vm.draw)
        self.ow = Overworld(self.g)
        self.bv = BattleView(self.g)
        self.snd = Sound(vm)
        self.w = None
        self.bt = None
        self.mode = "title"
        self.q = []
        self.page = None
        self.last_page = None
        self.anim = None
        self.hold_t = 0
        self.hold_ms = 0            # current animation frame / pause length
        self.pending = None         # newest key press not yet handled
        self.fast = False           # tests: skip animation timing (simulator scripts)
        self.foot = 1
        self.sel = {}
        self.clerk = {"name": "Clerk"}   # the shop npc you're talking to (its name and stock)
        self.batt = None
        self.low_saved = False
        self.low_due = False        # battery is low: autosave at the next quiet moment on the map
        self.t_idle = ticks_ms()
        self.t_batt = self.t_idle   # its own timer: key presses must not put the reading off
        self.t_tick = self.t_idle   # play time: counted per frame while a game is loaded
        self.title_i = 0
        try:
            self.has_save = savefile.exists(vm.storage)
        except Exception:
            self.has_save = False
        self.bright = 100
        self.sys_bright = None
        self.load_opts()
        self.read_battery()
        self.snd.music("town")
        blackbox.mark(VERSION + " title")

    # ================================================================ engine
    def tick(self):
        now = ticks_ms()
        if self.w is not None:
            dt = ticks_diff(now, self.t_tick)
            if 0 < dt < 1000:           # a longer gap is the device asleep, not play
                self.w.play_ms += dt
        self.t_tick = now
        # Picoware's view manager shows a key for exactly one frame (it resets input after
        # every run()), so read it every frame and keep the newest press until we can act on
        # it - presses made during an animation are not lost, and a held / repeated arrow
        # keeps walking smoothly.
        b = self.vm.button
        if b != -1:
            k = KEYS.get(b)
            if k is not None:
                self.pending = k
                self.t_idle = now
        self.snd.update()
        if ticks_diff(now, self.t_batt) > BATT_MS:      # in every mode, however busy the keys are
            self.t_batt = now
            self.read_battery()
            if self.batt is not None and self.batt <= LOW_BATT and not self.low_saved:
                self.low_due = not self.charging()
        if self.hold_ms:
            if ticks_diff(now, self.hold_t) < self.hold_ms:
                return
            self.hold_ms = 0
            if self.anim is None:
                self.run_q()
                return
        if self.anim is not None:
            try:
                self.hold(next(self.anim))
            except StopIteration:
                self.anim = None
                self.run_q()
            return
        if self.low_due and self.mode == "world" and self.page is None and not self.q:
            self.low_due = False            # (a failed save is tried again at the next reading)
            if self.save():
                self.low_saved = True
                self.q.append(("sfx", "item"))
                self.say(["Battery low! Your game", "was saved automatically."])
                self.run_q()
                return
        k = self.pending
        if k is None:
            self.idle(now)
            return
        self.pending = None
        if self.page is not None:
            if k in ("a", "b"):
                self.page = None            # last_page stays up (no arrow) while HP drains
                self.run_q()
            return
        if self.q:
            return
        getattr(self, "k_" + self.mode)(k)

    def run_q(self):
        """Advance the script until it needs to wait (text, animation, pause) or runs dry."""
        while self.q:
            it = self.q.pop(0)
            k = it[0]
            if k == "say":
                self.page = it[1]
                self.last_page = it[1]
                self.redraw()
                return
            if k == "do":
                it[1](*it[2:])
            elif k == "anim":
                self.anim = it[1]
                try:
                    self.hold(next(self.anim))
                except StopIteration:
                    self.anim = None
                    continue
                return
            elif k == "sfx":
                self.snd.sfx(it[1])
            elif k == "music":
                self.snd.music(it[1])
            elif k == "jingle":
                self.snd.jingle(it[1], it[2] if len(it) > 2 else None)
            elif k == "wait":
                self.hold(it[1])
                return
        self.redraw()

    def hold(self, ms):
        """Keep the current frame up for ms. Deadlines are start+length compared with
        ticks_diff (never ticks_add): correct across the device's tick wrap and in the
        desktop simulator, whose ticks_ms() is unmasked epoch time."""
        self.hold_t = ticks_ms()
        self.hold_ms = 1 if self.fast else (ms or FRAME_MS)

    def say(self, lines):
        """Queue text at the end (use from input handlers, then call run_q)."""
        self.q += self.pg(lines)

    def pg(self, lines):
        return [("say", p) for p in pages(lines)]

    def front(self, items):
        """Insert steps to run next (use from inside a queued "do" step)."""
        self.q[0:0] = items

    def redraw(self):
        self._draw(True)

    def frame(self):
        """Draw the current screen without the text box and show it (animation helper)."""
        self._draw(False)

    def _draw(self, box):
        """Drawing never changes game state, so if it runs out of memory it is safe to drop
        the picture caches, collect, and draw once more instead of crashing the app."""
        for attempt in (0, 1):
            try:
                getattr(self, "d_" + self.mode)()
                if box and self.page is not None:
                    self.g.textbox(self.page)
                self.g.d.swap()
                return
            except MemoryError as e:
                if attempt:
                    raise
                self.free_memory()
                blackbox.error("draw " + self.mode + " (recovered)", e)

    def draw_world(self, ox=0, oy=0, step=0, bang=None, bars=0):
        """One overworld animation frame, with the same out-of-memory retry as _draw: a step is
        where a newly scrolled-in tile or a trainer's sprite is first built. bars: height of the
        battle wipe's stripes."""
        for attempt in (0, 1):
            try:
                self.ow.draw(self.w, ox, oy, step, self.hud_info(), bang)
                for y in range(0, 320 if bars else 0, 40):
                    self.g.rect(0, y, 320, bars, S3)
                self.g.d.swap()
                return
            except MemoryError as e:
                if attempt:
                    raise
                self.free_memory()
                blackbox.error("draw world step (recovered)", e)

    def free_memory(self):
        art.drop_caches()
        self.ow.crops.clear()
        collect()

    # ================================================================ hardware hooks
    def _exists(self, path):
        try:
            return bool(self.vm.storage.exists(path))
        except Exception:
            return False

    def read_battery(self):
        try:
            b = self.vm.battery
            self.batt = (b.percentage or None) if b is not None else None   # 0: no cells, or no reading
        except Exception:
            self.batt = None

    def charging(self):
        try:
            from picoware_southbridge import is_battery_charging
            return bool(is_battery_charging())
        except Exception:               # the simulator, or a Picoware without the call
            return False

    def clock(self):
        try:
            t = self.vm.time
            if t is not None and t.is_set:
                s = t.time
                return s[:s.rfind(":")]
        except Exception:
            pass
        return ""

    def hud_info(self):
        return (self.clock(), self.batt)

    def idle(self, now):
        if self.mode == "title":
            if ticks_diff(now, self.t_idle) > 3500:
                self.t_idle = now
                self.title_i = (self.title_i + 1) % len(art.CREATURES)   # (DEX starts with them)
                self.redraw()

    def backlight(self):
        """The backlight level right now, in the southbridge's own units (0-255). The keyboard's
        brightness keys change it behind Picoware's back, so ask the chip; Picoware's saved
        setting is the fallback (it writes that number to the same register unscaled)."""
        try:
            from picoware_southbridge import read_lcd_backlight
            v = int(read_lcd_backlight())
            if v > 0:
                return v
        except Exception:
            pass
        from picoware.system.settings import Settings
        return int(Settings(self.vm.storage).screen_brightness)

    def set_brightness(self, v):
        """v: the SCREEN option, 100 / 80 / 60 / 40 % of the level the game found. The chip
        rounds what it is given down to a multiple of 16 and never goes under 16, so aim at
        those steps and keep each option at least one step under the one before, down to 16."""
        self.bright = v
        try:
            if self.sys_bright is None:
                self.sys_bright = self.backlight()
            lv = self.sys_bright                    # 100 %: exactly the level found
            if v < 100:
                top = lv // 16 * 16
                lv = max(16, min((lv * v // 100 + 8) // 16 * 16, top - (100 - v) // 20 * 16))
            self.vm.draw.set_brightness(lv)
        except Exception:
            pass

    def stop(self):
        self.snd.stop()
        if self.sys_bright is not None:
            try:
                self.vm.draw.set_brightness(self.sys_bright)
            except Exception:
                pass

    # ================================================================ save / options
    def save(self):
        w = self.w
        w.count("saves")
        try:
            ok = savefile.write(self.vm.storage, w.to_dict())
        except Exception as e:
            blackbox.error("save", e)
            ok = False
        if ok:
            self.has_save = True
        else:
            w.count("saves", -1)
        blackbox.line("saved" if ok else "save FAILED")
        return ok

    def load(self):
        """-> (World or None, True if the backup had to be used)."""
        w, bak = savefile.read(self.vm.storage, blackbox.error)
        blackbox.line("loaded " + ("save.bak" if bak else "save.json") if w else "no save could be loaded")
        return w, bak

    def load_opts(self):
        try:
            if self._exists(OPTS):
                o = self.vm.storage.deserialize(OPTS) or {}
                self.snd.music_on = bool(o.get("music", True))
                self.snd.sfx_on = bool(o.get("sfx", True))
                self.snd.set_volume(int(o.get("vol", 60)))
                b = int(o.get("bright", 100))
                if b != 100:
                    self.set_brightness(b)
        except Exception:
            pass

    def save_opts(self):
        st = self.vm.storage
        try:
            if not st.exists(SAVE_DIR):
                st.mkdir(SAVE_DIR)
            st.serialize({"music": self.snd.music_on, "sfx": self.snd.sfx_on,
                          "vol": self.snd.volume, "bright": self.bright}, OPTS)
        except Exception:
            pass

    # ================================================================ title
    def title_items(self):
        return ("CONTINUE", "NEW GAME") if self.has_save else ("NEW GAME",)

    def d_title(self):
        g = self.g
        g.clear(S0)
        g.rect(0, 22, 320, 54, S3)
        g.rect(0, 26, 320, 2, S1)
        g.rect(0, 70, 320, 2, S1)
        g.center(36, "DUSTBOUND", S0, F_XL)
        g.center(84, "a critter-catching wasteland tale", S2, F_M)
        sp = data.DEX[self.title_i]
        g.portrait(art.creature(sp), 100, 104, 3)
        items = self.title_items()
        sel = self.sel.get("title", 0)
        g.menu(84, 228, 152, items, sel)
        g.text(6, 306, VERSION, S2, F_S)
        g.right(314, 306, "Back: exit", S2, F_S)

    def k_title(self, k):
        items = self.title_items()
        sel = self.sel.get("title", 0)
        if k == "up" or k == "down":
            self.sel["title"] = (sel + (1 if k == "down" else -1)) % len(items)
            self.snd.sfx("blip")
            self.redraw()
        elif k == "a":
            self.snd.sfx("blip")
            if items[sel] == "CONTINUE":
                w, bak = self.load()
                if w is None:
                    self.has_save = False
                    self.sel["title"] = 0
                    self.say(["The save file could", "not be read."])
                    self.run_q()
                    return
                self.w = w
                self.enter_world()
                if bak:
                    self.say(["Your last save was", "damaged, so the one", "before it was loaded."])
                self.say(["Welcome back. You're in", w.map + "."])
            else:
                self.w = World(seed=ticks_ms() & 0xFFFFFF or 1)
                self.enter_world()
                self.say(["The Mojave, years after", "the bombs fell."])
                self.say(["Critters roam the scrub,", "and couriers who befriend", "them run the roads."])
                self.say(["Doc at the clinic in Dry", "Wells is expecting you."])
            self.run_q()
        elif k == "b":
            self.snd.stop()
            self.vm.back()

    def enter_world(self):
        art.drop_portraits()
        self.mode = "world"
        self.low_saved = False
        self.snd.music(self.w.m.get("music", "town"))
        blackbox.mark("map " + self.w.map)

    # ================================================================ overworld
    def d_world(self):
        self.ow.draw(self.w, hud=self.hud_info())

    def k_world(self, k):
        if k in DIRS:
            self.world_events(self.w.press(k))
        elif k == "a":
            self.world_events(self.w.interact(), talk=True)
        elif k in ("start", "b"):
            self.snd.sfx("blip")
            self.open_start()

    def world_events(self, ev, talk=False):
        warped = any(e[0] == "warp" for e in ev)
        spot = None
        if not talk:
            for e in ev:                # a trainer saw you: world.spotted() has already put them
                if e[0] == "trainer":   # beside you. Stand them back where they were until the
                    n = e[1]            # walk-up plays, so the step frame doesn't show them early
                    spot = (n["x"], n["y"])
                    n["x"], n["y"] = n.get("fx", n["x"]), n.get("fy", n["y"])
        for e in ev:
            k = e[0]
            if k == "bump":
                self.snd.sfx("bump")
            elif k == "moved" and not warped:
                dx, dy = DIRS[self.w.face]
                self.q.append(("anim", self.a_step(dx, dy)))
            elif k == "warp":
                self.q.append(("do", self.on_warp))
            elif k == "poison":
                self.q += [("sfx", "poison"), ("anim", self.a_flash())]
            elif k == "trainer":
                n = e[1]
                if talk:
                    self.q.append(("do", self.trainer_talk, n))
                else:
                    self.q += [("anim", self.a_spot(n, spot[0], spot[1])), ("do", self.trainer_talk, n)]
            elif k == "wild":
                self.q.append(("do", self.start_battle, [self.w.make_wild(e[1], e[2])], None))
            elif k == "text":
                self.say(e[1])
            elif k == "sfx":
                self.q.append(("sfx", e[1]))
            elif k == "starter":
                self.q.append(("do", self.open_starter))
            elif k == "heal":
                self.q.append(("do", self.doc_heal, e[1]))
            elif k == "box":
                self.q.append(("sfx", "blip"))
                self.say(["The storage terminal", "flickers to life."])
                self.q.append(("do", self.open_box))
            elif k == "shop":
                self.say(["%s: Welcome!" % e[1]["name"], "Take a look around."])
                self.q.append(("do", self.open_shop, e[1]))
            elif k == "note":
                self.q.append(("do", self.got_note, e[1]))
        self.run_q()

    def evict_tiles(self):
        """A warp just loaded a new map: forget every cached tile picture this map never draws,
        so a tile type costs memory only on the maps that use it (runtime:R11). Two caches hold
        them, both keyed by the tile's map character: art._tile_cache (the 1 KB 32x32 picture)
        and self.ow.crops (the 512-byte left half used at the screen's left edge; the key ""
        is the black edge of a map without a border). This map draws the characters in
        self.w.rows, plus self.w.m.get("border") (None when the map has none) outside them."""
        keep = {self.w.m.get("border") or ""}   # no border: the black edge, crop key ""
        for row in self.w.rows:                 # row by row: no map-sized temporary string
            keep.update(row)
        for cache in (art._tile_cache, self.ow.crops):
            for ch in list(cache):              # (a dict must not change size while it is read)
                if ch not in keep:
                    del cache[ch]

    def on_warp(self):
        self.evict_tiles()
        self.snd.music(self.w.m.get("music", "town"))
        self.snd.sfx("door")
        self.q[0:0] = [("anim", self.a_fade())]
        blackbox.mark("map " + self.w.map)

    def trainer_talk(self, n):
        self.front(self.pg(n.get("before", ["Let's battle!"]))
                   + [("do", self.start_battle, self.w.trainer_team(n), n)])

    def doc_heal(self, n):
        """Any clinic: heal everything you own and wake up here after a blackout. Dry Wells'
        Doc also hands out Field Notes and, after the boss, the starters you didn't pick."""
        w = self.w
        who = n["name"]
        boxed = w.heal_all()                    # party and box (the jingle below is the show)
        w.rest_here()
        items = (self.pg(["%s: Let me patch" % who, "up your critters."])
                 + [("do", w.count, "doc"), ("jingle", "heal"), ("wait", 1300)]
                 + (self.pg(["%s: I saw to the" % who, "ones in your box, too."]) if boxed else [])
                 + self.pg(["%s: Good as new." % who, "Come back any time."]))
        if n["id"] == "doc":
            nid = w.doc_note()                  # one Field Note per visit
            if nid:
                items += self.pg(DOC_SAYS.get(nid, [])) + [("do", self.got_note, nid)] + self.pg(DOC_AFTER.get(nid, []))
            gift = w.doc_gift()                 # after the boss: the starters you didn't pick
            if gift:
                items.append(("do", self.doc_give, gift))
        self.front(items)

    def doc_give(self, sp):
        w = self.w
        if not w.room():
            self.front(self.pg(["Doc: A %s needs a" % sp, "home, but you're full.",
                                "Free a spot in the box."]))
            return
        where = w.add_caught(Mon(sp, 5, w.rnd))
        w.count("gifts")
        self.front(self.pg(["Doc: Since you ran Vex", "off, folks trust you.",
                            "This %s needs a" % sp, "courier. Take it."])
                   + [("jingle", "heal")]
                   + self.pg(["You received %s!" % sp] + (["It went to the box."] if where == "storage" else [])))

    def got_note(self, nid):
        """A person, sign or page hands you a Field Note: show its lesson and, the first time,
        add it to the collection (track S.1)."""
        items = self.pg(notes.lines(self.vm.storage, nid))
        if self.w.find_note(nid):       # kept even if the card misread: the NOTES screen retries
            title = next((n[1] for n in data.NOTES if n[0] == nid), nid)
            items += [("sfx", "item")] + self.pg(["Added to your Field", "Notes: %s." % title])
        self.front(items)

    # ---- animations (generators: each yield shows one frame for N ms)
    def a_step(self, dx, dy):
        self.foot = 3 - self.foot
        self.draw_world(dx * 16, dy * 16, self.foot)
        yield 60

    def a_fade(self):
        self.g.clear(S3)
        self.g.d.swap()
        yield 90

    def a_flash(self):
        self.g.clear(S1)
        self.g.d.swap()
        yield 70

    def a_spot(self, n, tx, ty):
        """The trainer n (still where they stood) shows a '!' and walks up to tile tx, ty."""
        self.snd.sfx("spot")
        try:
            self.draw_world(bang=n)
            yield 700
            while (n["x"], n["y"]) != (tx, ty):
                n["x"] += (tx > n["x"]) - (tx < n["x"])
                n["y"] += (ty > n["y"]) - (ty < n["y"])
                self.draw_world()
                yield 150
        finally:
            n["x"], n["y"] = tx, ty         # whatever happens, the trainer ends up beside you

    def a_wipe(self):
        g = self.g
        for _ in range(2):
            g.clear(S3)
            g.d.swap()
            yield 70
            self.draw_world()
            yield 70
        for i in range(1, 5):
            self.draw_world(bars=i * 10)
            yield 50

