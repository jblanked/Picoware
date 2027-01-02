# dbound/ui.py - Game Boy-style UI primitives on Picoware's native draw calls.
# Uses the underscore (native) methods directly - _fill_rectangle, _text, _bytearray - so no
# Vector objects are allocated per call. Colors are RGB565 values that map 1:1 onto the
# PicoCalc's RGB332 framebuffer (see art.SHADES).
from dbound.art import P565, c565

S0, S1, S2, S3 = P565                       # lightest .. darkest
HP_G = c565(36, 182, 85)                    # HP bar colors, all exact in RGB332
HP_Y = c565(219, 182, 0)
HP_R = c565(219, 36, 0)
F_S, F_M, F_B, F_XL = 0, 1, 2, 4            # Picoware fonts: 5x8, 7x12, 11x16, 17x24
ADV = (6, 8, 12, 14, 17)                    # horizontal advance per character
LINE = 24                                   # chars per text-box line at F_B
TEXT_Y = 224                                # top of the bottom text box (both screens)


def wrap(s, n=LINE):
    out, cur = [], ""
    for word in s.split(" "):
        if not cur:
            cur = word
        elif len(cur) + 1 + len(word) <= n:
            cur += " " + word
        else:
            out.append(cur)
            cur = word
        while len(cur) > n:
            out.append(cur[:n])
            cur = cur[n:]
    if cur:
        out.append(cur)
    return out


def pages(lines, n=LINE):
    """A string or list of lines -> list of 2-line pages (long lines word-wrap)."""
    if isinstance(lines, str):
        lines = [lines]
    flat = []
    for ln in lines:
        flat += wrap(ln, n) or [""]
    return [flat[i:i + 2] for i in range(0, len(flat), 2)]


def leaves(paras, who="", rows=8, n=LINE):
    """Paragraphs -> full pages of at most `rows` lines, an empty line between two paragraphs. A
    paragraph is only cut when it is longer than a page. who: the speaker the page already names,
    so their "Who: " is left off each paragraph."""
    out, cur = [], []
    for p in paras:
        if who and p.startswith(who + ": "):
            p = p[len(who) + 2:]
        ls = wrap(p, n)
        if cur and len(cur) + 1 + len(ls) > rows:
            out.append(cur)
            cur = []
        elif cur:
            cur.append("")
        cur += ls
        while len(cur) > rows:
            out.append(cur[:rows])
            cur = cur[rows:]
    if cur:
        out.append(cur)
    return out


class Gfx:
    def __init__(self, draw):
        self.d = draw
        self.fr = draw._fill_rectangle
        self.tx = draw._text
        self.blit = draw._bytearray

    def clear(self, c=S0):
        self.fr(0, 0, 320, 320, c)

    def rect(self, x, y, w, h, c):
        if w > 0 and h > 0:
            self.fr(x, y, w, h, c)

    def text(self, x, y, s, c=S3, f=F_B):
        self.tx(x, y, s, c, f)

    def center(self, y, s, c=S3, f=F_B, x0=0, w=320):
        self.tx(x0 + max(0, (w - ADV[f] * len(s)) // 2), y, s, c, f)

    def right(self, x, y, s, c=S3, f=F_B):
        self.tx(x - ADV[f] * len(s), y, s, c, f)

    def box(self, x, y, w, h):
        """Double-line frame like the Game Boy text box: thick outer line, thin inner line."""
        fr = self.fr
        fr(x, y, w, h, S3)
        fr(x + 4, y + 4, w - 8, h - 8, S0)
        fr(x + 6, y + 6, w - 12, h - 12, S3)
        fr(x + 8, y + 8, w - 16, h - 16, S0)

    def cursor(self, x, y, c=S3):
        """Solid right-pointing arrow, 6x12."""
        fr = self.fr
        fr(x, y, 2, 12, c)
        fr(x + 2, y + 2, 2, 8, c)
        fr(x + 4, y + 4, 2, 4, c)

    def hollow(self, x, y):
        """Outline arrow: marks the previous choice when a sub-menu is open."""
        fr = self.fr
        fr(x, y, 2, 12, S3)
        fr(x + 2, y + 2, 2, 2, S3)
        fr(x + 2, y + 8, 2, 2, S3)
        fr(x + 4, y + 4, 2, 4, S3)

    def more(self, x, y):
        """Down arrow: press A to continue."""
        fr = self.fr
        fr(x, y, 10, 2, S3)
        fr(x + 2, y + 2, 6, 2, S3)
        fr(x + 4, y + 4, 2, 2, S3)

    def textbox(self, lines, more=True):
        self.box(0, TEXT_Y, 320, 96)
        for i, s in enumerate(lines[:2]):
            self.tx(18, TEXT_Y + 22 + i * 32, s, S3, F_B)
        if more:
            self.more(292, TEXT_Y + 78)

    def rects(self, b, X, Y, k=1, clip=320):
        """Packed rectangles (art._rects: x, y, w, h, shade per 5 bytes) at k-times size.
        Everything from screen row `clip` down is cut off."""
        fr, P = self.fr, P565
        for i in range(0, len(b), 5):
            y = Y + b[i + 1] * k
            if y >= clip:
                continue
            h = b[i + 3] * k
            if y + h > clip:
                h = clip - y
            fr(X + b[i] * k, y, b[i + 2] * k, h, P[b[i + 4]])

    def portrait(self, b, x, y, k=2, sink=0):
        """A 40x40 critter portrait (art.creature) at k-times size on a light square.
        sink > 0 slides it down out of its square (fainting)."""
        s = 40 * k
        if sink >= s:
            return
        self.fr(x, y + sink, s, s - sink, S0)
        self.rects(b, x, y + sink, k, y + s)

    def hpbar(self, x, y, w, hp, mx):
        fr = self.fr
        fr(x, y, w, 8, S3)
        fr(x + 2, y + 2, w - 4, 4, S0)
        fill = (w - 4) * hp // mx if mx else 0
        if hp > 0 and fill < 2:
            fill = 2
        if fill > 0:
            fr(x + 2, y + 2, fill, 4, HP_G if hp * 2 > mx else (HP_Y if hp * 5 > mx else HP_R))

    def menu(self, x, y, w, items, sel, f=F_B, pitch=0, prev=-1):
        """Boxed vertical menu; returns nothing. pitch = row height."""
        pitch = pitch or (24 if f == F_B else 18)
        h = 24 + pitch * len(items)
        self.box(x, y, w, h)
        for i, s in enumerate(items):
            ty = y + 14 + i * pitch
            if i == sel:
                self.cursor(x + 12, ty + (2 if f == F_B else 0))
            elif i == prev:
                self.hollow(x + 12, ty + (2 if f == F_B else 0))
            self.tx(x + 24, ty, s, S3, f)
        return h
