# dbound/art.py - original Game Boy-style art: 4-shade palette, 16x16 tiles, overworld sprites,
# and creature portraits drawn from simple shapes with an automatic outline.
# Everything is rendered at 2x (one "GB pixel" = 2x2 screen pixels) into 8-bit RGB332 buffers,
# the PicoCalc framebuffer's native format, so the hot path is one native blit per tile.

# 4 shades, chosen to be exactly representable in RGB332 so shapes (RGB565 API) and
# blits (RGB332) land on identical colors on the device and in the simulator.
SHADES = ((219, 255, 170), (146, 219, 85), (36, 109, 85), (0, 36, 0))


def c332(r, g, b):
    return (r & 0xE0) | ((g & 0xE0) >> 3) | (b >> 6)


def c565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


P332 = tuple(c332(*s) for s in SHADES)
P565 = tuple(c565(*s) for s in SHADES)

# Hand-drawn pixel art from portraits.txt on the card (tools/art_tool.py, tools/sprite_editor.html)
# replaces the built-in shapes for any critter ("@critter:<species>", 40 rows of 40) or overworld
# look ("@look:<name>", 48 rows of 16: facing down, up, left) it holds. The app sets PIXELS to a
# reader: key -> the block's rows, or None.
PIXELS = None


def pixels(key):
    if PIXELS is None:
        return None
    try:
        return PIXELS(key)
    except Exception:
        return None

# ------------------------------------------------------------------ tiles (16x16, '0'..'3')
TILE_ART = {
    ".": None,    # sand: generated
    ",": (
        "0000000000000000", "0020000000200000", "0212000002120000", "2121200021212000",
        "0000000000000000", "0000020000000200", "0000212000002120", "0002121200021212",
        "0000000000000000", "0020000000200000", "0212000002120000", "2121200021212000",
        "0000000000000000", "0000020000000200", "0000212000002120", "0002121200021212"),
    "T": (                              # a red cedar
        "0000000330000000", "0000003223000000", "0000003213000000", "0000032221300000",
        "0000032212300000", "0000322221230000", "0000322122230000", "0003222221223000",
        "0003221222123000", "0032222212222300", "0032212222122300", "0322222122221230",
        "0333322222233330", "0000333333330000", "0000001331000000", "0000111111110000"),
    "o": (
        "0000000000000000", "0000033333300000", "0003322222233000", "0032211112222300",
        "0321111122222230", "0321112222222230", "3221122222222223", "3222222222222223",
        "3222222222222223", "3222222222222233", "0322222222222330", "0332222222223300",
        "0003333333330000", "0000111111111000", "0000000000000000", "0000000000000000"),
    "t": (
        "0000000300000000", "0030000300003000", "0003000330030000", "0000300322300000",
        "0300030323000300", "0030003323003000", "0003303223330000", "0000033223300000",
        "0000000323000000", "0000000323000000", "0000000323000000", "0000000323000000",
        "0000003223000000", "0000033222300000", "0001333333331000", "0000111111110000"),
    "k": (
        "0000000000000000", "0000000333333000", "0000003222223300", "0000032003200330",
        "0000320003200033", "0033333333333333", "0322222222222223", "3211222222221123",
        "3222223333222223", "3222232002322223", "3333332002333333", "0033332002333300",
        "0003223333322300", "0003222332223000", "0000333113330000", "0000000000000000"),
    "~": (
        "2222222222222222", "2211222222112222", "2122112221221122", "2222222222222222",
        "2222222222222222", "2222221122222211", "1122212211222122", "2222222222222222",
        "2222222222222222", "2211222222112222", "2122112221221122", "2222222222222222",
        "2222222222222222", "2222221122222211", "1122212211222122", "2222222222222222"),
    "W": (
        "1111111111111111", "1111111111111111", "2222222222222222", "1112111111121111",
        "1112111111121111", "2222222222222222", "1111111211111112", "1111111211111112",
        "2222222222222222", "1112111111121111", "1112111111121111", "2222222222222222",
        "1111111211111112", "1111111211111112", "2222222222222222", "3333333333333333"),
    "R": (
        "3333333333333333", "2233223322332233", "2332233223322332", "3322332233223322",
        "3223322332233223", "2233223322332233", "2332233223322332", "3322332233223322",
        "3223322332233223", "2233223322332233", "2332233223322332", "3322332233223322",
        "3223322332233223", "2233223322332233", "1111111111111111", "3333333333333333"),
    "D": (
        "1111111111111111", "1133333333333311", "1132222222222311", "1132222222222311",
        "1132222222222311", "1132222222222311", "1132222222222311", "1132222222202311",
        "1132222222202311", "1132222222222311", "1132222222222311", "1132222222222311",
        "1132222222222311", "1132222222222311", "1132222222222311", "3333333333333333"),
    "F": (
        "0000000000000000", "0000000000000000", "0330000000000330", "0320000000000230",
        "3333333333333333", "2222222222222222", "0320000000000230", "0320000000000230",
        "3333333333333333", "2222222222222222", "0320000000000230", "0320000000000230",
        "0320000000000230", "0111000000000111", "0000000000000000", "0000000000000000"),
    "S": (
        "0000000000000000", "0333333333333330", "0300000000000030", "0302222222222030",
        "0300000000000030", "0302222222220030", "0300000000000030", "0302222222222030",
        "0300000000000030", "0333333333333330", "0000000330000000", "0000000320000000",
        "0000000320000000", "0000000320000000", "0000011111100000", "0000000000000000"),
    "_": None,    # floor: generated
    "C": (
        "3333333333333333", "1111111111111111", "1000000000000001", "1111111111111111",
        "3333333333333333", "2222222222222222", "2333233323332333", "2222222222222222",
        "2222222222222222", "2333233323332333", "2222222222222222", "2222222222222222",
        "2333233323332333", "2222222222222222", "3333333333333333", "1111111111111111"),
    "#": (
        "2222222222222222", "2222222222222222", "2121212121212121", "2222222222222222",
        "2222222222222222", "2222222222222222", "2121212121212121", "2222222222222222",
        "2222222222222222", "2222222222222222", "2121212121212121", "2222222222222222",
        "1111111111111111", "3333333333333333", "3333333333333333", "1111111111111111"),
    "B": (
        "3333333333333333", "3222222222222223", "3201102011020103", "3201102011020103",
        "3333333333333333", "3222222222222223", "3211020102011023", "3211020102011023",
        "3333333333333333", "3222222222222223", "3202011020110203", "3202011020110203",
        "3333333333333333", "3222222222222223", "3333333333333333", "1111111111111111"),
    "P": (                                      # storage terminal on a cabinet
        "3333333333333333", "3222222222222223", "3233333333333323", "3230000000000323",
        "3230330333000323", "3230000000000323", "3230333303300323", "3230000000000323",
        "3230330000000323", "3233333333333323", "3222222222222223", "3212121212121213",
        "3221212121212123", "3222222222222223", "3333333333333333", "1111111111111111"),
    "m": (
        "0000000000000000", "0000000000000000", "0333333333333330", "0322222222222230",
        "0321111111111230", "0321222222221230", "0321211111121230", "0321212222121230",
        "0321212222121230", "0321211111121230", "0321222222221230", "0321111111111230",
        "0322222222222230", "0333333333333330", "0000000000000000", "0000000000000000"),
}


def _gen_tile(ch):
    rows = TILE_ART.get(ch)
    if rows:
        return [[int(c) for c in r] for r in rows]
    g = [[0] * 16 for _ in range(16)]
    if ch == ".":
        for (x, y) in ((2, 3), (11, 2), (6, 9), (13, 12), (3, 13), (9, 6)):
            g[y][x] = 1
        g[9][7] = 1
    elif ch == "=":
        for y in range(16):
            for x in range(16):
                g[y][x] = 1
        for (x, y) in ((3, 2), (10, 5), (6, 11), (13, 13), (1, 8)):
            g[y][x] = 0
        for (x, y) in ((8, 1), (2, 12), (12, 8)):
            g[y][x] = 2
    elif ch in "_:g":                        # floor; ":" is the same floor with no light on it
        for y in range(16):
            for x in range(16):
                g[y][x] = (ch == ":") * 2 + ((x // 4) + (y // 4)) % 2
    elif ch == "^":                         # canyon cliff: horizontal rock ledges with specks
        for y in range(16):
            for x in range(16):
                g[y][x] = 3 if y % 8 == 7 else 2 if y % 8 == 6 or (x * 3 + y) % 11 == 0 else 1
    elif ch == "H":                         # water tower: a roofed, banded tank on two braced legs
        for y in range(16):
            for x in range(16):
                d = abs(2 * x - 15)
                if y < 3:
                    g[y][x] = 3 if d <= 2 * y + 3 else 0
                elif y < 11:
                    g[y][x] = 0 if d > 11 else 3 if d > 9 or y in (3, 10) else 2 if y == 6 else 1
                else:
                    g[y][x] = 3 if x in (4, 11) or (y == 13 and d < 8) else 0
    elif ch == "z":                         # rest spot: a tarp on two poles over a bedroll
        for y in range(1, 13):
            for x in range(16):
                d = abs(2 * x - 15)
                if y < 6:
                    g[y][x] = 0 if d > 2 * y + 5 else 3 if y in (1, 5) or d > 2 * y + 3 else 2
                elif d == 13 or (8 < y < 12 and d < 9):
                    g[y][x] = 1 if y == 10 and d < 7 else 3
    elif ch in "v<>":                       # one-way ledge: a lip and its drop on the side you land
        for i in range(16):
            for k in range(9, 15):
                c = (1, 1, 3, 2, 2, 3)[k - 9]
                if ch == "v":
                    g[k][i] = c
                else:
                    g[i][k if ch == ">" else 15 - k] = c
    elif ch == "w":                         # low ground: the cracked bed of a dry wash
        for y in range(16):
            for x in range(16):
                g[y][x] = 2 if (x + 2 * y) % 9 == 0 or (3 * x - y) % 13 == 0 else 1
    elif ch == "L":                         # lock: a barred gate with a padlock
        for y in range(16):
            for x in range(16):
                d = abs(2 * x - 15)
                g[y][x] = 0 if y % 15 == 0 else 3 if y in (1, 14) or d in (5, 13) or (6 < y < 11 and d < 5) else 2
        g[8][7] = g[8][8] = 0
    elif ch in "Gh":                        # gate: bars from side to side, or only their sockets in the floor
        for y in range(16):
            for x in range(16):
                g[y][x] = (3 if y in (2, 3, 12, 13) or x % 4 in (1, 2) else 1) if ch == "G" else 3 if y in (7, 8) and x % 4 in (1, 2) else \
                    ((x // 4) + (y // 4)) % 2
    elif ch == "I":                         # lever: a plate on the wall, a handle with a knob
        for y in range(1, 15):
            for x in range(2, 14):
                g[y][x] = 3 if x in (2, 13) or y in (1, 14) else 1
        for k in range(8):
            g[11 - k][6 + k // 2] = g[11 - k][7 + k // 2] = 3
        g[3][9] = g[3][10] = g[3][11] = g[4][11] = g[2][10] = g[2][11] = 3
    elif ch == "i":                         # ice: bare, with a few long scratches
        for k in range(5):
            g[3 + k][2 + k] = g[9 + k][9 + k] = g[2 + k][10 + k] = 1
    return g


def scale(grid, k=2, bg=0, pal=P332):
    """Grid of shade indexes (or -1 = transparent -> bg) -> k-times scaled RGB332 bytearray."""
    h, w = len(grid), len(grid[0])
    W = w * k
    out = bytearray(W * h * k)
    pos = 0
    for row in grid:
        line = bytearray(W)
        j = 0
        for v in row:
            c = pal[bg if v < 0 else v]
            for _ in range(k):
                line[j] = c
                j += 1
        for _ in range(k):
            out[pos:pos + W] = line
            pos += W
    return out


def scale2(grid, bg=0, pal=P332):
    return scale(grid, 2, bg, pal)


_tile_cache = {}


def tile(ch):
    """32x32 RGB332 buffer for a map tile (cached)."""
    b = _tile_cache.get(ch)
    if b is None:
        b = scale2(_gen_tile(ch))
        _tile_cache[ch] = b
    return b


def solid(shade, n=32 * 32):
    b = bytearray(n)
    c = P332[shade]
    for i in range(n):
        b[i] = c
    return b


# ------------------------------------------------------------------ overworld sprites (16x16)
# '.' transparent, '0'..'3' shades, 'h' hat/hair, 'b' body (recolored per look)
SPR = {
    "down": (
        "................", ".....333333.....", "....3hhhhhh3....", "...3333333333...",
        "....30000003....", "....30300303....", "....30000003....", ".....300003.....",
        "....3bbbbbb3....", "...3bbbbbbbb3...", "...30bbbbbb03...", "...33bbbbbb33...",
        "....3bbbbbb3....", "....33333333....", "....333..333....", "................"),
    "up": (
        "................", ".....333333.....", "....3hhhhhh3....", "...3333333333...",
        "....3hhhhhh3....", "....3hhhhhh3....", "....33hhhh33....", ".....333333.....",
        "....3bbbbbb3....", "...3bbbbbbbb3...", "...30bbbbbb03...", "...33bbbbbb33...",
        "....3bbbbbb3....", "....33333333....", "....333..333....", "................"),
    "left": (
        "................", ".....333333.....", "....3hhhhhh3....", "...333333333....",
        "....3000003.....", "....3030003.....", "....3000003.....", ".....30003......",
        ".....3bbbb3.....", "....3bbbbbb3....", "....3b0bbbb3....", "....3b0bbbb3....",
        ".....3bbbb3.....", ".....333333.....", ".....33..33.....", "................"),
}
LOOKS = {   # (hat shade, body shade)
    "player": (1, 2), "doc": (3, 0), "clerk": (2, 1), "elder": (0, 1),
    "drifter": (2, 2), "prospector": (1, 1), "boss": (3, 2),
    "kid": (1, 0), "stranger": (2, 2), "grey": (3, 1),          # hand-drawn in portraits.txt
    "mayor": (3, 1),
    "critter": (1, 2),                          # a wild critter on its tile: hand-drawn, too
    "operator": (0, 2),
    "valve": (1, 2), "relay": (1, 2), "brine": (1, 2),      # things and Old Brine: hand-drawn, too
    "caravan": (0, 3), "miner": (1, 3), "foreman": (2, 3), "prop": (1, 2),      # v1.5: hand-drawn
    "warden": (3, 1), "rook": (0, 3),           # v1.6: hand-drawn
    "marshal": (3, 3),
}
# walking frames: step 1 = left foot forward, step 2 = right foot forward
FEET = {("v", 1): "....333.........", ("v", 2): ".........333....",
        ("h", 1): ".....33.........", ("h", 2): ".........33....."}
_spr_cache = {}
T = 255                 # transparent cell in a shade grid


def _rects(g, W, H, flip=False):
    """Shade grid (bytearray W*H, T = transparent) -> packed rectangles, 5 bytes each:
    x, y, w, h, shade (grid units). Equal runs on consecutive rows merge into one taller
    rectangle. Drawn with native fills (Gfx.rects), so a sprite or portrait needs no big
    contiguous buffer: PicoCalc RAM is tight (the 100 KB framebuffer shares the heap) and a
    14 KB portrait blit buffer was what ran out at the first battle."""
    out = bytearray()
    prev = {}
    for y in range(H):
        cur = {}
        base = y * W
        x = 0
        while x < W:
            v = g[base + (W - 1 - x if flip else x)]
            if v == T:
                x += 1
                continue
            x0 = x
            x += 1
            while x < W and g[base + (W - 1 - x if flip else x)] == v:
                x += 1
            key = (x0 << 16) | ((x - x0) << 8) | v
            i = prev.get(key)
            if i is None:
                i = len(out)
                out.extend(bytes((x0, y, x - x0, 1, v)))
            else:
                out[i + 3] += 1
            cur[key] = i
        prev = cur
    return bytes(out)


def sprite_runs(look, face, step=0):
    """Overworld character sprite (16x16 grid) as packed rectangles (cached, ~0.3 KB)."""
    key = (look, face, step)
    s = _spr_cache.get(key)
    if s is not None:
        return s
    hat, body = LOOKS.get(look, LOOKS["player"])
    rows = SPR["left" if face in ("left", "right") else face]
    px = pixels("look:" + look)
    if px and len(px) >= 48:                    # a hand-drawn character (portraits.txt)
        f = 2 if face in ("left", "right") else 1 if face == "up" else 0
        rows = px[f * 16:f * 16 + 16]
    g = bytearray(256)
    for y in range(16):
        row = (rows[y] + "." * 16)[:16]
        if step and y == 14:
            row = FEET[("h" if face in ("left", "right") else "v", step)]
        for x in range(16):
            ch = row[x]
            g[y * 16 + x] = T if ch == "." else hat if ch == "h" else body if ch == "b" else int(ch)
    s = _rects(g, 16, 16, face == "right")       # "right" = "left" mirrored
    if len(_spr_cache) > 24:
        _spr_cache.clear()
    _spr_cache[key] = s
    return s


def item_runs():
    """A snare-trap pickup lying on the ground."""
    s = _spr_cache.get("item")
    if s is not None:
        return s
    g = bytearray(b"\xff" * 256)
    for y in range(5, 13):
        for x in range(4, 12):
            dx, dy = x - 7.5, y - 8.5
            d = dx * dx + dy * dy
            if d <= 14:
                g[y * 16 + x] = 3 if d > 9 else (1 if y < 9 else 2)
    g[8 * 16 + 7] = g[8 * 16 + 8] = 0
    s = _rects(g, 16, 16)
    _spr_cache["item"] = s
    return s


# ------------------------------------------------------------------ creature portraits (40x40)
# One line of text per species: its ops, drawn in order. "e" cx,cy,rx,ry,shade is an ellipse,
# "r" x,y,w,h,shade a rect, "t" x1,y1,x2,y2,x3,y3,shade a triangle, "p" x,y,shade a pixel.
# Text, not tuples: on the 64-bit desktop build the ten v1.1.2 portraits took 11.5 KB as tuples and
# take 3.3 KB as text. Bytes, not str: reading them yields numbers, not 1-letter strings.
# The first sixteen of the dex only: every later critter is drawn in portraits.txt on the card, where
# a portrait costs no heap (thirteen of these cost 7 KB on the PicoCalc). Add new ones there.
CREATURES = {
    "Gilla": b"t31,22,39,31,31,30,1 e22,26,12,6,1 e9,23,7,5,1 r12,30,3,6,2 r27,30,3,6,2 r17,21,2,11,2 r23,20,2,12,2 "
             b"r29,22,2,8,2 r4,25,5,1,3 p7,21,3 r10,19,4,1,2",
    "Burrowl": b"e20,27,10,11,1 e20,13,10,8,1 e20,29,6,7,0 e16,12,3,3,0 e24,12,3,3,0 p15,12,3 p23,12,3 "
               b"t18,15,22,15,20,19,2 r12,8,6,1,3 r22,8,6,1,3 r16,37,2,3,2 r23,37,2,3,2 p18,27,2 p22,30,2 p19,32,2",
    "Tinker": b"r8,32,24,6,3 e12,35,3,2,2 e20,35,3,2,2 e28,35,3,2,2 r10,16,20,16,1 r13,6,14,10,2 e20,11,4,3,0 "
              b"p20,11,3 r19,1,2,5,3 e20,2,2,2,0 r4,18,6,3,2 r30,18,6,3,2 r14,20,4,3,0 r22,20,4,3,2 r14,26,12,2,2",
    "Scorpling": b"e31,22,3,3,1 e34,16,3,3,1 e32,10,3,3,1 e27,8,3,2,1 t22,7,25,4,25,10,3 e22,28,10,5,1 r16,25,2,7,2 "
                 b"r22,24,2,8,2 r6,26,8,2,2 e5,23,4,3,1 r8,31,6,2,2 e6,34,4,3,1 p13,26,3 r15,32,1,4,3 r22,32,1,4,3 "
                 b"r28,32,1,4,3",
    "Glowrat": b"r34,28,5,1,2 e22,27,13,8,1 e9,24,7,5,1 r3,27,3,3,0 p8,22,3 e20,24,2,2,0 e27,27,2,2,0 e15,29,2,2,0 "
               b"r13,33,3,4,2 r29,33,3,4,2 e12,19,2,2,2",
    "Flyblow": b"e16,10,6,8,0 e27,10,6,8,0 e22,24,11,9,2 r19,16,2,16,1 r25,16,2,16,1 e10,24,6,5,1 e8,23,2,3,3 "
               b"t32,25,39,28,32,31,3 r14,32,1,5,3 r20,33,1,5,3 r26,32,1,5,3",
    "Hornback": b"e24,26,12,8,1 e10,21,7,6,1 e13,14,6,6,2 e13,14,3,3,1 e5,24,3,3,0 p8,19,3 r15,31,3,8,2 r29,31,3,8,2 "
                b"r15,38,3,2,3 r29,38,3,2,3 r22,20,10,2,0",
    "Yipper": b"t31,22,39,13,36,27,2 e22,26,11,7,1 e10,18,7,6,1 t6,13,9,5,12,13,2 t12,12,15,5,17,13,2 e4,21,5,3,1 "
              b"p0,20,3 p9,16,3 r13,30,3,9,1 r27,30,3,9,1 r13,38,3,1,3 r27,38,3,1,3 e20,28,5,3,0",
    "Rattler": b"e22,33,14,5,1 e22,27,11,5,2 e22,22,8,4,1 r11,10,5,13,1 e11,9,7,4,1 p8,8,3 r1,10,4,1,3 e36,31,2,2,0 "
               b"e38,27,2,2,0 p18,33,3 p24,34,3 p30,32,3 p20,22,3 p25,27,0 p16,27,0",
    "Clawmaw": b"t31,26,39,37,29,35,2 e22,24,11,12,2 e19,26,6,8,1 e13,10,8,6,2 t14,5,18,0,19,6,0 t7,6,9,0,12,6,0 "
               b"r4,13,9,3,2 p6,13,0 p9,13,0 p10,8,0 r3,20,9,3,2 t0,22,5,19,4,27,0 r15,34,5,6,2 r26,34,5,6,2 "
               b"r14,39,7,1,3 r25,39,7,1,3",
    "Plodshell": b"t24,14,28,8,32,15,2 t29,17,33,12,36,20,2 e23,22,13,10,2 r9,27,29,6,1 e6,26,5,4,1 p4,24,3 "
                 b"r1,27,4,1,3 t37,28,39,31,37,31,1 r11,33,3,4,2 r17,33,3,3,2 r26,33,3,3,2 r32,33,3,4,2 r13,19,5,5,1 "
                 b"r20,14,4,6,1 p28,18,3 p31,22,3 p27,23,3",
    "Ramshack": b"r15,12,21,17,1 r15,12,21,2,2 r22,14,1,15,2 r29,14,1,15,2 r3,16,13,12,1 e8,17,6,5,0 r5,15,7,1,3 "
                b"r5,15,1,5,3 r5,19,5,1,3 r9,17,1,2,3 p5,24,3 r3,26,3,1,3 r17,29,5,9,2 r29,29,5,9,2 r17,37,5,2,3 "
                b"r29,37,5,2,3 r36,14,2,4,2",
    "Tincrab": b"r16,17,19,13,1 e35,23,3,6,2 r21,17,1,13,2 r26,17,1,13,2 r31,17,1,13,2 e16,23,3,6,3 r14,8,1,10,3 "
               b"r18,6,1,11,3 r13,6,3,3,0 p14,7,3 r17,4,3,3,0 p18,5,3 e7,17,5,2,1 e7,23,5,2,1 e11,20,3,4,1 "
               b"e7,29,5,2,1 e7,35,5,2,1 e12,32,3,5,1 r20,30,1,4,3 r25,30,1,5,3 r30,30,1,4,3",
    "Glazard": b"t30,24,39,26,30,30,1 t11,24,14,15,17,24,0 t17,24,21,13,25,24,0 t24,24,27,16,30,24,0 "
               b"t30,25,33,20,35,25,0 r14,18,1,4,1 r21,16,1,6,1 r27,19,1,4,1 e21,27,12,5,1 e7,25,6,4,1 p4,23,3 "
               b"r1,26,5,1,3 r13,30,16,1,2 r12,31,3,5,2 r27,31,3,5,2 r11,36,5,1,3 r26,36,5,1,3",
    "Sootwing": b"t16,14,1,9,16,24,2 t4,12,8,16,3,19,2 t8,16,12,20,8,25,2 t24,14,38,9,24,24,2 t36,12,32,16,37,19,2 "
                b"t32,16,28,20,32,25,2 e20,22,4,7,3 e20,14,4,4,3 t16,11,17,5,19,10,3 t21,10,23,5,24,11,3 "
                b"r17,13,2,2,0 r22,13,2,2,0 t18,28,22,28,20,37,3",
    "Sparkjaw": b"r15,17,19,11,1 r21,17,1,11,2 r27,17,1,11,2 p18,20,3 p24,20,3 p30,20,3 r3,9,13,9,2 r6,11,3,2,0 "
                b"p7,11,3 t12,9,14,3,16,9,2 r3,18,10,3,3 p4,19,0 p5,18,0 p6,19,0 p7,20,0 p8,19,0 p9,18,0 "
                b"r2,21,12,3,2 e14,20,2,2,3 r16,28,4,9,2 r28,28,4,9,2 r15,36,6,2,3 r27,36,6,2,3 e35,19,3,1,1 "
                b"e35,16,3,1,1 e35,13,3,1,1 e35,10,2,1,1",
}
CW = 40


def _tri_in(px, py, x1, y1, x2, y2, x3, y3):
    # plain numbers, no tuples: this runs for every cell of a triangle's box
    d1 = (px - x2) * (y1 - y2) - (x1 - x2) * (py - y2)
    d2 = (px - x3) * (y2 - y3) - (x2 - x3) * (py - y3)
    d3 = (px - x1) * (y3 - y1) - (x3 - x1) * (py - y1)
    neg = d1 < 0 or d2 < 0 or d3 < 0
    pos = d1 > 0 or d2 > 0 or d3 > 0
    return not (neg and pos)


def creature_grid(species):
    """40x40 shade grid (bytearray, T = transparent) with a dark outline round the silhouette."""
    g = bytearray(b"\xff" * (CW * CW))
    px = pixels("critter:" + species)
    if px and px[0] == "outline off":           # the artist drew the outline themselves
        return pixel_grid(px[1:])
    if px:
        g = pixel_grid(px)
    for op in (() if px else CREATURES.get(species, CREATURES["Glowrat"]).split()):
        k, a, n = chr(op[0]), [], 0
        for c in op:                            # the numbers, read without a string for each
            if c == 44:                         # ","
                a.append(n)
                n = 0
            elif c < 58:                        # a digit
                n = n * 10 + c - 48
        a.append(n)
        if k == "e":
            cx, cy, rx, ry, v = a
            for y in range(max(0, cy - ry), min(CW, cy + ry + 1)):
                b = y * CW
                for x in range(max(0, cx - rx), min(CW, cx + rx + 1)):
                    if (x - cx) * (x - cx) * ry * ry + (y - cy) * (y - cy) * rx * rx <= rx * rx * ry * ry:
                        g[b + x] = v
        elif k == "r":
            x0, y0, w, h, v = a
            for y in range(max(0, y0), min(CW, y0 + h)):
                b = y * CW
                for x in range(max(0, x0), min(CW, x0 + w)):
                    g[b + x] = v
        elif k == "t":
            x1, y1, x2, y2, x3, y3, v = a
            for y in range(max(0, min(y1, y2, y3)), min(CW, max(y1, y2, y3) + 1)):
                for x in range(max(0, min(x1, x2, x3)), min(CW, max(x1, x2, x3) + 1)):
                    if _tri_in(x, y, x1, y1, x2, y2, x3, y3):
                        g[y * CW + x] = v
        elif k == "p":
            x, y, v = a
            if 0 <= x < CW and 0 <= y < CW:
                g[y * CW + x] = v
    out = bytearray(g)
    for y in range(CW):
        for x in range(CW):
            if g[y * CW + x] == T:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < CW and 0 <= ny < CW and g[ny * CW + nx] != T:
                        out[y * CW + x] = 3
                        break
    return out


def pixel_grid(rows):
    """40 rows of 40 characters, "." transparent and "0".."3" the shades -> a shade grid."""
    g = bytearray(b"\xff" * (CW * CW))
    for y, row in enumerate(rows[:CW]):
        for x, ch in enumerate(row[:CW]):
            if "0" <= ch <= "3":
                g[y * CW + x] = ord(ch) - 48
    return g


_mon_cache = {}


def creature(species, back=False):
    """Portrait as packed rectangles (~1-2 KB), drawn by Gfx.portrait at 2x (menus, 80px) or
    3x (battle and title, 120px). back=True mirrors it to face right (the player's side)."""
    key = (species, back)
    b = _mon_cache.get(key)
    if b is None:
        if len(_mon_cache) >= 6:
            _mon_cache.clear()
        b = _rects(creature_grid(species), CW, CW, back)
        _mon_cache[key] = b
    return b


def drop_portraits():
    _mon_cache.clear()


def drop_caches():
    """Forget every cached picture (all are rebuilt on demand)."""
    _mon_cache.clear()
    _spr_cache.clear()
    _tile_cache.clear()
