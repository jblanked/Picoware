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
from dbound import data, art, blackbox, savefile, notes, world
from dbound.ui import Gfx, pages, leaves, S0, S1, S2, S3, F_S, F_M, F_B, F_XL
from dbound.scene import Overworld, BattleView
from dbound.world import World, DIRS
from dbound.mon import Mon
from dbound.snd import Sound
from dbound.menus import Menus
from dbound.fight import Fight
from dbound.box import Box
from dbound.converse import Converse, TALK
from dbound.book import Book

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
AUTO_MS = 300000         # autosave: at a map change, this much play after the last save
BATT_MS = 30000          # read the gauge this often (the southbridge refreshes it every 20 s)
VERSION = data.VERSION
PORTRAITS = Book("portraits.txt")
# What Doc says before and after handing over each Field Note (track S.1)
DOC_SAYS = {"exhaustion": ["Heat gets couriers as fast as critters."],
            "bleeding": ["One more thing every courier needs."],
            "snakebite": ["Met a Rattler out there, eh? Listen up."]}
DOC_AFTER = {"snakebite": ["Antidote's for critters. A bitten person needs a doctor, fast."]}


class App(Menus, Fight, Box, Converse):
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
        self.friend = False         # the Grey Coat is on the battle screen (fight.py)
        self.sheet = None           # whose words the page on screen is (tell); None: the small box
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
        self.auto_due = False       # an autosave waits for the next quiet moment on the map
        self.own_save = False       # the save in self.slot belongs to the run being played
        self.auto_at = 0            # play time at the last save
        self.low_due = False        # battery is low: autosave at the next quiet moment on the map
        self.t_idle = ticks_ms()
        self.t_batt = self.t_idle   # its own timer: key presses must not put the reading off
        self.t_tick = self.t_idle   # play time: counted per frame while a game is loaded
        self.title_i = 0
        self.no_pix = set()         # portraits.txt keys it doesn't have (built-in art is used)
        art.PIXELS = self.pixel_rows
        world.mount(vm.storage)     # maps.txt: the maps are read from the card, one at a time
        for b in (world.MAPBOOK, TALK, PORTRAITS):      # their indexes go in while the heap is still in one piece
            b.block(vm.storage, "")
        self.tk = None              # the conversation on screen (converse.py)
        self.tk_title = None
        self.ix = ()                # the list on screen: the dex's messages or a terminal's
        self.ix_id = None
        self.mail = 0               # messages nobody has read (the map's top bar shows it)
        self.bright = 100
        self.sys_bright = None
        self.opts = {}              # options.json as it was read: LINK keeps its own part there
        self.load_opts()
        self.check_save()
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
        if self.auto_due and self.mode == "world" and self.page is None and not self.q:
            self.auto_due = False           # (your own save, and only while no cheat changed the game)
            self.g.rect(0, 0, 320, 30, S3)
            self.g.text(10, 8, "Saving...", S0, F_B)
            self.g.d.swap()
            self.save()
            self.redraw()
            return
        if self.low_due and self.mode == "world" and self.page is None and not self.q:
            self.low_due = False            # (a failed save is tried again at the next reading)
            if not self.w.cheated and self.save():      # (cheats: your own save stays as it is)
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
                self.sheet = it[2] if len(it) > 2 else None
                self.last_page = it[1] if self.sheet is None or self.mode == "talk" else None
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

    def tell(self, head, paras):
        """Speech and story: queue steps that show it on pages of its own, never in the small box
        over the map. head: (what the page is, who, about what or where, look), or an npc; a head
        without the first is a cutscene, with "who" as its title. paras: paragraphs."""
        if type(head) is dict:
            head = ("", head["name"], self.w.map, head["look"])
        return [("say", p, head) for p in leaves(paras, head[1], 8)]

    def story(self, title, *paras):
        return self.tell(("", title, "", ""), paras)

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
                if box and self.page is not None and self.sheet is not None:
                    self.d_sheet(self.sheet, self.page)
                else:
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

    def pixel_rows(self, key):
        """art.PIXELS: hand-drawn rows for key from portraits.txt, or None (built-in art)."""
        if key in self.no_pix:
            return None
        rows = PORTRAITS.block(self.vm.storage, key)
        if rows is None and PORTRAITS.at is not None:   # (an unreadable card is tried again)
            self.no_pix.add(key)
        return rows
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
        return (self.clock(), self.batt, self.mail)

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

    def doze(self, on):
        """May Picoware go to sleep after a while without a key? It turns the WiFi off then, so not
        while LINK is open. (An older Picoware has no such switch.)"""
        try:
            self.vm.low_power_mode_allowed = on
        except Exception:
            pass

    def stop(self):
        self.snd.stop()
        self.doze(True)
        if self.sys_bright is not None:
            try:
                self.vm.draw.set_brightness(self.sys_bright)
            except Exception:
                pass

    # ================================================================ save / options
    def save(self, slot=None):
        """Into the slot of the run being played, or into another one, which is its slot from then on."""
        w = self.w
        slot = self.slot if slot is None else slot
        w.count("saves")
        try:
            d = w.to_dict(w.flags)
            i = savefile.info(d)
            ok = savefile.write(self.vm.storage, d, slot)
        except Exception as e:
            blackbox.error("save", e)
            ok = False
        if ok:
            w.cheated = False
            self.own_save = True
            self.auto_at = w.play_ms
            self.slots[slot] = i
            self.use_slot(slot)
            self.keep_slot()
        else:
            w.count("saves", -1)
        blackbox.line("saved" if ok else "save FAILED")
        return ok

    def auto_save(self):
        """A quiet save at the next still moment on the map (tick): after a clinic, a rest, a boss,
        and on the road once AUTO_MS of play went by. It goes to this run's own slot."""
        if self.own_save and not self.w.cheated and self.opts.get("auto", True):
            self.auto_due = True

    def load(self):
        """-> (World or None, True if the backup had to be used)."""
        w, bak = savefile.read(self.vm.storage, blackbox.error, self.slot)
        blackbox.line("loaded " + (savefile.BAK if bak else savefile.SAVES[self.slot]).split("/")[-1] if w else "no save could be loaded")
        return w, bak

    def load_opts(self):
        try:
            if self._exists(OPTS):
                o = self.vm.storage.deserialize(OPTS) or {}
                self.opts.update(o)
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
            self.opts.update({"music": self.snd.music_on, "sfx": self.snd.sfx_on,
                              "vol": self.snd.volume, "bright": self.bright})
            st.serialize(self.opts, OPTS)
        except Exception:
            pass

    # ================================================================ title
    def check_save(self):
        """What is in the save slots; CONTINUE is for the one played last."""
        self.slots = [None] * 3
        for n in range(3):
            try:
                self.slots[n] = savefile.peek(self.vm.storage, n)
            except Exception:
                pass
        n = self.opts.get("slot")
        self.pick_slot(n if n in (1, 2) else 0)

    def pick_slot(self, n):
        """Slot n, or the first one with a save when n has none that can be read."""
        for i in (n, 0, 1, 2):
            if self.slots[i]:
                n = i
                break
        self.use_slot(n)

    def use_slot(self, n):
        self.slot = n
        i = self.slots[n]
        self.has_save = i is not None
        self.can_ngp = bool(i) and i[5]

    def keep_slot(self):
        if self.opts.get("slot", 0) != self.slot:
            self.opts["slot"] = self.slot
            self.save_opts()

    def title_items(self):
        if self.slots == [None] * 3:
            return ("NEW GAME",)
        return (("CONTINUE",) if self.slots[self.slot] else ()) + (("NEW GAME+",) if self.can_ngp else ()) + ("NEW GAME", "SAVES")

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
        g.menu(84, 228, 152, items, sel, pitch=18 if len(items) > 3 else 0)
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
            it, n = items[sel], self.slot
            if it == "SAVES":
                return self.open_slots("title")
            if it != "CONTINUE":        # a new run gets a slot of its own; with none left you say
                if None not in self.slots:      # which save it may replace
                    return self.open_slots(it)
                n = self.slots.index(None)
            self.begin(it, n)
        elif k == "b":
            self.snd.stop()
            self.vm.back()

    def begin(self, what, slot):
        """CONTINUE the run in a slot, or start a NEW GAME or NEW GAME+ that will be saved there."""
        t = ticks_ms()                  # the first read finds every map in maps.txt: log its cost
        if not data.LEARN:
            world.mount(self.vm.storage)
        if not data.LEARN or world.get_map(data.START[0]) is None:    # the card has no maps: the save is fine,
            blackbox.line("maps.txt can't be read")  # so it is neither loaded nor written off
            self.say(["The maps can't be read.", "Install the game again."])
            return self.run_q()
        blackbox.line("maps read in %d ms" % ticks_diff(ticks_ms(), t))
        w = None
        if what != "NEW GAME":
            w, bak = self.load()
            if w is None:
                self.slots[self.slot] = ()
                self.pick_slot(self.slot)
                self.sel["title"] = 0
                self.say(["The save file could", "not be read."])
                return self.run_q()
        try:
            savefile.settle(self.vm.storage, slot)
        except Exception as e:
            blackbox.error("settle", e)
        self.use_slot(slot)
        self.own_save = True
        if what == "CONTINUE":
            self.w = w
            self.keep_slot()
            self.enter_world()
            if bak:
                self.say(["Your last save was", "damaged, so the one", "before it was loaded."])
            self.say(["Welcome back. You're in", w.map + "."])
            self.again()
        elif w:
            self.w = w.new_game_plus(seed=ticks_ms() & 0xFFFFFF or 1)
            w = None
            blackbox.line("new game+ %d" % self.w.ng)
            self.enter_world()
            self.q += self.story("NEW GAME+", "The tri-state, again. The road remembers you, and it has moved.",
                                 "Critters out there are tougher now.")
            self.q.append(("do", self.do_save))     # (at once, so the run can't be lost)
            self.again()
        else:
            self.w = World(seed=ticks_ms() & 0xFFFFFF or 1)
            self.enter_world()
            self.q += self.story("DUSTBOUND", "Where Ohio, Kentucky and Indiana meet, years after the bombs fell.",
                                 "Critters roam the hills and the dead mills, and couriers who befriend them run the roads.",
                                 "Doc at the clinic in Peebles is expecting you. It's only the one run, you said. Then you'd stop.")
        self.run_q()

    def again(self):
        """A New Game+ that hasn't begun yet: each round has a beginning of its own (the trees @again1 to
        @again5 in talk.txt), and from the sixth on @again6 asks which. Every one of them takes the
        flag "again" away; until then the courier is in Peebles, and Doc is the way to begin."""
        if "again" in self.w.flags:
            self.q.append(("do", self.open_talk, "again%d" % min(self.w.ng, 6), None, None, TALK,
                           ("", "NEW GAME+ %d" % self.w.ng, "", "")))

    def enter_world(self):
        art.drop_portraits()
        self.mode = "world"
        self.low_saved = self.auto_due = False
        self.auto_at = self.w.play_ms
        self.snd.music(self.w.m.get("music", "town"))
        blackbox.mark("map " + self.w.map)
        self.mail = 0
        self.check_mail(False)          # (the top bar shows what waits; no chime for old news)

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
            elif k == "hop" and not warped:     # over a ledge: two cells in one go
                dx, dy = DIRS[e[1]]
                self.q += [("sfx", "throw"), ("anim", self.a_step(dx, dy, 2))]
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
                if len(e) > 2:                  # somebody's words, not a sign or a find
                    self.q += self.tell(e[2], [" ".join(e[1])])
                else:
                    self.say(e[1])
            elif k == "flood":                  # the wash runs: going in is the courier's own choice
                self.q.append(("do", self.ask, ["The water's running", "fast. Turn back?"],
                               self.flood_back, self.flood_in))
            elif k == "gas":
                self.q += [("sfx", "poison"), ("anim", self.a_flash())]
                self.say(["Bad air! Your head", "swims. You back out."])
            elif k == "swept":
                self.q += [("sfx", "poison"), ("anim", self.a_flash())]
                self.say(["The creek comes up and", "drags you back!"])
            elif k == "sfx":
                self.q.append(("sfx", e[1]))
            elif k == "starter":
                self.q.append(("do", self.open_starter))
            elif k == "heal":
                self.q.append(("do", self.doc_heal, e[1]))
            elif k == "rest":
                self.q.append(("do", self.rest_spot))
            elif k == "box":                    # a terminal: its own list, and the critter storage
                self.q.append(("sfx", "blip"))
                self.say(["The terminal flickers", "to life."])
                self.q.append(("do", self.open_term))
            elif k == "shop":
                self.q += self.tell(e[1], ["Welcome! Take a look around."])
                self.q.append(("do", self.open_shop, e[1]))
            elif k == "note":
                self.q.append(("do", self.got_note, e[1]))
            elif k == "tree":                   # (their bark opens the first page of it)
                self.q.append(("do", self.open_talk, e[1], e[2], None, TALK, None, True))
        self.run_q()

    def flood_back(self):
        self.w.count("flood:back")
        self.redraw()

    def flood_in(self):
        if self.yn_b:                           # B is not a yes to the water
            return self.flood_back()
        self.w.swept()
        self.q += [("sfx", "poison"), ("anim", self.a_flash())]
        self.say(["The current knocks you", "flat and drags you back!"])
        self.run_q()

    def travel(self, to):
        """The effect go.<Map>:<x>:<y>:<face>."""
        a = to.replace("_", " ").split(":")
        try:
            self.w.load_map(a[0], int(a[1]), int(a[2]), a[3])
        except ValueError:                      # (the card can't give us the map: stay here)
            self.front(self.pg(world.NO_MAP))
            return
        self.on_warp()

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
        self.contract_here()
        if self.w.play_ms - self.auto_at > AUTO_MS:
            self.auto_save()

    def contract_here(self):
        """A new map, or a fight over a contract is done: the office pays, or whoever it is about stands here (again).
        Their file needs room, so the caches go first."""
        w = self.w
        if w.stats.get("mark:won"):
            self.open_contract()
        elif ("mark:" + w.map) in w.flags:
            self.free_memory()
            w.shadow()

    def trainer_talk(self, n):
        if "drift" in n:                        # a drifter: they size you up now, and you may say no
            return self.w.tail.challenge(self)
        b = n.get("before", () if n.get("wild") else ["Let's battle!"])   # (a critter just fights)
        if isinstance(b, str):                  # a dialogue tree: it can end in a fight or not
            self.front([("do", self.open_talk, b, n, None, TALK, None, True)])
            return
        self.front((self.pg(b) if n.get("wild") else self.tell(n, [" ".join(b)])) + [("do", self.start_battle, self.w.trainer_team(n), n)])

    def doc_heal(self, n):
        """Any clinic: heal everything you own and wake up here after a blackout. Peebles'
        Doc also hands out Field Notes and, after the boss, the starters you didn't pick."""
        w = self.w
        boxed = w.heal_all()                    # party and box (the jingle below is the show)
        w.rest_here()
        items = (self.tell(n, ["Let me patch up your critters."])
                 + [("do", w.count, "doc"), ("jingle", "heal"), ("wait", 1300)]
                 + self.tell(n, (["I saw to the ones in your box, too."] if boxed else [])
                             + ["Good as new. Come back any time."])
                 + [("do", self.auto_save)])
        if n["id"] == "doc":
            nid = w.doc_note()                  # one Field Note per visit
            if nid:
                items += self.tell(n, DOC_SAYS.get(nid, ())) + [("do", self.got_note, nid)] \
                    + self.tell(n, DOC_AFTER.get(nid, ()))
            gift = w.doc_gift()                 # after the boss: the starters you didn't pick
            if gift:
                items.append(("do", self.doc_give, gift, n))
        self.front(items)

    def rest_spot(self):
        """A rest spot on the road (tile "z"): the critters with you are healed."""
        if not self.w.party:
            self.front(self.pg(["A good spot to rest."]))
            return
        self.w.camp()
        self.front(self.pg(["You rest in the shade", "for a while."]) + [("jingle", "heal"), ("wait", 1300)]
                   + self.pg(["Your critters are", "rested and ready."]) + [("do", self.auto_save)])

    def doc_give(self, sp, n):
        w = self.w
        if not w.room():
            self.front(self.tell(n, ["A %s needs a home, but you're full. Free a spot in the box." % sp]))
            return
        where = w.add_caught(Mon(sp, 5, w.rnd))
        w.count("gifts")
        self.front(self.tell(n, ["Since you ran Vex off, folks trust you.",
                                 "This %s needs a courier. Take it." % sp])
                   + [("jingle", "heal")]
                   + self.pg(["You received %s!" % sp] + (["It went to the box."] if where == "storage" else [])))

    def got_note(self, nid):
        """A person, sign or page hands you a Field Note: show its lesson and, the first time,
        add it to the collection (track S.1)."""
        title = next((n[1] for n in data.NOTES if n[0] == nid), nid)
        items = self.tell(("FIELD NOTE", title, "", "note"), [" ".join(notes.lines(self.vm.storage, nid))])
        if self.w.find_note(nid):       # kept even if the card misread: the NOTES screen retries
            items += [("sfx", "item")] + self.pg(["Added to your Field", "Notes: %s." % title])
        if self.mode == "talk":         # (what they said last stays up while you choose)
            items.append(("do", setattr, self, "last_page", self.last_page))
        self.front(items)

    # ---- animations (generators: each yield shows one frame for N ms)
    def a_step(self, dx, dy, far=1):
        """A step's frame, half a cell back. far=2, a hop over a ledge: a cell back first."""
        self.foot = 3 - self.foot
        for k in range(far, 0, -1):
            self.draw_world(dx * 16 * k, dy * 16 * k, self.foot)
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

