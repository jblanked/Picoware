# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Honey Badger Universe LLC
# TesseraGrid for Picoware; independently adapted from TesseraGrid Pico's
# engine.h and tessera.c (MIT). Full license appended below.
"""Interactive, offline 64 x 64 cellular automata laboratory."""
VERSION = "0.1.2"
N = 64
MASK = (1 << N) - 1
RULES = ("Life", "HighLife", "Seeds")
INTERVALS = (1200, 800, 500, 320, 200, 120, 70, 40)


class Grid:
    """Two fixed banks of 64 row bitboards; no framebuffer allocation."""
    def __init__(self):
        self.rows = [0] * N
        self.next = [0] * N
        self.generation = 0
        self.population = 0
        self.rule = 0
        self.wrap = True

    def get(self, x, y):
        if 0 <= x < N and 0 <= y < N:
            return (self.rows[y] >> x) & 1
        return 0

    def set(self, x, y, value):
        if not (0 <= x < N and 0 <= y < N):
            return
        old = self.get(x, y)
        value = 1 if value else 0
        if old != value:
            self.rows[y] ^= 1 << x
            self.population += value - old

    def clear(self):
        for y in range(N):
            self.rows[y] = 0
            self.next[y] = 0
        self.generation = self.population = 0

    def randomize(self, seed):
        self.clear()
        seed = seed & 0xffffffff or 1
        for y in range(N):
            row = 0
            for x in range(N):
                seed ^= (seed << 13) & 0xffffffff
                seed ^= seed >> 17
                seed ^= (seed << 5) & 0xffffffff
                if seed & 3 == 0:
                    row |= 1 << x
                    self.population += 1
            self.rows[y] = row

    def glider(self, x=32, y=32):
        self.clear()
        for dx, dy in ((0, -1), (1, 0), (-1, 1), (0, 1), (1, 1)):
            self.set(x + dx, y + dy, 1)

    def _left(self, row):
        return ((row << 1) & MASK) | ((row >> 63) if self.wrap else 0)

    def _right(self, row):
        return (row >> 1) | (((row & 1) << 63) if self.wrap else 0)

    def step(self):
        # Three bit planes sum eight neighboring rows in parallel. Count
        # eight maps to zero in these planes; none of our rules uses either.
        rows = self.rows
        for y in range(N):
            top = rows[(y - 1) & 63] if self.wrap or y else 0
            mid = rows[y]
            bot = rows[(y + 1) & 63] if self.wrap or y < 63 else 0
            one = two = four = 0
            for bits in (self._left(top), top, self._right(top),
                         self._left(mid), self._right(mid),
                         self._left(bot), bot, self._right(bot)):
                carry = one & bits
                one ^= bits
                four ^= two & carry
                two ^= carry
            two_only = (~one & two & ~four) & MASK
            three = one & two & ~four
            six = ~one & two & four
            if self.rule == 2:
                result = two_only & ~mid
            elif self.rule == 1:
                result = three | (two_only & mid) | (six & ~mid)
            else:
                result = three | (two_only & mid)
            self.next[y] = result & MASK
        self.rows, self.next = self.next, self.rows
        pop = 0
        for row in self.rows:
            while row:
                row &= row - 1
                pop += 1
        self.population = pop
        self.generation += 1


# RGB565: light laboratory canvas, ink-dark header, distinct rule palettes.
BG = 0xefbf
BOARD_BG = 0xffff
INK = 0x1168
HEADER = 0x1989
WHITE = 0xffff
ACCENT = 0xea63
RUN_INK = 0xb8d
PAUSE_INK = 0x7293
# (established live cells, new cells): Life / HighLife / Seeds.
PALETTES = (
    (0x13ee, 0x14dd),
    (0x6235, 0xda53),
    (0xba24, 0xec82),
)

_state = None


class Session:
    def __init__(self, width, height):
        self.grid = Grid()
        self.grid.glider()
        self.x = self.y = 32
        self.running = False
        self.speed = 3
        self.seed = 1
        self.last = 0
        self.help = False
        self.help_page = 0
        self.dirty = True
        self.width = width
        self.height = height

    def key(self, b, key):
        if key == b.BUTTON_Q:
            return False
        if key in (b.BUTTON_BACK, b.BUTTON_ESCAPE):
            if not self.help:
                return False
            self.help = False
            self.help_page = 0
            self.dirty = True
            return True
        if key == b.BUTTON_H:
            self.help = not self.help
            self.help_page = 0
            self.running = False
        elif self.help:
            if key in (b.BUTTON_DOWN, b.BUTTON_RIGHT):
                self.help_page += 1
            elif key in (b.BUTTON_UP, b.BUTTON_LEFT):
                self.help_page = max(0, self.help_page - 1)
            else:
                return True
        elif key in (b.BUTTON_UP, b.BUTTON_W):
            self.y = (self.y - 1) & 63
        elif key in (b.BUTTON_DOWN, b.BUTTON_S):
            self.y = (self.y + 1) & 63
        elif key in (b.BUTTON_LEFT, b.BUTTON_A):
            self.x = (self.x - 1) & 63
        elif key in (b.BUTTON_RIGHT, b.BUTTON_D):
            self.x = (self.x + 1) & 63
        elif key in (b.BUTTON_CENTER, b.BUTTON_ENTER, b.BUTTON_E):
            self.running = False
            self.grid.set(self.x, self.y, not self.grid.get(self.x, self.y))
        elif key in (b.BUTTON_SPACE, b.BUTTON_START):
            self.running = not self.running
        elif key == b.BUTTON_N:
            self.running = False
            self.grid.step()
        elif key == b.BUTTON_R:
            self.running = False
            self.grid.randomize(self.seed)
            self.seed = (self.seed + 1) & 0xffffffff or 1
        elif key == b.BUTTON_C:
            self.running = False
            self.grid.clear()
        elif key == b.BUTTON_M:
            self.grid.rule = (self.grid.rule + 1) % len(RULES)
        elif key == b.BUTTON_B:
            self.grid.wrap = not self.grid.wrap
        elif key == b.BUTTON_P:
            self.running = False
            self.grid.glider()
            self.x = self.y = 32
        elif key in (b.BUTTON_PLUS, b.BUTTON_EQUAL):
            self.speed = min(7, self.speed + 1)
        elif key in (b.BUTTON_MINUS, b.BUTTON_UNDERSCORE):
            self.speed = max(0, self.speed - 1)
        else:
            return True
        self.dirty = True
        return True

    def render(self, draw):
        w, h = self.width, self.height
        font_id = 1 if w >= 300 and h >= 300 else 0
        font = draw.get_font(font_id)
        fh = max(10, font.height)
        fw = font.width + font.spacing
        draw.fill_screen(BG)

        def text(x, y, label, color=INK):
            if y + fh <= h and x < w:
                draw._text(x, y, label[:max(0, (w-x)//fw)], color, font_id)

        live, newborn = PALETTES[self.grid.rule]
        draw._fill_rectangle(0, 0, w, fh+3, HEADER)
        text(4, 2, "TesseraGrid", WHITE)
        if w >= 240 and not self.help:
            # Compact color key: the swatches work without relying on hue alone.
            lx = w - (8*fw + 24)
            draw._fill_rectangle(lx, 4, 7, 7, newborn)
            text(lx+10, 2, "New", WHITE)
            sx = lx + 3*fw + 12
            draw._fill_rectangle(sx, 4, 7, 7, live)
            text(sx+10, 2, "Live", WHITE)
        if self.help:
            lines = ("Arrows/WASD: move", "Enter/E: toggle cell",
                     "Space: run/pause", "N: single step",
                     "R: seeded random", "C: clear",
                     "M: Life/HighLife/Seeds", "B: wrap/edge",
                     "P: glider", "S1-8: -/_ slower", "=/+ faster",
                     "Back/H: close help", "Q: exit app",
                     "New: born this step", "Live: established")
            count = max(1, (h - fh - 6) // fh)
            if count < len(lines):
                count = max(1, count - 1)
            pages = (len(lines) + count - 1) // count
            self.help_page = min(self.help_page, pages - 1)
            first = self.help_page * count
            for i, line in enumerate(lines[first:first+count]):
                text(4, fh + 5 + i*fh, line)
            if pages > 1:
                text(4, h-fh, "Up/Dn {}/{} Back close".format(self.help_page+1, pages))
            draw.swap()
            return

        # Use a square grid fitted to both dimensions. Landscape layouts put
        # the status on the right; square screens use a footer.
        side_layout = w >= 205 and h < 200
        top = fh + 5
        if side_layout:
            cell = max(1, min((w-100)//N, (h-top-5)//N))
            x0 = 4
        else:
            cell = max(1, min((w-8)//N, (h-top-3*fh-9)//N))
            x0 = (w - N*cell)//2
        side = N * cell
        y0 = top
        draw._fill_rectangle(x0, y0, side, side, BOARD_BG)
        # Borders drawn separately so they never cover live cells.
        draw._fill_rectangle(x0-1, y0-1, side+2, 1, live)
        draw._fill_rectangle(x0-1, y0+side, side+2, 1, live)
        draw._fill_rectangle(x0-1, y0, 1, side, live)
        draw._fill_rectangle(x0+side, y0, 1, side, live)
        for y, row in enumerate(self.grid.rows):
            # The spare bitboard bank already holds the preceding generation.
            # Do not allocate another grid just to color births. Seed patterns
            # use the established color until the first evolution.
            previous = self.grid.next[y] if self.grid.generation else row
            x = 0
            while row:
                if not row & 1:
                    row >>= 1
                    previous >>= 1
                    x += 1
                    continue
                first = x
                established = previous & 1
                while row & 1 and (previous & 1) == established:
                    row >>= 1
                    previous >>= 1
                    x += 1
                draw._fill_rectangle(x0+first*cell, y0+y*cell,
                                     (x-first)*cell, cell,
                                     live if established else newborn)
        cx, cy = x0+self.x*cell, y0+self.y*cell
        if cell <= 2:
            draw._fill_rectangle(cx, cy, cell, cell, ACCENT)
        else:
            draw._fill_rectangle(cx, cy, cell, 1, ACCENT)
            draw._fill_rectangle(cx, cy+cell-1, cell, 1, ACCENT)
            draw._fill_rectangle(cx, cy, 1, cell, ACCENT)
            draw._fill_rectangle(cx+cell-1, cy, 1, cell, ACCENT)
        # When paused, a tiny crosshair around (not over) the selected cell
        # makes the edit target easier to locate on the physical LCD.
        if not self.running:
            midx, midy = cx+cell//2, cy+cell//2
            reach = 3 if cell >= 3 else 2
            left = min(reach, cx-x0)
            right = min(reach, x0+side-cx-cell)
            up = min(reach, cy-y0)
            down = min(reach, y0+side-cy-cell)
            if left:
                draw._fill_rectangle(cx-left, midy, left, 1, ACCENT)
            if right:
                draw._fill_rectangle(cx+cell, midy, right, 1, ACCENT)
            if up:
                draw._fill_rectangle(midx, cy-up, 1, up, ACCENT)
            if down:
                draw._fill_rectangle(midx, cy+cell, 1, down, ACCENT)

        state = "RUN" if self.running else "PAUSE"
        edge = "Wrap" if self.grid.wrap else "Edge"
        if side_layout:
            sx = x0 + side + 6
            text(sx, top, RULES[self.grid.rule], live)
            text(sx, top+fh, edge+" "+state, RUN_INK if self.running else PAUSE_INK)
            text(sx, top+2*fh, "Gen "+str(self.grid.generation))
            text(sx, top+3*fh, "Pop "+str(self.grid.population))
            text(sx, top+4*fh, "Speed {}/8".format(self.speed+1))
            text(sx, top+5*fh, "H: help")
        else:
            sy = y0+side+3
            status = "{} {} {} S{}/8".format(RULES[self.grid.rule], edge, state, self.speed+1)
            if len(status)*fw > w-4:
                status = "{} {} {} S{}/8".format(RULES[self.grid.rule], edge[0], state[0], self.speed+1)
            text(4, sy, status, RUN_INK if self.running else PAUSE_INK)
            text(4, sy+fh, "Gen {}  Pop {}".format(self.grid.generation, self.grid.population), live)
            text(4, sy+2*fh, "Space run  Enter edit  H help")
        draw.swap()


def start(view_manager):
    from time import ticks_ms
    global _state
    draw = view_manager.draw
    w, h = draw.size.x, draw.size.y
    # Full controls require a keyboard and space for a 64x64 board.
    if w < 128 or h < 128:
        view_manager.log("TesseraGrid requires at least a 128x128 display", 2)
        return False
    _state = Session(w, h)
    _state.last = ticks_ms()
    _state.render(draw)
    _state.dirty = False
    return True


def run(view_manager):
    from time import ticks_ms, ticks_diff
    from picoware.system import buttons
    global _state
    s = _state
    if s is None:
        return
    now = ticks_ms()
    was_running = s.running
    if not s.key(buttons, view_manager.button):
        view_manager.back()
        return
    if s.running and not was_running:
        s.last = now
    if s.running and ticks_diff(now, s.last) >= INTERVALS[s.speed]:
        s.grid.step()
        s.last = now
        s.dirty = True
    if s.dirty:
        s.render(view_manager.draw)
        s.dirty = False


def stop(view_manager):
    global _state
    _state = None
    from gc import collect
    collect()



# License
# MIT License
#
# Copyright (c) 2026 Honey Badger Universe LLC
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
