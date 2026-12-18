# Example songs, added to the song list from Settings (or by tools/card.py). Loaded
# only while they are being added. Chords are written inline: "A[G]mazing grace"
# puts a G over the m. Lines stay under 39 characters so the chart never wraps them.
from spad import tabs

# (title, key, mode, tempo, time, sections, playing order, tabs)
#   section: (type, label, lines)
#   guitar tab: ("guitar", name, steps per bar, bars); a bar is one cell per step,
#     "." = rest, else string row (0 = high e) then fret: "13" = B string, fret 3
#   drum tab: ("drums", name, steps per bar, bars); a bar is (HH, SD, BD) rows
SONGS = (
    ("Amazing Grace", "G", "major", 80, "3/4", (
        ("verse", "Verse 1", (
            "A[G]mazing grace, how [C]sweet the [G]sound",
            "That saved a wretch like [D]me",
            "I [G]once was lost, but [C]now am [G]found",
            "Was [Em]blind, but [D]now I [G]see")),
        ("verse", "Verse 2", (
            "The [G]Lord has promised [C]good to [G]me",
            "His word my hope se[D]cures",
            "He [G]will my shield and [C]portion [G]be",
            "As [Em]long as [D]life en[G]dures")),
    ), (0, 1, 0), (
        ("guitar", "Melody", 6, (
            ". . . . 30 .", "20 . . . 10 20", "10 . . . 22 .", "20 . . . 32 .",
            "30 . . . 30 .", "20 . . . 10 20", "10 . . . 22 .", "13 . . . . .",
            "13 . . . 10 .", "13 . . 10 13 10", "20 . . . 30 .", "32 . . 20 20 32",
            "30 . . . 30 .", "20 . . . 10 20", "10 . . . 22 .", "20 . . . . .")),
    )),
    ("Auld Lang Syne", "C", "major", 92, "4/4", (
        ("verse", "Verse", (
            "Should [C]auld acquaintance [G]be forgot",
            "And [C]never brought to [F]mind",
            "Should [C]auld acquaintance [G]be forgot",
            "And [F]days of [G]auld lang [C]syne")),
        ("chorus", "Chorus", (
            "For [C]auld lang [G]syne, my dear",
            "For [C]auld lang [F]syne",
            "We'll [C]take a cup of [G]kindness yet",
            "For [F]auld [G]lang [C]syne")),
    ), (0, 1), ()),
    ("Drunken Sailor", "D", "minor", 108, "2/4", (
        ("verse", "Verse 1", (
            "[Dm]What shall we do with a drunken sailor",
            "[C]What shall we do with a drunken sailor",
            "[Dm]What shall we do with a drunken sailor",
            "[C]Early in the [Dm]morning")),
        ("chorus", "Chorus", (
            "[Dm]Way hay and up she rises",
            "[C]Way hay and up she rises",
            "[Dm]Way hay and up she rises",
            "[C]Early in the [Dm]morning")),
        ("verse", "Verse 2", (
            "[Dm]Shave his belly with a rusty razor",
            "[C]Shave his belly with a rusty razor",
            "[Dm]Shave his belly with a rusty razor",
            "[C]Early in the [Dm]morning")),
        ("verse", "Verse 3", (
            "[Dm]Put him in a longboat till he's sober",
            "[C]Put him in a longboat till he's sober",
            "[Dm]Put him in a longboat till he's sober",
            "[C]Early in the [Dm]morning")),
    ), (0, 1, 2, 1, 3, 1), (
        ("drums", "Beat", 8, (
            ("x-x-x-x-", "----o---", "o-----o-"),
            ("x-x-x-x-", "----o---", "o--o--o-"))),
    )),
    ("Greensleeves", "A", "minor", 144, "6/8", (
        ("verse", "Verse", (
            "A[Am]las, my love, you [G]do me wrong",
            "To [F]cast me off dis[E]courteously",
            "For [Am]I have loved you [G]well and long",
            "De[F]lighting [E]in your [Am]company")),
        ("chorus", "Chorus", (
            "[C]Greensleeves was [G]all my joy",
            "[Am]Greensleeves was [E]my delight",
            "[C]Greensleeves was my [G]heart of gold",
            "And [Am]who but my [E]lady Green[Am]sleeves")),
    ), (0, 1), ()),
    ("Wayfaring Stranger", "E", "minor", 72, "4/4", (
        ("verse", "Verse", (
            "I am a [Em]poor wayfaring stranger",
            "Traveling [Am]through this world of [Em]woe",
            "There's no [Em]sickness, toil nor danger",
            "In that bright [Am]land to which I [Em]go")),
        ("chorus", "Chorus", (
            "I'm [C]going there to see my [G]father",
            "I'm [C]going there no more to [B7]roam",
            "I'm [Em]only going over Jordan",
            "I'm [Am]only going over [Em]home")),
    ), (0, 1), ()),
)


def parse(s):
    """'A[G]mazing' -> {'t': 'Amazing', 'c': [[1, 'G']]} (the app's lyric line)."""
    text = ""
    chords = []
    i = 0
    while i < len(s):
        if s[i] == "[":
            j = s.find("]", i)
            chords.append([len(text), s[i + 1:j]])
            i = j + 1
        else:
            text += s[i]
            i += 1
    return {"t": text, "c": chords}


def make_tab(inst, name, steps, bars):
    if inst == "drums":
        rows = list(tabs.DRUM_DEFAULT)
        return {"inst": "drums", "name": name, "steps": steps, "rows": rows,
                "bars": [dict(zip(rows, b)) for b in bars]}
    out = []
    for b in bars:
        cells = b.split(" ")
        out.append({"n": [[st, int(c[0]), c[1:]] for st, c in enumerate(cells) if c != "."]})
    return {"inst": inst, "name": name, "steps": steps, "strings": len(tabs.GUITAR),
            "tuning": list(tabs.GUITAR), "bars": out}


def add(store):
    """Add every example whose title is not in the song list yet. Returns how many."""
    have = [e["t"] for e in store.index()]
    n = 0
    for title, key, mode, tempo, sig, secs, order, tabz in SONGS:
        if title in have:
            continue
        song = store.new_song(title, key, mode)
        song["tempo"] = tempo
        song["time"] = sig
        ids = []
        for typ, label, lines in secs:
            sec = store.new_section(song, typ)
            sec["label"] = label
            sec["lines"] = [parse(ln) for ln in lines]
            store.save_section(song["id"], sec)
            ids.append(sec["id"])
        song["order"] = [ids[i] for i in order]
        for t in tabz:
            store.new_tab(song, make_tab(*t))
        store.save_song(song)
        n += 1
    return n
