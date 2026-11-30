# dust/render.py - 2.5D isometric renderer (2:1 diamonds + extruded height).
# Painter's algorithm: cells are drawn back-to-front by (x+y); entities are drawn
# with the cell they stand on, so taller blocks in front correctly cover them.
from picoware.system.vector import Vector
from dust import data

TW = 32          # tile width  (diamond)
TH = 16          # tile height (diamond)
HU = 10          # pixels per height level
TOP, BOT = 24, 292   # map viewport (HUD above/below)
SW = 320


def rgb(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def shade(c, f):
    return rgb(c[0] * f // 100, c[1] * f // 100, c[2] * f // 100)


BASE = {
    ".": (214, 184, 120), ":": (172, 158, 130), "=": (88, 90, 98), "+": (200, 152, 96),
    "~": (50, 98, 168), "#": (156, 104, 72), "b": (136, 136, 124), "h": (150, 106, 52),
    "T": (214, 184, 120), "X": (60, 210, 100),
}
SKY = rgb(120, 168, 196)
INK = rgb(24, 20, 20)
WHITE = 0xFFFF
RED = 0xF800
YELLOW = 0xFFE0
GREEN = rgb(60, 200, 80)
CYAN = rgb(80, 200, 240)

# precomputed (top_a, top_b, left, right) per tile char
PAL = {}
for _k, _c in BASE.items():
    PAL[_k] = (shade(_c, 100), shade(_c, 94), shade(_c, 74), shade(_c, 54))


def _clip_edge(pts, axis, lim, keep_ge):
    """Sutherland-Hodgman against one axis-aligned edge (axis 0 = x, 1 = y)."""
    out = []
    n = len(pts)
    for i in range(n):
        a, b = pts[i], pts[(i + 1) % n]
        ina = (a[axis] >= lim) if keep_ge else (a[axis] <= lim)
        inb = (b[axis] >= lim) if keep_ge else (b[axis] <= lim)
        if ina:
            out.append(a)
        if ina != inb:
            t = (lim - a[axis]) / (b[axis] - a[axis])
            if axis == 0:
                out.append((lim, int(a[1] + (b[1] - a[1]) * t)))
            else:
                out.append((int(a[0] + (b[0] - a[0]) * t), lim))
    return out


class Renderer:
    """The native polygon/rect fill misbehaves for shapes that leave the screen
    (a negative x paints a stray full-width band), so everything is clipped to
    0..SW-1 / 0..SW-1 here before it reaches the driver."""

    def __init__(self, draw):
        self.d = draw
        if hasattr(draw, "_fill_polygon"):
            self._poly = draw._fill_polygon
            self._line = draw._line
            self._circ = draw._fill_circle
            self._rect = draw._fill_rectangle
        else:  # public-API fallback (slower: allocates Vectors)
            V = Vector
            self._poly = lambda pts, c: draw.fill_polygon([V(x, y) for x, y in pts], c)
            self._line = lambda a, b, c, e, col: draw.line_custom(V(a, b), V(c, e), col)
            self._circ = lambda x, y, r, c: draw.fill_circle(V(x, y), r, c)
            self._rect = lambda x, y, w, h, c: draw.fill_rectangle(V(x, y), V(w, h), c)

    def poly(self, pts, c):
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        if min(xs) < 0 or max(xs) >= SW or min(ys) < 0 or max(ys) >= SW:
            if max(xs) < 0 or min(xs) >= SW or max(ys) < 0 or min(ys) >= SW:
                return
            pts = _clip_edge(pts, 0, 0, True)
            if pts:
                pts = _clip_edge(pts, 0, SW - 1, False)
            if pts:
                pts = _clip_edge(pts, 1, 0, True)
            if pts:
                pts = _clip_edge(pts, 1, SW - 1, False)
            if len(pts) < 3:
                return
        self._poly(tuple(pts), c)

    def rect(self, x, y, w, h, c):
        x2, y2 = min(x + w, SW), min(y + h, SW)
        x, y = max(x, 0), max(y, 0)
        if x2 > x and y2 > y:
            self._rect(x, y, x2 - x, y2 - y, c)

    def circ(self, x, y, r, c):
        if r <= x < SW - r and r <= y < SW - r:
            self._circ(x, y, r, c)

    def line(self, x1, y1, x2, y2, c):
        if 0 <= x1 < SW and 0 <= x2 < SW and 0 <= y1 < SW and 0 <= y2 < SW:
            self._line(x1, y1, x2, y2, c)

    # ---- projection
    @staticmethod
    def project(x, y, ox, oy):
        return ox + (x - y) * (TW // 2), oy + (x + y) * (TH // 2)

    def origin(self, w):
        """Pixel origin so the player's cell centre sits mid-viewport."""
        ox = SW // 2 - (w.px - w.py) * (TW // 2)
        oy = (TOP + BOT) // 2 - (w.px + w.py) * (TH // 2)
        return ox, oy

    # ---- cell
    def cell(self, w, x, y, ox, oy, aim_t):
        ch = w.ter[y][x]
        h = data.TILES[ch][1]
        cx, cy = self.project(x, y, ox, oy)
        cy -= h * HU
        if cx < -TW or cx > SW + TW or cy < TOP - TH - 8 or cy > BOT + TH + h * HU:
            return
        pal = PAL[ch]
        top = pal[(x + y) & 1]
        hw, hh = TW // 2, TH // 2
        if h:
            ph = h * HU
            self.poly(((cx - hw, cy), (cx, cy + hh), (cx, cy + hh + ph), (cx - hw, cy + ph)), pal[2])
            self.poly(((cx, cy + hh), (cx + hw, cy), (cx + hw, cy + ph), (cx, cy + hh + ph)), pal[3])
        self.poly(((cx, cy - hh), (cx + hw, cy), (cx, cy + hh), (cx - hw, cy)), top)
        if ch == "~":   # glint
            self.line(cx - 6, cy - 1, cx + 2, cy - 1, shade(BASE["~"], 140))
        elif ch == "T":
            self.cactus(cx, cy)
        elif ch == "X":
            self.line(cx, cy - hh, cx, cy - 22, GREEN)
            self.poly(((cx, cy - 22), (cx + 9, cy - 19), (cx, cy - 16)), GREEN)
        elif ch == "b" and (x + y) & 1:
            self.rect(cx - 3, cy - 1, 6, 3, INK)   # window slit on the roof edge
        it = w.items.get((x, y))
        if it == "c":
            self.circ(cx, cy - 3, 4, YELLOW)
            self.circ(cx, cy - 3, 2, shade((255, 200, 0), 80))
        elif it == "s":
            self.rect(cx - 4, cy - 8, 9, 8, WHITE)
            self.rect(cx - 1, cy - 7, 3, 6, RED)
            self.rect(cx - 3, cy - 5, 7, 2, RED)
        if aim_t is not None and aim_t.x == x and aim_t.y == y:
            self.reticle(cx, cy)
        e = w.ent_at(x, y)
        if e:
            self.enemy(e, cx, cy)
        if x == w.px and y == w.py:
            self.player(cx, cy)

    def cactus(self, cx, cy):
        g = rgb(40, 130, 60)
        self.rect(cx - 2, cy - 16, 4, 16, g)
        self.rect(cx - 7, cy - 11, 5, 3, g)
        self.rect(cx - 7, cy - 15, 3, 5, g)
        self.rect(cx + 2, cy - 9, 5, 3, g)
        self.rect(cx + 5, cy - 13, 3, 5, g)

    def shadow(self, cx, cy):
        self.poly(((cx, cy - 3), (cx + 8, cy), (cx, cy + 3), (cx - 8, cy)), rgb(110, 90, 60))

    def player(self, cx, cy):
        self.shadow(cx, cy)
        self.rect(cx - 4, cy - 13, 8, 11, rgb(40, 90, 200))
        self.rect(cx - 4, cy - 3, 3, 3, INK)
        self.rect(cx + 1, cy - 3, 3, 3, INK)
        self.circ(cx, cy - 17, 4, rgb(240, 200, 160))
        self.rect(cx - 4, cy - 21, 8, 3, rgb(120, 70, 30))      # hat

    def enemy(self, e, cx, cy):
        self.shadow(cx, cy)
        if e.kind == "r":       # radscorpion: low wide body + tail
            c = rgb(210, 90, 40)
            self.poly(((cx - 9, cy - 3), (cx - 4, cy - 9), (cx + 6, cy - 9), (cx + 10, cy - 3), (cx, cy + 1)), c)
            self.line(cx + 8, cy - 8, cx + 10, cy - 16, c)
            self.line(cx + 10, cy - 16, cx + 4, cy - 19, c)
            self.circ(cx + 4, cy - 19, 2, RED)
            self.rect(cx - 8, cy - 4, 2, 5, INK)
            self.rect(cx + 5, cy - 4, 2, 5, INK)
        else:                   # raider
            self.rect(cx - 4, cy - 13, 8, 11, rgb(150, 40, 40))
            self.rect(cx - 4, cy - 3, 3, 3, INK)
            self.rect(cx + 1, cy - 3, 3, 3, INK)
            self.circ(cx, cy - 17, 4, rgb(220, 170, 130))
            self.rect(cx - 4, cy - 21, 8, 2, INK)
            self.rect(cx + 4, cy - 11, 6, 2, INK)               # gun
        if e.crip:
            self.line(cx - 6, cy + 3, cx + 6, cy + 3, YELLOW)
        bw = 14
        self.rect(cx - bw // 2, cy - 27, bw, 3, INK)
        self.rect(cx - bw // 2, cy - 27, max(1, bw * e.hp // e.maxhp), 3, RED)

    def reticle(self, cx, cy):
        hw, hh = TW // 2 + 2, TH // 2 + 1
        p = ((cx, cy - hh), (cx + hw, cy), (cx, cy + hh), (cx - hw, cy))
        for i in range(4):
            a, b = p[i], p[(i + 1) % 4]
            self.line(a[0], a[1], b[0], b[1], CYAN)

    # ---- frame
    def frame(self, w, aim_t=None):
        d = self.d
        d.clear(color=SKY)
        ox, oy = self.origin(w)
        for s in range(w.w + w.h - 1):
            for x in range(max(0, s - w.h + 1), min(w.w - 1, s) + 1):
                self.cell(w, x, s - x, ox, oy, aim_t)
