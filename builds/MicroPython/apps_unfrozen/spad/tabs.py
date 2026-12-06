# Tab model + ASCII renderer for guitar, bass and drums. Pure logic.
from spad import theory

GUITAR_MIDI = (64, 59, 55, 50, 45, 40)  # row 0 = high e ... row 5 = low E
BASS_MIDI = (43, 38, 33, 28)
# Without the instrument sounds each drum gets a pitch so a pattern is recognisable.
DRUM_HZ = {"BD": 98, "FT": 131, "T2": 165, "T1": 196, "SD": 262,
           "CC": 2637, "Rd": 3136, "Hf": 3520, "HH": 4186}
GUITAR = ("e", "B", "G", "D", "A", "E")
BASS = ("G", "D", "A", "E")
DRUM_ROWS = ("CC", "HH", "Rd", "SD", "T1", "T2", "FT", "BD", "Hf")
DRUM_DEFAULT = ("HH", "SD", "BD")
DRUM_LEGEND = "x=cymbal o=hit X/O=accent g=ghost f=flam d=drag @=rim #=choke"
TECH = {"h": "h", "p": "p", "s": "/", "l": "\\", "b": "b", "r": "r", "v": "~", "x": "x"}


def new_tab(inst="guitar", bars=1):
    if inst == "drums":
        t = {"inst": "drums", "steps": 16, "rows": list(DRUM_DEFAULT), "bars": []}
    else:
        tun = BASS if inst == "bass" else GUITAR
        t = {"inst": inst, "strings": len(tun), "tuning": list(tun), "steps": 8, "bars": []}
    for _ in range(bars):
        add_bar(t)
    return t


def add_bar(t):
    if t["inst"] == "drums":
        t["bars"].append({r: "-" * t["steps"] for r in t["rows"]})
    else:
        t["bars"].append({"n": []})
    return len(t["bars"]) - 1


def n_steps(t):
    return t["steps"]


def n_rows(t):
    return len(t["rows"]) if t["inst"] == "drums" else t["strings"]


def get_cell(t, bar, step, row):
    """Token at (bar, step, row). Rows: string index (0=high) or drum row index."""
    b = t["bars"][bar]
    if t["inst"] == "drums":
        s = b[t["rows"][row]][step]
        return "" if s == "-" else s
    for n in b["n"]:
        if n[0] == step and n[1] == row:
            return n[2]
    return ""


def set_cell(t, bar, step, row, token):
    b = t["bars"][bar]
    if t["inst"] == "drums":
        name = t["rows"][row]
        line = b[name]
        b[name] = line[:step] + ((token or "-")[0]) + line[step + 1:]
        return
    notes = [n for n in b["n"] if not (n[0] == step and n[1] == row)]
    if token:
        notes.append([step, row, token])
    notes.sort()
    b["n"] = notes


def add_drum_row(t, name):
    if name in t["rows"]:
        return
    t["rows"].append(name)
    t["rows"].sort(key=lambda r: DRUM_ROWS.index(r) if r in DRUM_ROWS else 99)
    for b in t["bars"]:
        b[name] = "-" * t["steps"]


def _guitar_bar_cols(t, bar):
    """Per-step column widths and a row->cells grid for one bar."""
    steps = t["steps"]
    widths = [2] * steps
    for st, _sr, tok in t["bars"][bar]["n"]:
        if len(tok) > widths[st]:
            widths[st] = len(tok)
    rows = []
    for r in range(t["strings"]):
        cells = []
        for s in range(steps):
            tok = get_cell(t, bar, s, r)
            cells.append(tok + "-" * (widths[s] - len(tok)))
        rows.append("".join(cells))
    return rows


def bar_rows(t, bar):
    """Rendered text rows for one bar (without label/bar lines)."""
    if t["inst"] == "drums":
        return [t["bars"][bar][r] for r in t["rows"]]
    return _guitar_bar_cols(t, bar)


def row_labels(t):
    if t["inst"] == "drums":
        return ["%-2s" % r for r in t["rows"]]
    return ["%-2s" % x for x in t["tuning"]]


def to_ascii(t, max_cols=80):
    """Whole tab as text, wrapping bars to fit max_cols."""
    labels = row_labels(t)
    out = []
    i = 0
    nb = len(t["bars"])
    while i < nb:
        grids = []
        width = 3
        while i < nb:
            g = bar_rows(t, i)
            w = len(g[0]) + 1
            if grids and width + w > max_cols:
                break
            grids.append(g)
            width += w
            i += 1
        for r in range(len(labels)):
            out.append(labels[r] + "|" + "|".join(g[r] for g in grids) + "|")
        out.append("")
    if t["inst"] == "drums":
        out.append(DRUM_LEGEND)
    return "\n".join(out).rstrip("\n")


def frets(tok):
    """Fret numbers in a cell: '5h7' -> [5, 7], '12b' -> [12], 'x' -> []."""
    out = []
    cur = ""
    for ch in tok:
        if ch.isdigit():
            cur += ch
        elif cur:
            out.append(int(cur))
            cur = ""
    if cur:
        out.append(int(cur))
    return out


# Which drums are heard when one step hits more than three (4 sounds play at a time).
DRUM_PICK = ("BD", "SD", "HH", "CC", "Rd", "T1", "T2", "FT", "Hf")


def _stems(midis):
    """Lowest and highest note of a step as sound-file names (pitches n40..n88 exist)."""
    lo, hi = min(midis), max(midis)
    return tuple("n%d" % max(40, min(88, m)) for m in ((lo,) if lo == hi else (lo, hi)))


def step_notes(t, bar, step):
    """What one step sounds like with the instrument sounds: a list of tuples of
    sound-file names to start together ('n52' = that note, 'dbd' = bass drum).
    Two tuples = a hammer-on, pull-off or slide. [] = silence. Guitar sounds at
    its real pitch, bass an octave up so small speakers can carry it."""
    b = t["bars"][bar]
    if t["inst"] == "drums":
        hits = [r for r in DRUM_PICK if r in t["rows"] and b[r][step] != "-"]
        return [tuple("d" + r.lower() for r in hits[:3])] if hits else []
    bass = t["inst"] == "bass"
    base = BASS_MIDI if bass else GUITAR_MIDI
    up = 12 if bass else 0
    first, last = [], []
    for st, row, tok in b["n"]:
        if st != step or row >= len(base):
            continue
        fr = frets(tok)
        if fr:
            first.append(base[row] + up + fr[0])
            last.append(base[row] + up + fr[-1])
    if not first:
        return []
    out = [_stems(first)]
    if last != first:
        out.append(_stems(last))
    return out


def silent(t, bar, step):
    """True when nothing sounds on this step."""
    b = t["bars"][bar]
    if t["inst"] == "drums":
        for r in t["rows"]:
            if b[r][step] != "-":
                return False
        return True
    rows = len(BASS_MIDI if t["inst"] == "bass" else GUITAR_MIDI)
    for st, row, tok in b["n"]:
        if st == step and row < rows and frets(tok):
            return False
    return True


def step_sound(t, bar, step, octave=1):
    """What one step sounds like: a list of (left_hz, right_hz) to play one after
    another. The two speakers carry the lowest and highest note of the step.
    Two entries = a hammer-on, pull-off or slide (5h7). [] = silence."""
    b = t["bars"][bar]
    if t["inst"] == "drums":
        hz = sorted(DRUM_HZ.get(r, 440) for r in t["rows"] if b[r][step] != "-")
        return [(hz[0], hz[-1])] if hz else []
    bass = t["inst"] == "bass"
    base = BASS_MIDI if bass else GUITAR_MIDI
    up = 12 * (octave + (1 if bass else 0))
    first, last = [], []
    for st, row, tok in b["n"]:
        if st != step or row >= len(base):
            continue
        fr = frets(tok)
        if fr:
            first.append(theory.midi_hz(base[row] + up + fr[0]))
            last.append(theory.midi_hz(base[row] + up + fr[-1]))
    if not first:
        return []
    out = [(min(first), max(first))]
    if last != first:
        out.append((min(last), max(last)))
    return out
