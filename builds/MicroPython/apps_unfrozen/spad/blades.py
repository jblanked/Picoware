# Xbox 360 "blades" menu geometry + colors. Pure Python (no Picoware imports) so
# host unit tests can check it. The active blade is drawn wide; every other blade
# is a narrow colored spine, stacked on the left (before it) or right (after it).

SPINE = 18  # spine width in px


def rgb(r, g, b):
    """24-bit color -> RGB565 int (what Picoware's draw calls take)."""
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def snap(r, g, b):
    """Nearest color the PicoCalc can really show, as RGB565. Its screen buffer keeps
    3 bits of red, 3 of green and 2 of blue, so only 256 colors exist. Picking colors
    on that grid means the desktop simulator and the device look the same."""
    r3, g3, b2 = (r * 7 + 127) // 255, (g * 7 + 127) // 255, (b * 3 + 127) // 255
    return rgb(r3 * 255 // 7, g3 * 255 // 7, b2 * 255 // 3)


def shade(c, pct):
    """Color c at pct brightness (under 100 darkens, over 100 fades toward white),
    snapped to a color the device can show."""
    r = ((c >> 11) & 31) * 255 // 31
    g = ((c >> 5) & 63) * 255 // 63
    b = (c & 31) * 255 // 31
    if pct <= 100:
        r, g, b = r * pct // 100, g * pct // 100, b * pct // 100
    else:
        k = min(100, pct - 100)
        r, g, b = r + (255 - r) * k // 100, g + (255 - g) * k // 100, b + (255 - b) * k // 100
    return snap(r, g, b)


# Each theme: five blade colors. Greys are avoided: with only 2 bits of blue the
# device has no neutral greys, so a grey blade's highlights come out olive.
THEMES = (
    ("Classic", (snap(36, 146, 0), snap(219, 109, 0), snap(0, 73, 170),
                 snap(109, 36, 170), snap(0, 146, 170))),
    ("Ocean", (snap(0, 109, 85), snap(0, 146, 170), snap(0, 73, 170),
               snap(36, 36, 170), snap(109, 73, 170))),
    ("Ember", (snap(182, 36, 0), snap(219, 109, 0), snap(146, 109, 0),
               snap(146, 36, 85), snap(109, 73, 85))),
)
PANEL = 0                      # body of the open blade (black reads cleanest on this LCD)
EDGE = 0                       # line between blades, popup shadow
BAR = snap(36, 36, 85)         # scroll-bar track
BARTEXT = snap(182, 182, 170)  # key hints, secondary text
MUTED = snap(146, 146, 170)    # tips and labels


def layout(n, active, width, spine=SPINE):
    """Return [(blade_index, x, w)] left-to-right for n blades with `active` open."""
    if n <= 0:
        return []
    active = max(0, min(active, n - 1))
    aw = width - (n - 1) * spine
    out = []
    x = 0
    for i in range(n):
        w = aw if i == active else spine
        out.append((i, x, w))
        x += w
    return out


def slide(n, old, new, width, step, steps, spine=SPINE):
    """Layout part-way through a blade flip from `old` to `new` (step 0..steps).
    Widths are blended, so the closing blade shrinks while the opening one grows."""
    a = layout(n, old, width, spine)
    b = layout(n, new, width, spine)
    out = []
    x = 0
    for i in range(n):
        w = a[i][2] + (b[i][2] - a[i][2]) * step // steps
        if i == n - 1:
            w = width - x  # absorb rounding so the row always fills the screen
        out.append((i, x, w))
        x += w
    return out


def ease(elapsed, dur):
    """Animation progress 0..1000 after `elapsed` of `dur` ms: fast start, soft landing."""
    if dur <= 0 or elapsed >= dur:
        return 1000
    if elapsed <= 0:
        return 0
    left = 1000 - elapsed * 1000 // dur
    return 1000 - left * left // 1000


def move(active, delta, n):
    """Next blade index; stops at the ends (no wrap), like the 360 dashboard."""
    if n <= 0:
        return 0
    return max(0, min(n - 1, active + delta))


def scroll_for(sel, scroll, rows):
    """Keep sel inside a window of `rows` rows starting at scroll."""
    if sel < scroll:
        return sel
    if sel >= scroll + rows:
        return sel - rows + 1
    return scroll


def wrap(text, cols):
    """Word-wrap text into lines of at most cols chars (no str.ljust etc: MicroPython)."""
    out = []
    cols = max(1, cols)
    for para in text.split("\n"):
        line = ""
        for w in para.split(" "):
            while len(w) > cols:
                if line:
                    out.append(line)
                    line = ""
                out.append(w[:cols])
                w = w[cols:]
            if not line:
                line = w
            elif len(line) + 1 + len(w) <= cols:
                line += " " + w
            else:
                out.append(line)
                line = w
        out.append(line)
    return out
