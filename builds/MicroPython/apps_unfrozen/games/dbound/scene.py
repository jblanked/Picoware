# dbound/scene.py - draws the overworld (scrolling tile map, characters, HUD) and the battle screen.
#
# Overworld: 10x9 view of 32px tiles under a 32px HUD; the player stays at view tile (4,4) and
# the map scrolls under them in half-tile steps. Tiles are native RGB332 blits. The PicoCalc
# blit (picocalc_lcd_blit) clips the right/bottom edges itself but takes unsigned x/y, so a
# tile hanging off the LEFT edge is drawn from a pre-cropped right half instead.
from dbound import art, data
from dbound.ui import S0, S1, S2, S3, HP_R, F_S, F_M, F_B, ADV, TEXT_Y

TOP = 32                        # HUD height
PX, PY = 128, TOP + 128         # the player's fixed screen position (view tile 4, 4)
LIFT = 8                        # characters stand 4 GB-pixels up their tile (Game Boy look)
STATUS = {"poison": "PSN", "stun": "STN", "sleep": "SLP", "burn": "BRN"}


class Overworld:
    def __init__(self, g):
        self.g = g
        self.crops = {}
        self.black = art.solid(3)

    def _half(self, key, buf):
        b = self.crops.get(key)
        if b is None:
            b = bytearray(512)
            for r in range(32):
                b[r * 16:r * 16 + 16] = buf[r * 32 + 16:r * 32 + 32]
            self.crops[key] = b
        return b

    def runs(self, rs, X, Y):
        """A 16x16 sprite (packed rectangles, art._rects) at 2x, clipped to the map area."""
        if 0 <= X <= 288 and TOP <= Y <= 288:
            self.g.rects(rs, X, Y, 2)
            return
        if X <= -32 or X >= 320 or Y <= TOP - 32 or Y >= 320:
            return
        fr, P = self.g.fr, art.P565
        for i in range(0, len(rs), 5):
            y = Y + rs[i + 1] * 2
            h = rs[i + 3] * 2
            if y < TOP:
                h -= TOP - y
                y = TOP
            if y + h > 320:
                h = 320 - y
            if h <= 0:
                continue
            x = X + rs[i] * 2
            w = rs[i + 2] * 2
            if x < 0:
                w += x
                x = 0
            if x + w > 320:
                w = 320 - x
            if w > 0:
                fr(x, y, w, h, P[rs[i + 4]])

    def draw(self, w, ox=0, oy=0, step=0, hud=None, bang=None):
        """ox/oy: scroll offset in px (+-16 mid-step). bang: npc with a '!' over its head. Someone
        whose "mark" condition holds has a speech bubble there: they have something to say."""
        g = self.g
        blit = g.blit
        cx, cy = w.px, w.py
        rows, W, H = w.rows, w.w, w.h
        border = w.m.get("border")
        for ty in range(cy - 5, cy + 6):
            Y = TOP + (ty - cy + 4) * 32 + oy
            if Y <= 0 or Y >= 320:
                continue
            row = rows[ty] if 0 <= ty < H else None
            for tx in range(cx - 5, cx + 7):    # one more on the right: a step left shows it
                X = (tx - cx + 4) * 32 + ox
                if X <= -32 or X >= 320:
                    continue
                ch = row[tx] if (row is not None and 0 <= tx < W) else border
                if ch is None:
                    key, buf = "", self.black
                else:
                    key, buf = ch, art.tile(ch)
                if X < 0:
                    blit(0, Y, 16, 32, self._half(key, buf))
                else:
                    blit(X, Y, 32, 32, buf)
        for (ix, iy) in w.m["items"]:
            if w.item_at(ix, iy):
                self.runs(art.item_runs(), (ix - cx + 4) * 32 + ox, TOP + (iy - cy + 4) * 32 + oy)
        for n in w.npcs:
            X = (n["x"] - cx + 4) * 32 + ox
            Y = TOP + (n["y"] - cy + 4) * 32 + oy - LIFT
            self.runs(art.sprite_runs(n["look"], n["face"]), X, Y)
            if n is bang and Y > TOP + 16:
                g.rect(X + 6, Y - 22, 20, 22, S3)
                g.rect(X + 8, Y - 20, 16, 18, S0)
                g.rect(X + 14, Y - 18, 4, 9, S3)
                g.rect(X + 14, Y - 7, 4, 3, S3)
            elif "mark" in n and 0 <= X <= 288 and Y > TOP + 14 and w.allows(n["mark"]):
                g.rect(X + 9, Y - 13, 14, 10, S3)       # something to say: a small speech bubble
                g.rect(X + 11, Y - 11, 10, 6, S0)
                g.rect(X + 13, Y - 3, 4, 2, S3)
                g.rect(X + 12, Y - 9, 2, 2, S3)
                g.rect(X + 15, Y - 9, 2, 2, S3)
                g.rect(X + 18, Y - 9, 2, 2, S3)
        self.runs(art.sprite_runs("player", w.face, step), PX, PY - LIFT)
        self.hud(w, hud)
        if "indoor" not in w.m:         # the time of day: the sun's way over the sky, or the moon
            h = w.hour()
            g.rect(294, TOP + 6, 20, 14, S3)
            g.rect(296, TOP + 8, 16, 10, S2 if h == 3 else S0)
            g.rect((297, 301, 306, 301)[h], TOP + (13, 9, 13, 10)[h], 5, 5, S0 if h == 3 else S2)
            if h == 3:
                g.rect(303, TOP + 10, 3, 3, S2)
        wat = w.water()
        if wat is not None:             # open desert: what is left of your water, as a gauge
            g.rect(6, TOP + 6, 68, 14, S3)
            g.rect(8, TOP + 8, 64, 10, S0)
            if wat:
                g.rect(9, TOP + 9, 62 * wat // 100, 8, S2 if wat > 25 else HP_R)

    def hud(self, w, info):
        """Top bar: map name | real-time clock (if set) | battery (southbridge) | unread
        messages on the dex | caps."""
        g = self.g
        g.rect(0, 0, 320, TOP, S3)
        g.rect(0, TOP - 2, 320, 2, S2)
        g.text(10, 8, w.map, S0, F_B)
        clock, batt, mail = info if info else ("", None, 0)
        if mail:
            g.right(228, 18, "MSG %d" % mail, S1, F_M)
        if clock:
            g.right(246, 3, clock, S1, F_M)
        if batt is not None:
            g.rect(252, 4, 28, 12, S1)
            g.rect(254, 6, 24, 8, S3)
            g.rect(280, 7, 3, 6, S1)
            fill = max(1, 24 * batt // 100) if batt > 0 else 0
            g.rect(254, 6, fill, 8, HP_R if batt <= 15 else S1)
            g.right(316, 5, "%d%%" % batt, S1, F_S)
        g.right(316, 18, "%d caps" % w.caps, S0, F_M)


class BattleView:
    """Gen-1 layout: foe box top-left + portrait top-right, your critter bottom-left + box
    bottom-right, 96px text box below. Portraits are 120px (3x), drawn as native fills."""

    def __init__(self, g):
        self.g = g

    def portrait(self, sp, back, x, y, sink=0):
        self.g.portrait(art.creature(sp, back), x, y, 3, max(0, sink))

    def lv(self, m):
        return STATUS.get(m.status) or ":L%d" % m.level

    def big(self, rs, X, Y):
        """An overworld sprite at 4x (64px): trainers / you before critters are sent out."""
        self.g.rects(rs, X, Y, 4)

    def draw(self, f):
        g = self.g
        g.clear(S0)
        e, p = f.dmon[1], f.dmon[0]
        if e is None and f.bt is not None and f.bt.trainer:
            self.big(art.sprite_runs(f.bt.trainer["look"], "down"), 216, 32)
        if p is None:
            self.big(art.sprite_runs("player", "up"), 44, 132)
        if e is not None and not f.hide[1]:
            self.portrait(e.species, False, 188, 8, f.sink[1])
            g.text(16, 12, e.species, S3, F_B)
            g.text(56, 32, self.lv(e), S3, F_M)
            g.text(16, 49, "HP:", S3, F_S)
            g.hpbar(40, 48, 128, f.disp[1], f.dmax[1])
            g.rect(10, 38, 2, 26, S3)
            g.rect(10, 62, 166, 2, S3)
            g.rect(172, 58, 4, 6, S3)
        if f.snared:                    # a closed snare sitting where the critter was
            g.rect(236, 70, 40, 34, S3)
            g.rect(240, 74, 32, 26, S1)
            g.rect(240, 86, 32, 4, S3)
            g.rect(252, 82, 8, 12, S0)
            g.rect(236, 104, 40, 4, S2)
        if p is not None and not f.hide[0]:
            self.portrait(p.species, True, 16, 100, f.sink[0])
            g.text(164, 132, p.species, S3, F_B)
            g.text(236, 152, self.lv(p), S3, F_M)
            g.text(164, 171, "HP:", S3, F_S)
            g.hpbar(188, 170, 120, f.disp[0], f.dmax[0])
            g.right(308, 184, "%d/%3d" % (f.disp[0], f.dmax[0]), S3, F_B)
            g.rect(310, 160, 2, 46, S3)
            g.rect(152, 204, 160, 2, S3)
            g.rect(152, 200, 4, 6, S3)
        if f.friend:                    # the Grey Coat, beside your critter
            self.big(art.sprite_runs("grey", "up"), 104, 104)

    def menu(self, m, sel):
        g = self.g
        g.box(0, TEXT_Y, 156, 96)
        g.text(16, TEXT_Y + 26, "Orders for", S3, F_M)
        g.text(16, TEXT_Y + 48, m.species + "?", S3, F_M)
        g.box(148, TEXT_Y, 172, 96)
        for i, s in enumerate(("FIGHT", "CRIT", "BAG", "RUN")):
            x = 180 if i % 2 == 0 else 260
            y = TEXT_Y + 26 + (i // 2) * 34
            if i == sel:
                g.cursor(x - 14, y + 2)
            g.text(x, y, s, S3, F_B)

    def moves(self, m, sel, aim=None):
        """The FIGHT menu. aim: None (no aiming), else the part LEFT/RIGHT picked (0 = body)."""
        g = self.g
        g.box(0, TEXT_Y, 104, 96)
        g.box(100, TEXT_Y, 220, 96)
        for i in range(4):
            y = TEXT_Y + 12 + i * 20
            if i < len(m.moves):
                if i == sel:
                    g.cursor(112, y + 2)
                g.text(124, y, m.moves[i], S3, F_B)
            else:
                g.text(124, y, "-", S3, F_B)
        if sel < len(m.moves):
            mv = data.MOVES[m.moves[sel]]
            g.text(14, TEXT_Y + 14, "TYPE/", S3, F_M)
            g.text(22, TEXT_Y + 32, mv[0], S3, F_M)
            g.text(14, TEXT_Y + 54, "AP -2" if aim else "AP", S3, F_M)
            g.right(92, TEXT_Y + 72, "%d/%d" % (m.pp[sel], mv[3]), S3, F_M)
            if aim is not None:         # right of the longest name (11 x 12 px from x=124)
                g.right(308, TEXT_Y + 14 + sel * 20, ("<AIM>", "<HEAD>", "<LEGS>", "<ARMS>")[aim], S2, F_M)
