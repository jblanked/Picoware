# Guitar chord shapes (standard tuning). Pure logic so host tests can check that
# every shape really sounds the chord it claims. A shape is 6 frets, low E first;
# -1 = string not played, 0 = open string.
from spad import theory

TUNING = (4, 9, 2, 7, 11, 4)  # E A D G B E as pitch classes
TONES = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "maj7": (0, 4, 7, 11),
         "m7": (0, 3, 7, 10), "dim": (0, 3, 6), "m7b5": (0, 3, 6, 10)}
# Movable shapes: offsets from the barre fret. E form = root on the low E string,
# A form = root on the A string.
E_FORM = {"": (0, 2, 2, 1, 0, 0), "m": (0, 2, 2, 0, 0, 0), "7": (0, 2, 0, 1, 0, 0),
          "maj7": (0, 2, 1, 1, 0, 0), "m7": (0, 2, 0, 0, 0, 0),
          "dim": (0, 1, 2, 0, -1, -1), "m7b5": (0, 1, 0, 0, -1, -1)}
A_FORM = {"": (-1, 0, 2, 2, 2, 0), "m": (-1, 0, 2, 2, 1, 0), "7": (-1, 0, 2, 0, 2, 0),
          "maj7": (-1, 0, 2, 1, 2, 0), "m7": (-1, 0, 2, 0, 1, 0),
          "dim": (-1, 0, 1, 2, 1, -1), "m7b5": (-1, 0, 1, 0, 1, -1)}
# Familiar open-position shapes that the movable forms would not find.
OPEN = {
    "C": (-1, 3, 2, 0, 1, 0), "D": (-1, -1, 0, 2, 3, 2), "G": (3, 2, 0, 0, 0, 3),
    "Dm": (-1, -1, 0, 2, 3, 1), "C7": (-1, 3, 2, 3, 1, 0), "D7": (-1, -1, 0, 2, 1, 2),
    "G7": (3, 2, 0, 0, 0, 1), "B7": (-1, 2, 1, 2, 0, 2), "Cmaj7": (-1, 3, 2, 0, 0, 0),
    "Dmaj7": (-1, -1, 0, 2, 2, 2), "Gmaj7": (3, 2, 0, 0, 0, 2), "Fmaj7": (-1, -1, 3, 2, 1, 0),
    "Dm7": (-1, -1, 0, 2, 1, 1),
}


OPEN_MIDI = (40, 45, 50, 55, 59, 64)  # E2 A2 D3 G3 B3 E4


def voicings(chord):
    """Every shape we know for a chord, most familiar first: the open shape if there
    is one, then the two movable forms (lower on the neck first). [] if unknown."""
    root, qual, _bass = theory.split_chord(chord)
    r = theory.note_index(root)
    if r < 0 or qual not in TONES:
        return []
    out = []
    for name in (chord, theory.note_name(r) + qual, theory.note_name(r, True) + qual):
        if name in OPEN and OPEN[name] not in out:
            out.append(OPEN[name])
    fe, fa = (r - 4) % 12, (r - 9) % 12
    forms = [(E_FORM, fe), (A_FORM, fa)]
    if fa < fe:
        forms.reverse()
    for form, fret in forms:
        s = tuple(-1 if o < 0 else o + fret for o in form[qual])
        if s not in out:
            out.append(s)
    return out


def shape(chord):
    """'F#m7' -> 6 frets (low E first), or None if the chord type is unknown."""
    v = voicings(chord)
    return v[0] if v else None


def freqs(frets, octave=1):
    """Hz of each played string, low to high. Raised an octave by default so the
    PicoCalc's small speakers can carry the low strings."""
    return [theory.midi_hz(OPEN_MIDI[i] + f + 12 * octave) for i, f in enumerate(frets) if f >= 0]


def stem(frets):
    """File name (no extension) of a shape's strum sound: 's' + one character per
    string, 'x' for a string that is not played. (3,2,0,0,0,3) -> 's320003'."""
    return "s" + "".join("x" if f < 0 else "0123456789abcdefghijklmnop"[f] for f in frets)


def notes(frets):
    """Pitch classes a shape sounds, low string first."""
    return [(TUNING[i] + f) % 12 for i, f in enumerate(frets) if f >= 0]


def window(frets):
    """First fret to draw: 1 for open-position chords, else the lowest fretted one."""
    used = [f for f in frets if f > 0]
    if not used or max(used) <= 4:
        return 1
    return min(used)


def label(frets):
    """'x32010' style fingering text."""
    return " ".join("x" if f < 0 else str(f) for f in frets)
