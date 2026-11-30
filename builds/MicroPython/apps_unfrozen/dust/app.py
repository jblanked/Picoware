# dust/app.py - Dustline: turn-based isometric wasteland crawl for Picoware.
#
# Controls: Q E Z C = move along the four iso diagonals (screen up-left / up-right / down-left / down-right).
#           Arrow keys = quick actions: Up stim, Left / Right favorite weapons, Down wrist computer.
#           W A S D = menu navigation only (wrist tabs/rows, aim target/part).
from picoware.system.vector import Vector
from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER, BUTTON_OK, BUTTON_ENTER,
    BUTTON_BACK, BUTTON_H, BUTTON_V, BUTTON_Q, BUTTON_W, BUTTON_A, BUTTON_S, BUTTON_D,
    BUTTON_E, BUTTON_Z, BUTTON_C,
    BUTTON_SPACE, BUTTON_PERIOD, BUTTON_N,
)
from dust import data
from dust.world import World
from dust.render import Renderer, rgb, INK, WHITE, RED, YELLOW, GREEN, CYAN

SELECT = (BUTTON_CENTER, BUTTON_OK, BUTTON_ENTER)
F_HINT, F_BODY, F_BIG = 0, 1, 2     # Picoware font sizes 5x8, 7x12, 11x16 (passed per call)
PANEL = rgb(28, 24, 30)
# Q E / Z C sit at the four corners of the key block, matching the four iso tile edges:
# Q = up-left, E = up-right, Z = down-left, C = down-right (one grid step each).
MOVE = {BUTTON_Q: (-1, 0), BUTTON_E: (0, -1), BUTTON_Z: (0, 1), BUTTON_C: (1, 0)}
# wrist-computer palette
PB_BG = rgb(6, 22, 10)
PB = rgb(90, 255, 130)
PB_DIM = rgb(40, 130, 70)
TABS = ("STAT", "INV", "MAP")


def V(x, y):
    return Vector(x, y)


class App:
    def __init__(self, vm):
        self.vm = vm
        self.d = vm.draw
        self.r = Renderer(self.d)
        self.w = None
        self.mode = "title"
        self.tl = []        # aim targets
        self.ti = 0         # target index
        self.pi = 1         # body part index (torso)
        self.tab = 0        # wrist tab
        self.sel = 0        # wrist inventory row
        self.dirty = True

    # ---- text
    def t(self, x, y, s, color=WHITE, size=F_BODY):
        self.d.text(V(x, y), s, color, size)

    def center(self, y, s, color, size):
        f = self.d.get_font(size)
        cw = max(f.width + f.spacing, 5)
        self.t(max(0, (320 - cw * len(s)) // 2), y, s, color, size)

    # ---- HUD
    def bar(self, x, y, wd, val, mx, color, label):
        self.r.rect(x, y, wd, 11, INK)
        self.r.rect(x + 1, y + 1, max(0, (wd - 2) * val // mx), 9, color)
        self.t(x + 3, y + 2, "%s %d" % (label, val), WHITE, F_HINT)

    def hud(self):
        w = self.w
        self.r.rect(0, 0, 320, 24, PANEL)
        self.bar(4, 3, 98, w.hp, w.maxhp, rgb(190, 40, 40), "HP")
        self.bar(106, 3, 98, w.ap, w.maxap, rgb(40, 150, 70), "AP")
        self.t(210, 4, "%dc" % w.caps, YELLOW, F_BODY)
        self.t(262, 4, "+%d" % w.stims, WHITE, F_BODY)
        wn = w.wpn()
        self.t(4, 15, "%s  AP%d  kills %d  turn %d" % (wn[0], wn[2], w.kills, w.turns),
               rgb(150, 150, 160), F_HINT)
        self.r.rect(0, 294, 320, 26, PANEL)
        self.t(4, 296, w.msg[:44], YELLOW, F_BODY)
        if self.mode == "aim":
            hint = "A/D target  W/S part  Enter fire  Back done"
        else:
            hint = "QEZC move  Up stim  L/R weapon  Down wrist  Enter aim"
        self.t(3, 311, hint, rgb(170, 170, 180), F_HINT)

    # ---- screens
    def draw_title(self):
        d = self.d
        d.clear(color=rgb(30, 22, 18))
        self.center(34, "DUSTLINE", rgb(240, 170, 60), F_BIG)
        self.center(56, "isometric wasteland crawl", rgb(190, 150, 100), F_BODY)
        sp = data.ATTR
        self.center(80, "  ".join("%s %d" % (k, sp[k]) for k in data.ATTR_ORDER), WHITE, F_HINT)
        lines = ("Q E Z C      walk (iso diagonals)",
                 "Up arrow     stim",
                 "Left / Right favorite weapons",
                 "Down arrow   wrist computer",
                 "Enter or V   aimed shot",
                 "Space        wait a turn",
                 "Walk into an enemy to punch it")
        for i, s in enumerate(lines):
            self.center(108 + i * 15, s, rgb(210, 200, 180), F_BODY)
        opts = ("Enter: new game",) if self.w is None or self.w.state != "play" else ("Enter: continue", "N: new game")
        for i, s in enumerate(opts):
            self.center(236 + i * 18, s, GREEN, F_BODY)
        self.center(296, "Back: exit app", rgb(130, 120, 110), F_HINT)
        d.swap()

    def draw_world(self):
        at = None
        if self.mode == "aim" and self.tl:
            at = self.tl[self.ti]
        self.r.frame(self.w, at)
        self.hud()
        if self.mode == "aim" and self.tl:
            self.aim_panel(at)
        elif self.w.state != "play":
            self.end_banner()
        self.d.swap()

    def aim_panel(self, e):
        w = self.w
        wn = w.wpn()
        x, y = 4, 190
        self.r.rect(x, y, 150, 100, PANEL)
        self.t(x + 4, y + 3, "%s %d/%d" % (e.name, e.hp, e.maxhp), WHITE, F_BODY)
        for i, p in enumerate(data.PARTS):
            sel = i == self.pi
            c = CYAN if sel else rgb(160, 160, 170)
            self.t(x + 4, y + 22 + i * 18, "%s%-6s %d%%" % (">" if sel else " ", p[0], w.hit_chance(e, i)), c, F_BIG)
        self.t(x + 4, y + 80, "%s: %d AP (have %d)" % (wn[0][:13], wn[2], w.ap),
               YELLOW if w.ap >= wn[2] else RED, F_HINT)

    def end_banner(self):
        w = self.w
        self.r.rect(30, 120, 260, 80, PANEL)
        if w.state == "won":
            self.center(130, "YOU MADE IT", GREEN, F_BIG)
            self.center(154, "%d caps  %d kills  %d turns" % (w.caps, w.kills, w.turns), WHITE, F_BODY)
        else:
            self.center(130, "YOU DIED", RED, F_BIG)
            self.center(154, "%d caps  %d kills" % (w.caps, w.kills), WHITE, F_BODY)
        self.center(176, "Enter: title", YELLOW, F_BODY)

    # ---- wrist computer
    def inv_rows(self):
        w = self.w
        rows = [("w", k) for k in data.WEAPON_ORDER if k in w.owned]
        rows.append(("s", None))
        return rows

    def draw_wrist(self):
        w = self.w
        rr = self.r
        self.d.clear(color=PB_BG)
        rr.rect(0, 0, 320, 22, PB_DIM)
        for i, name in enumerate(TABS):
            x = 8 + i * 70
            on = i == self.tab
            if on:
                rr.rect(x - 4, 2, 62, 20, PB_BG)
            self.t(x, 4, name, PB if on else PB_BG, F_BIG)
        self.t(238, 7, "%dc" % w.caps, PB_BG, F_BODY)
        if self.tab == 0:
            self.wrist_stat()
        elif self.tab == 1:
            self.wrist_inv()
        else:
            self.wrist_map()
        rr.rect(0, 308, 320, 12, PB_DIM)
        hint = ("A/D tab   Down/Back close" if self.tab != 1 else
                "W/S pick  Enter use  L/R set favorite  Down close")
        self.t(3, 310, hint, PB_BG, F_HINT)
        self.d.swap()

    def wrist_stat(self):
        w = self.w
        sp = data.ATTR
        names = (("STR", "Strength"), ("END", "Endurance"), ("AGI", "Agility"), ("PER", "Perception"),
                 ("INT", "Intelligence"), ("CHA", "Charisma"), ("LCK", "Luck"))
        for i, (k, n) in enumerate(names):
            y = 34 + i * 18
            self.t(12, y, n, PB, F_BODY)
            self.t(150, y, str(sp[k]), PB, F_BODY)
            self.r.rect(172, y + 2, sp[k] * 12, 8, PB_DIM)
        self.t(12, 168, "HP %d/%d   AP %d/%d" % (w.hp, w.maxhp, w.ap, w.maxap), PB, F_BODY)
        self.t(12, 186, "Small Guns %d   Unarmed %d" % (data.SKILL_SMALL_GUNS, data.SKILL_UNARMED), PB, F_BODY)
        self.t(12, 204, "Kills %d   Turns %d" % (w.kills, w.turns), PB, F_BODY)
        self.t(12, 232, "Fire: %s" % w.wpn()[0], PB, F_BODY)

    def wrist_inv(self):
        w = self.w
        rows = self.inv_rows()
        self.sel = min(self.sel, len(rows) - 1)
        self.t(12, 30, "WEAPONS", PB_DIM, F_HINT)
        y = 44
        for i, (kind, key) in enumerate(rows):
            on = i == self.sel
            if on:
                self.r.rect(6, y - 2, 308, 20, PB_DIM)
            c = PB_BG if on else PB
            if kind == "w":
                nm, dmg, ap, rng, _ = data.WEAPONS[key]
                tag = ("*" if key == w.equipped else " ") + ("L" if w.fav["L"] == key else "-") + ("R" if w.fav["R"] == key else "-")
                self.t(10, y, "%s %s" % (tag, nm), c, F_BODY)
                self.t(196, y + 2, "dmg%d ap%d rng%d" % (dmg, ap, rng), c, F_HINT)
            else:
                self.t(10, y, "   Stim x%d" % w.stims, c, F_BODY)
                self.t(196, y + 2, "+%d HP" % data.STIM_HEAL, c, F_HINT)
            y += 22
        self.t(12, 250, "* in hand   L / R = arrow-key favorite", PB_DIM, F_HINT)
        self.t(12, 262, w.msg[:46], PB, F_BODY)

    def wrist_map(self):
        w = self.w
        cs = 12
        ox, oy = (320 - w.w * cs) // 2, 28
        self.r.rect(ox - 2, oy - 2, w.w * cs + 3, w.h * cs + 3, PB_DIM)     # frame: whole map
        self.r.rect(ox - 1, oy - 1, w.w * cs + 1, w.h * cs + 1, PB_BG)      # unexplored = dark
        for y in range(w.h):
            for x in range(w.w):
                if (x, y) in w.seen:
                    ch = w.ter[y][x]
                    c = {"#": rgb(70, 160, 90), "b": rgb(70, 160, 90), "~": rgb(30, 90, 150), "h": rgb(60, 120, 70),
                         "=": rgb(40, 90, 50), "+": rgb(50, 130, 70), "X": YELLOW}.get(ch, PB_DIM)
                    self.r.rect(ox + x * cs, oy + y * cs, cs - 1, cs - 1, c)
        for pos, it in w.items.items():
            if pos in w.seen:
                self.r.rect(ox + pos[0] * cs + 3, oy + pos[1] * cs + 3, cs - 7, cs - 7, YELLOW if it == "c" else WHITE)
        for e in w.ents:
            if e.alive and (e.x, e.y) in w.seen:
                self.r.rect(ox + e.x * cs + 2, oy + e.y * cs + 2, cs - 5, cs - 5, RED)
        self.r.rect(ox + w.px * cs + 1, oy + w.py * cs + 1, cs - 3, cs - 3, CYAN)
        if w.exit and w.exit in w.seen:
            self.t(ox + w.exit[0] * cs - 28, oy + w.exit[1] * cs + 2, "GATE", YELLOW, F_HINT)
        self.t(ox, oy + w.h * cs + 6, "you", CYAN, F_HINT)
        self.t(ox + 40, oy + w.h * cs + 6, "foe", RED, F_HINT)
        self.t(ox + 80, oy + w.h * cs + 6, "loot", YELLOW, F_HINT)

    def redraw(self):
        if self.mode == "title":
            self.draw_title()
        elif self.mode == "wrist":
            self.draw_wrist()
        else:
            self.draw_world()
        self.dirty = False

    # ---- input
    def tick(self):
        b = self.vm.button
        if b == -1:
            if self.dirty:
                self.redraw()
            return
        self.vm.input_manager.reset()
        getattr(self, "key_" + self.mode)(b)
        self.redraw()

    def new_game(self):
        self.w = World(seed=(self.w.seed + 7919) if self.w else 12345)
        self.mode = "play"

    def key_title(self, b):
        if b == BUTTON_BACK:
            self.vm.back()
        elif b == BUTTON_N or (b in SELECT and (self.w is None or self.w.state != "play")):
            self.new_game()
        elif b in SELECT:
            self.mode = "play"

    def key_play(self, b):
        w = self.w
        if w.state != "play":
            if b in SELECT or b == BUTTON_BACK:
                self.mode = "title"
            return
        if b in MOVE:
            w.step(*MOVE[b])
        elif b == BUTTON_UP or b == BUTTON_H:
            w.use_stim()
        elif b == BUTTON_LEFT:
            w.quick("L")
        elif b == BUTTON_RIGHT:
            w.quick("R")
        elif b == BUTTON_DOWN:
            self.tab, self.sel = 0, 0
            self.mode = "wrist"
        elif b in (BUTTON_SPACE, BUTTON_PERIOD):
            w.wait()
        elif b == BUTTON_V or b in SELECT:
            self.tl = w.aim_targets()
            if self.tl:
                self.ti, self.pi = 0, 1
                self.mode = "aim"
                w.msg = "AIM"
            else:
                w.msg = "No target in range."
        elif b == BUTTON_BACK:
            self.mode = "title"

    def key_wrist(self, b):
        w = self.w
        if b in (BUTTON_DOWN, BUTTON_BACK):
            self.mode = "play"
            w.msg = ""
        elif b == BUTTON_D:
            self.tab = (self.tab + 1) % len(TABS)
        elif b == BUTTON_A:
            self.tab = (self.tab - 1) % len(TABS)
        elif self.tab == 1:
            rows = self.inv_rows()
            if b == BUTTON_W:
                self.sel = (self.sel - 1) % len(rows)
            elif b == BUTTON_S:
                self.sel = (self.sel + 1) % len(rows)
            elif b in SELECT:
                kind, key = rows[self.sel]
                if kind == "w":
                    w.equip(key)
                else:
                    w.use_stim()
            elif b in (BUTTON_LEFT, BUTTON_RIGHT):
                kind, key = rows[self.sel]
                if kind == "w":
                    w.set_fav("L" if b == BUTTON_LEFT else "R", key)

    def key_aim(self, b):
        w = self.w
        n = len(self.tl)
        if b == BUTTON_A:
            self.ti = (self.ti - 1) % n
        elif b == BUTTON_D:
            self.ti = (self.ti + 1) % n
        elif b == BUTTON_W:
            self.pi = (self.pi - 1) % len(data.PARTS)
        elif b == BUTTON_S:
            self.pi = (self.pi + 1) % len(data.PARTS)
        elif b in SELECT:
            w.fire(self.tl[self.ti], self.pi)
            self.tl = w.aim_targets()
            if not self.tl:
                self.leave_aim()
            else:
                self.ti = min(self.ti, len(self.tl) - 1)
        elif b in (BUTTON_BACK, BUTTON_V):
            self.leave_aim()

    def leave_aim(self):
        self.mode = "play"
        self.w.end_aim()
