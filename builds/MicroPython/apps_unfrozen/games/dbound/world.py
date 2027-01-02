# dbound/world.py - overworld state and rules (pure Python, host-testable).
# Gen-1 feel: tap a new direction to turn, tap again to walk; scrub tiles roll a wild
# encounter each step (rate/256); trainers spot you along their line of sight.
from dbound import data, talk
from dbound.book import Book
from dbound.mon import Mon, team

DIRS = {"up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)}
HEAL_SPOT = ("Clinic", 4, 3, "up")
PARTY_MAX = 6
BOX_MAX = 20                    # storage terminal capacity (one Gen-1 box)
SAVE_V = 3                      # save format: v1 = v1.0.x, v2 adds play time and counters,
                                # v3 adds karma, reputation and the New Game+ legacy
NG_LEVELS = 2                   # New Game+: wild and trainer critters gain 2 levels per cycle...
NG_LEVELS_MAX = 6               # ...up to 6
PAST_KEYS = ("win", "lose", "caught", "trainer", "wild")    # counters a run leaves to the next
NO_MAP = ["The road ahead can't be", "read from the card."]
HOUR_STEPS = 100                # a quarter of the day (hour: 0 morning, 1 noon, 2 evening, 3 night)
SKY_STEPS = 60                  # the weather (sky) turns this often, in steps; eight turns are a round
STORM_RADIO = ["Radio: Storm in the", "hills. Keep out of the", "low water. Get inside."]
STORM_SIGNS = ["Thunder, in the hills.", "The creek will rise."]
SHY_LEVELS = 10                 # wild ones this far below the critter in front keep away (timid)
TIMID = ["Something small looks at", "your critter, and turns", "round. Weak wild ones", "keep away from a strong", "one in front."]
WATER = 60                      # steps a courier's water lasts in open desert (three times that
                                # with a canteen); shade, or any map that isn't "dry", fills it up
WATER_LOW = ["Water's running low.", "Find some shade, soon."]
WATER_OUT = ["The water's gone. Your", "critters can't go far", "like this. Get to shade."]
GREY_EVERY = 8                  # fights between two visits of the Grey Coat, at the least
GREY_GONE = ["Whoever that was is gone.", "The grass isn't bent."]
DARK = ["It's too dark to go on", "without a lamp."]

# ---------------------------------------------------------------- maps (maps.txt on the card)
# The maps are not part of the program: each is a block of maps.txt (book.py), read and parsed
# when you walk in, and only the newest one is kept. docs/AUTHORING.md lists the lines of a block.
MAPBOOK = Book("maps.txt")
_card = None                    # the storage the maps are read from (mount)
_held = (None, None)            # the last map read: (name, its dict)


def mount(card):
    """Say where the maps come from: the app's SD card, or a book.FileCard on a desktop."""
    global _card, _held
    _card, _held = card, (None, None)
    MAPBOOK.forget()
    if not data.LEARN:
        try:
            data.learn(Book("learn.txt").block(card, "learn") or ())
        except Exception:               # (a misread: NEW GAME and CONTINUE try again, app.begin)
            pass


def get_map(name):
    """The map's dict (parse_map), or None when the card can't give us that map right now."""
    global _held
    if _held[0] != name:
        try:
            m = parse_map(MAPBOOK.block(_card, name))
        except Exception:
            return None
        _held = (name, m)
    return _held[1]


def all_maps():
    """Every map by name. Tools and tests only: the game itself holds one map at a time."""
    return {k: parse_map(MAPBOOK.block(_card, k)) for k in MAPBOOK.ids(_card)}


def _nm(s):
    return s.replace("_", " ")          # names inside a line write a space as _


def _lines(v):
    return [t.strip() for t in v.split("|")]


def parse_map(ls):
    """A map's block (book.py lines) -> the dict the game walks on: rows, rate, wild [(weight %,
    species, level)], warps {(x, y): (map, x, y, face(, needs, lines))}, npcs [dict], signs
    {(x, y): [lines]}, items {(x, y): item} and, when the block has them, music, border, indoor,
    terminal, flood, gas, dry, wild_post with its condition wild_if, notes {(x, y): note id} and locks
    {(x, y): [0, 0, 0, 0, needs, lines, open tile]} (laid out like a gated warp). Raises on a
    line it doesn't know (tools/map_check.py says which)."""
    m = {"rows": [], "rate": 0, "wild": [], "warps": {}, "npcs": [], "signs": {}, "items": {}}
    wild = m["wild"]
    cur = None                  # what the next indented lines add to: an npc (dict), a warp
    for ln in ls:               # (list) or a sign (its cell)
        if ln[:1] == "|":
            m["rows"].append(ln[1:])
            continue
        k, _, v = ln.partition(" ")
        v = v.strip()
        a = v.split()
        if k == "npc":
            cur = {"id": a[0], "x": int(a[1]), "y": int(a[2]), "face": a[3], "look": a[4],
                   "name": " ".join(a[5:])}
            m["npcs"].append(cur)
        elif k == "warp":
            cur = [_nm(a[2]), int(a[3]), int(a[4]), a[5]]
            m["warps"][(int(a[0]), int(a[1]))] = cur
        elif k == "lock":                   # an "L" tile: shut until its needs holds
            cur = m.setdefault("locks", {})[(int(a[0]), int(a[1]))] = [0, 0, 0, 0, "", ["It's locked."], "D"]
        elif k in ("gate", "lever"):        # gate: open while its condition holds. lever: turns its flags over
            m.setdefault(k + "s", {})[(int(a[0]), int(a[1]))] = " ".join(a[2:])
        elif k == "sign":
            cur = (int(a[0]), int(a[1]))
            m["signs"][cur] = _lines(v.split(" ", 2)[2])
        elif k == "item":
            m["items"][(int(a[0]), int(a[1]))] = _nm(a[2])
        elif k == "wild":
            wild.append((int(a[0]), _nm(a[1]), int(a[2])))
        elif k == "wildif":                 # the wild lines after it replace the table when it holds
            m["wild_if"] = v
            wild = m["wild_post"] = []
        elif k == "den":                    # the tiles wild critters are met on, instead of scrub,
            m[k] = (a[0], " ".join(a[1:]) or "dark")    # and the words for it ("out of the <dark>")
        elif k in ("music", "border", "terminal", "flood", "gas"):  # terminal: the list in talk.txt its
            m[k] = v                        # P tiles open. flood, gas: conditions (load_map, bad_air)
        elif k == "rate":
            m[k] = int(v)
        elif k in ("indoor", "dry"):        # dry: open desert, where water runs down
            m[k] = True
        elif k == "note" and type(cur) is tuple:    # the Field Note a sign hands out
            m.setdefault("notes", {})[cur] = v
        elif k in ("needs", "says") and type(cur) is list:      # a gated warp, or a lock
            if len(cur) < 6:
                cur += ["", ["..."]]
            cur[4 if k == "needs" else 5] = v if k == "needs" else _lines(v)
        elif k == "open" and type(cur) is list and len(cur) > 6:    # the tile an open lock becomes
            cur[6] = v
        elif type(cur) is not dict:
            raise ValueError("not a map line: " + ln)
        elif k in ("sight", "reward", "patrol", "roam", "level"):   # patrol: paces that many cells and back
                                                    # level: what a boss takes (warned)
            cur[k] = int(v)
        elif k in ("role", "flag", "won", "lost", "caught", "if", "note", "mark", "back"):
            cur[k] = v
        elif k in ("talk", "before", "after"):      # "@tree" in talk.txt, or plain lines
            cur[k] = v[1:] if v[:1] == "@" else _lines(v)
        elif k == "at":                             # where they are at one hour of the day
            cur.setdefault(k, []).append((int(a[0]), int(a[1]), int(a[2]), a[3]))
        elif k == "bark":                           # the line said on the map before a tree opens
            cur[k] = _lines(v)
        elif k in ("team", "critter"):              # after a "back" line: who they come back with
            if k == "critter":                      # a wild critter stands here, not a person:
                cur["wild"] = True                  # it waits to be faced unless it has a sight line
                cur.setdefault("sight", 0)
            cur.setdefault("team2" if "back" in cur else "team", []).append(
                (_nm(a[0]), int(a[1])) + (([_nm(x) for x in a[2:]],) if a[2:] else ()))
        elif k == "rule":                           # the ground they fight on (battle.RULES), while the
            cur[k] = (a[0], " ".join(a[1:]))        # condition after it holds
        elif k == "heals":
            cur[k] = (_nm(a[0]), int(a[1]))
        elif k == "stock":
            cur[k] = tuple(_nm(x) for x in a)
        elif k in ("boss", "crew"):         # crew: they fight with your last run's party (New Game+)
            cur[k] = True
        else:
            raise ValueError("not a map line: " + ln)
    if not m["rows"]:
        raise ValueError("a map without rows")
    w = m["warps"]
    for k in w:
        w[k] = tuple(w[k])
    return m


class Rng:
    def __init__(self, seed=0x2F6E2B1):
        self.s = seed & 0x7FFFFFFF

    def __call__(self, n):
        self.s = (self.s * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.s >> 8) % n


class Flags:
    """World.flags: what was done, met and found, by name, like a set. Somebody who has done nearly all of
    it has a thousand names, and as strings of their own they took 40 KB and left the PicoCalc no free
    memory in one piece: a late save would not load. Here they lie in 32 strings, "\nname\nname\n"."""
    def __init__(self, names=()):
        self.b = [""] * 32
        self.update(names)

    def __contains__(self, f):
        return "\n" + f + "\n" in self.b[hash(f) & 31]

    def add(self, f):
        if f not in self:
            i = hash(f) & 31
            self.b[i] = (self.b[i] or "\n") + f + "\n"

    def discard(self, f):
        i = hash(f) & 31
        self.b[i] = self.b[i].replace("\n" + f + "\n", "\n")

    def update(self, names):
        for f in names:
            self.add(f)

    def __iter__(self):
        for b in self.b:
            for f in b.split("\n"):
                if f:
                    yield f

    def __len__(self):
        return self.tally("") - 32 + self.b.count("")

    def tally(self, pre):
        """How many names start with pre."""
        return sum(b.count("\n" + pre) for b in self.b)


def migrate(d):
    """Bring a save dict from any older format up to SAVE_V, one version at a time. A version that
    renames a map, species, move, item or npc id rewrites the old names here ("map", the names
    inside "party" and "box", the "bag" keys, and the "item:<map>:x:y" and "beat:<id>" flags)."""
    if d.get("v", 1) < 2:           # v1 (v1.0.x): no play time and no counters yet
        d.setdefault("t", 0)
        d.setdefault("n", {})
    if d.get("v", 1) < 3 and "beat:volta" in d.get("flags", ()) and "end" not in d["flags"]:
        d["flags"] = Flags(d["flags"])
        d["flags"].add("end")       # v2 (v1.1.2): beating Volta was the ending
    n = d.get("n")
    if d.get("v", 1) < 3 and type(n) is dict and "trainer" in n:
        # v2 counted the fights with trainers, not the tries a boss took. A fight that wasn't won was
        f = d.get("flags", ())      # lost, so a boss beaten back then took at most one try more than those
        k = int(n["trainer"]) - len([x for x in f if x[:5] == "beat:"])
        for b in ("vex", "volta"):
            if "beat:" + b in f and "tier:" + b not in n and "lost:" + b not in n:
                n["tier:" + b] = max(1, min(3, 1 + k))
    h = d.get("heal")
    if d.get("v", 1) < 3 and type(h) is list and h[:1] == ["Hillsboro"]:
        d["heal"] = ["Hillsboro Clinic", 5, 3, "up"]  # v2: Hillsboro's medic healed in the street. The
    return d                                        # clinic has a room now: such a save wakes in it


class World:
    def __init__(self, seed=0x2F6E2B1):
        self.rnd = Rng(seed)
        self.party = []             # (the Grey Coat only watches a map somebody walks on)
        self.storage = []
        self.bag = {}
        self.caps = data.START_CAPS
        self.flags = Flags()
        self.steps = 0
        self.play_ms = 0
        self.stats = {}             # counters: battles, wins, catches, items used, ... (save "n")
        self.karma = 0              # good and bad deeds (save "k")
        self.rep = {}               # faction -> standing (save "rep"), data.FACTIONS
        self.ng = 0                 # New Game+ cycle: 0 on the first run (save "ng")
        self.past = {}              # the last run's numbers, for New Game+ (save "pa")
        self.crew = []              # and its last party: (species, level, [moves]) (save "crew")
        self.com = {}               # the communes (commune.py says what the numbers are, save "com")
        self.peace = self.easy = False      # CHEATS (menus.py), never saved: walk past everyone; win
        self.cheated = False        # a cheat changed this game, and the save on the card has none yet
        self.tail = None            # the drifter on your trail (drifter.py), while one is near
        self.told = {}              # boss -> your best level when word reached you what they take (warned)
        self.moved = ""             # set by from_dict when the saved position was no longer valid
        self.heal = HEAL_SPOT       # where a blackout wakes you: the last clinic that healed you
        self.load_map(*data.START)

    def count(self, key, n=1):
        self.stats[key] = self.stats.get(key, 0) + n

    # ------------------------------------------------------------ maps
    def load_map(self, name, x, y, face):
        m = get_map(name)
        if m is None:
            raise ValueError("map %s can't be read" % name)
        self.map = name
        self.m = m
        self.w, self.h = len(m["rows"][0]), len(m["rows"])
        self.px, self.py, self.face = x, y, face
        self.dry = None                 # the last dry cell under your boots, where a flood drags you
        if "dry" not in m:
            self.stats.pop("water", None)
        self.lay(False)
        self.weather()                  # (never into water: a save made on low ground loads dry)
        self.npcs = []
        for n in self.m["npcs"]:
            if not talk.test(self, n.get("if", "")):    # some people only show up later, or in NG+
                continue
            n = dict(n)
            if "back" in n and ("beat:" + n["id"]) in self.flags and talk.test(self, n["back"]):
                n["again"] = True               # beaten, and back for one more fight this visit
            if not ("wild" in n and (self.beaten(n) or (n["x"], n["y"]) == (x, y))):
                self.npcs.append(n)             # (a wild critter that was beaten or snared is gone,
                                                # and one that is back never lands on top of you)

        h = self.hour()
        for n in self.npcs:
            for e in n.get("at", ()):
                if e[0] == h and self.free(e[1], e[2]):
                    n["x"], n["y"], n["face"] = e[1:]
            n["home"] = (n["x"], n["y"])
        self.grey_watch()
        if self.tail and not self.wild():
            self.tail.drop()

    def wild(self):
        """Open country: no roof, and wild critters about."""
        return "indoor" not in self.m and self.m["rate"] > 0

    def shadow(self):
        """Every so often, once Vex is beaten, a drifter follows you and asks for a fight. Their file is
        loaded only while one is about (drifter.py). -> events"""
        mark = ("mark:" + self.map) in self.flags       # a contract of the Courier Office leads here
        if self.tail:
            if self.tail.mark == mark:
                return self.tail.step()
            self.tail.drop()
        if (mark or "boss" in self.flags) and self.wild() and self.lead_alive():
            at = self.stats.setdefault("drift:next", self.steps + 150)
            if self.steps >= at or mark:
                try:
                    if mark:
                        from dbound.drifter import Mark
                        self.tail = Mark(self, _card)
                    else:
                        from dbound.drifter import Drifter
                        self.tail = Drifter(self)
                except MemoryError:
                    self.stats["drift:next"] = self.steps + 150
        return []

    # ------------------------------------------------------------ the Grey Coat
    def fights(self):
        return self.stats.get("wild", 0) + self.stats.get("trainer", 0)

    def grey_luck(self):
        """How likely (of 256, a turn that goes badly) the Grey Coat steps into the next fight. They
        need to have watched you a while, never come twice running, and like a good heart."""
        if self.fights() < 5 or self.fights() - self.stats.get("grey:at", -99) < GREY_EVERY:
            return 0
        return 48 if self.karma >= 4 else 16 if self.karma <= -4 else 32

    def grey_watch(self):
        """On the open road, about one visit in ten, somebody in a grey coat stands off at the edge of
        sight. (Drawn from the steps walked, not from the dice: nothing else in a run shifts.)"""
        k = self.steps * 7 + self.px * 5 + self.py
        if self.stats.get("win", 0) < 5 or "indoor" in self.m or not self.m["rate"] or k % 10:
            return
        for dx, dy in ((4, -2), (-4, -2), (4, 2), (-4, 2), (3, -3), (-3, 3), (0, -4), (0, 4)):
            x, y = self.px + dx, self.py + dy
            if self.free(x, y):
                self.npcs.append({"id": "grey", "x": x, "y": y, "face": "left" if dx > 0 else "right" if dx else
                                  "down" if dy < 0 else "up", "look": "grey", "name": "Grey Coat", "shy": 14})
                return

    def free(self, x, y):
        """A cell somebody who moves by themselves may stand on: open, dry, and no way out."""
        return not self.blocked(x, y) and (x, y) != (self.px, self.py) and (x, y) not in self.m["warps"] \
            and self.tile(x, y) not in ":gwD"

    def shy(self):
        """The Grey Coat keeps their distance: every step you take they take one away from you, and
        when they can't, or have seen enough, they are gone. -> events"""
        for n in self.npcs:
            if "shy" in n:
                break
        else:
            return []
        n["shy"] -= 1

        def off(x, y):
            return abs(x - self.px) + abs(y - self.py)
        far = off(n["x"], n["y"])
        if far <= 4 and n["shy"] > 0:
            best = None
            for f in DIRS:
                x, y = n["x"] + DIRS[f][0], n["y"] + DIRS[f][1]
                if off(x, y) > (best[0] if best else far) and self.free(x, y):
                    best = (off(x, y), x, y, f)
            if best:
                far, n["x"], n["y"], n["face"] = best
        if far > 2 and n["shy"] > 0:
            return []
        self.npcs.remove(n)
        if self.stats.get("grey:seen", 0):
            self.count("grey:seen")
            return []
        self.count("grey:seen")
        return [("text", GREY_GONE)]

    def lay(self, wet):
        """This visit's own rows: a lock you opened shows as open, and in a flood (wet) the low
        ground is water."""
        self.wet = wet
        self.rows = list(self.m["rows"])
        for (x, y), lk in self.m.get("locks", {}).items():
            if ("open:%s:%d:%d" % (self.map, x, y)) in self.flags:
                self.set_tile(x, y, lk[6])
        for (x, y), c in self.m.get("gates", {}).items():
            self.set_tile(x, y, "h" if talk.test(self, c) else "G")
        if wet:
            self.rows = [r.replace("w", "~") for r in self.rows]

    def weather(self):
        """Does the low ground of this map flood or fall dry now? -> True when the water came while
        you stood in it: it has dragged you back to the last dry cell you stood on."""
        if "flood" not in self.m:
            return False
        low = self.tile(self.px, self.py) == "w"
        if not low:
            self.dry = (self.px, self.py)
        wet = talk.test(self, self.m["flood"])
        if wet == self.wet or (wet and self.dry is None):
            return False
        self.lay(wet)
        if low and wet:
            self.px, self.py = self.dry
            self.swept()
        return low and wet

    def sky(self):
        """0 clear, 1 clouds over the hills (a warning), 2 a storm. It follows the steps walked, once
        storm season has begun (the flag "storms")."""
        if "storms" not in self.flags:
            return 0
        return (0, 0, 0, 0, 0, 1, 2, 2)[self.steps // SKY_STEPS % 8]

    def hour(self):
        """The time of day, in quarters, by the steps walked: 0 morning, 1 noon, 2 evening, 3 night."""
        return self.steps // HOUR_STEPS % 4

    def bad_air(self, x, y):
        """Is there gas on this cell? (tile "g", while the map's "gas" condition holds)"""
        return self.tile(x, y) == "g" and talk.test(self, self.m.get("gas", ""))

    def water(self):
        """What is left of the courier's water, 0 to 100 (%), or None where it doesn't run down."""
        if "dry" not in self.m:
            return None
        full = WATER * 3 if self.bag.get("Canteen", 0) else WATER
        return max(0, 100 - self.stats.get("water", 0) * 100 // full)

    def thirst(self):
        """One more step in open desert. -> events."""
        if "dry" not in self.m:
            return []
        n = self.stats["water"] = self.stats.get("water", 0) + 1
        full = WATER * 3 if self.bag.get("Canteen", 0) else WATER
        if n == full - 15:
            return [("text", WATER_LOW)]
        if n < full or (n - full) % 6:
            return []
        ev = []
        if n == full:
            self.count("thirst")
            ev = [("text", WATER_OUT)]
        for m in self.party:
            if m.hp > 1:
                m.hp = max(1, m.hp - max(1, m.maxhp // 16))
        return [("poison",)] + ev

    def kit(self):
        """The go-bag: how many kinds of kept items (data.ITEMS, kind "kit") are carried."""
        return sum(1 for it, n in self.bag.items() if n > 0 and data.ITEMS[it][1] == "kit")

    def hurt(self):
        """A hazard: every critter with you loses a quarter of its HP (an eighth with three or more
        things in the go-bag), and never its last one."""
        k = 8 if self.kit() >= 3 else 4
        for m in self.party:
            if m.hp > 1:
                m.hp = max(1, m.hp - max(1, m.maxhp // k))

    def swept(self):
        self.count("flood:swept")
        self.hurt()

    def pass_by(self, tid):
        """Trainer or boss tid is settled without a fight (the effect pass.<tid>): beaten, with the
        tier their lost fights gave them. A wild one goes away at once."""
        for n in list(self.npcs):
            if n["id"] == tid:
                if n.get("flag"):
                    self.flags.add(n["flag"])
                if n.get("wild"):
                    self.npcs.remove(n)
        if ("beat:" + tid) not in self.flags:
            self.stats["tier:" + tid] = min(3, self.stats.get("lost:" + tid, 0) + 1)
            self.flags.update(("beat:" + tid, "passed:" + tid))

    def tile(self, x, y):
        if x < 0 or y < 0 or x >= self.w or y >= self.h:
            return "#"
        return self.rows[y][x]

    def set_tile(self, x, y, ch):
        r = self.rows[y]
        self.rows[y] = r[:x] + ch + r[x + 1:]

    def try_lock(self, x, y):
        """Push at the lock at (x, y): None when nothing is locked there, its lines while it
        stays shut, or [] when it gives way. Then it is open for good (the flag
        open:<map>:<x>:<y>), whatever becomes of what it needed. One on any other tile than "L" is a
        hidden door: a wall like the rest until its needs holds, and its lines say how it opens."""
        lk = self.m.get("locks", {}).get((x, y))
        f = "open:%s:%d:%d" % (self.map, x, y)
        if not lk or f in self.flags:
            return None
        plain = self.tile(x, y) == "L"
        if not self.allows(lk[4]):
            return lk[5] if plain else None
        self.flags.add(f)
        self.set_tile(x, y, lk[6])
        return [] if plain else lk[5]

    def npc_at(self, x, y):
        for n in self.npcs:
            if n["x"] == x and n["y"] == y:
                return n
        return None

    def item_at(self, x, y):
        it = self.m["items"].get((x, y))
        if it and ("item:%s:%d:%d" % (self.map, x, y)) not in self.flags:
            return it
        return None

    def blocked(self, x, y):
        return (not data.TILES[self.tile(x, y)][1]) or self.npc_at(x, y) is not None \
            or self.item_at(x, y) is not None

    def facing_xy(self):
        dx, dy = DIRS[self.face]
        return self.px + dx, self.py + dy

    # ------------------------------------------------------------ movement
    def press(self, d):
        """A d-pad press: face that way and step. Keyboard keys arrive as single presses (no
        Game Boy hold-to-walk), so one press both turns and walks; pressing toward something
        solid just turns you to face it (to talk / read). Returns events."""
        turned = d != self.face
        self.face = d
        ev = self.walk()
        if turned and ev == [("bump",)]:
            return [("turn",)]
        return ev

    def walk(self):
        nx, ny = self.facing_xy()
        hop = self.tile(nx, ny) == " v<>"["udlr".find(self.face[0])]
        if hop:                 # a ledge, taken the way it drops: you land on the cell beyond it
            nx, ny = 2 * nx - self.px, 2 * ny - self.py
        warp = self.m["warps"].get((nx, ny))
        if warp and len(warp) > 4 and not self.allows(warp[4]):
            return [("text", warp[5])]
        lock = self.try_lock(nx, ny)
        if lock:
            return [("text", lock)]
        if self.tile(nx, ny) == ":" and "lamp" not in self.flags and self.tile(self.px, self.py) != ":":
            return [("text", DARK)]             # (someone already in the dark can always walk out)
        if self.wet and self.tile(nx, ny) == "~" and self.m["rows"][ny][nx] == "w":
            return [("flood",)]                 # the way across is under water: the screen asks
        if self.bad_air(nx, ny):                # one breath of it, and back out
            self.count("gas:in")
            self.hurt()
            return [("gas",)]
        n = self.npc_at(nx, ny)
        if n and "roam" in n:                   # push a stroller twice and they change places with you:
            n["push"] = n.get("push", 0) + 1    # nobody ever stands in the only way
            if n["push"] > 2:
                n["x"], n["y"], n["push"] = self.px, self.py, 0
        if self.blocked(nx, ny):
            return [("bump",)]
        if self.tile(nx, ny) == "i":            # ice: on you go, until something stops you
            nx, ny = self.slide(nx, ny)
            hop = True
        if warp and get_map(warp[0]) is None:       # the card can't give us the next map
            return [("text", NO_MAP)]
        near = self.smells()
        self.px, self.py = nx, ny
        self.steps += 1
        ev = [("sfx", "door")] if lock is not None else []      # (a lock that just gave way)
        ev.append(("hop", self.face) if hop else ("moved",))
        if warp:
            self.load_map(*warp[:4])
            ev.append(("warp", warp[0]))
            return ev + self.storm_warning() + self.warned()
        ev += self.poison_steps() + self.thirst()
        if self.smells() and not near and self.lead_alive():
            nose = next(m for m in self.party if not m.fainted)
            ev += [("sfx", "weak"), ("text", ["%s stops dead" % nose.species, "and won't go on."])]
        if self.weather():
            ev.append(("swept",))
            return ev
        ev += self.storm_warning()
        self.march()
        self.stroll()
        ev += self.shy()
        if self.peace:
            return ev
        spot = self.spotted()
        if spot:
            ev.append(spot)
            return ev
        tail = self.shadow()
        ev += tail
        if tail and tail[0][0] == "trainer":
            return ev
        if self.tile(nx, ny) in self.m.get("den", ",")[0] and self.party and self.m["rate"] and self.rnd(256) < self.m["rate"]:
            sp, lv = self.pick_wild()
            lv += self.ng_levels()
            if not self.timid(sp, lv):
                ev.append(("wild", sp, lv))
            elif not self.stats.get("shied"):
                ev.append(("text", TIMID))
                self.count("shied")
        return ev

    def slide(self, x, y):
        """Where a push the way you face ends, for somebody who just stepped on the ice at (x, y)."""
        dx, dy = DIRS[self.face]
        while self.tile(x, y) == "i" and not self.blocked(x + dx, y + dy) and (x + dx, y + dy) not in self.m["warps"]:
            x, y = x + dx, y + dy
        return x, y

    def timid(self, sp, lv):
        """A wild one far below the critter in front keeps away, unless you have none of its kind yet (or
        Bo waits for parts)."""
        lead = next((m.level for m in self.party if not m.fainted), 0)
        return lead >= lv + SHY_LEVELS and "own:" + sp in self.flags and not (
            "job:boparts" in self.flags and "done:boparts" not in self.flags)

    def warned(self):
        """Somebody walks in where a boss stands, too weak for them: word gets round what it takes. Once,
        and again when they come back two levels stronger and it still won't do. -> events"""
        best = max([m.level for m in self.party] or [99])
        for n in self.npcs:
            need = n.get("level", 0) + self.ng_levels()
            if "level" in n and not self.beaten(n) and best < need and best > self.told.get(n["id"], 0) + 1 and not self.peace:
                self.told[n["id"]] = best
                top = max(t[1] for t in n["team"]) + self.ng_levels()
                return [("text", ["Level %d is the strongest you'll meet here, and your best is level %d." % (top, best),
                                  "Couriers who won brought a few around level %d." % need],
                         ("WORD ON THE ROAD", n["name"], "", n["look"]))]
        return []

    def storm_warning(self):
        """What the step that turned the sky brings: the radio's word, or what the wash shows."""
        radio = self.bag.get("Radio", 0)
        if self.steps % SKY_STEPS == 0 and self.sky() == 1 and self.steps // SKY_STEPS % 8 == 5 \
                and ("flood" in self.m or radio):
            return [("sfx", "poison"), ("text", STORM_RADIO if radio else STORM_SIGNS)]
        return []

    def smells(self):
        """Bad air right beside you: your critter knows it before you do."""
        return "gas" in self.m and any(self.bad_air(self.px + dx, self.py + dy) for dx, dy in DIRS.values())

    def allows(self, needs):
        """A gated warp's requirement: any condition the dialogue knows (talk.py), such as
        "party>=1" (you have a critter), "beat:vex" (a flag) or "tier.vex>=2"."""
        return talk.test(self, needs)

    def poison_steps(self):
        """Gen-1: poisoned critters lose 1 HP every 4 steps outside battle (survive at 1)."""
        if self.steps % 4:
            return []
        hurt = False
        for m in self.party:
            if m.status == "poison" and m.hp > 1:
                m.hp -= 1
                hurt = True
                if m.hp == 1:
                    m.status = None
        return [("poison",)] if hurt else []

    def wild_table(self):
        """Some maps change once their condition holds ("wildif": Vex beaten, on the Flats)."""
        if "wild_post" in self.m and talk.test(self, self.m.get("wild_if", "boss")):
            return self.m["wild_post"]
        return self.m["wild"]

    def pick_wild(self):
        r = self.rnd(100)
        acc = 0
        table = self.wild_table()
        for w, sp, lv in table:
            acc += w
            if r < acc:
                return sp, lv
        w, sp, lv = table[-1]
        return sp, lv

    def make_wild(self, sp, lv):
        return Mon(sp, lv, self.rnd)

    # ------------------------------------------------------------ trainers
    def beaten(self, n):
        """Beaten, and not back: someone whose "back" line held when you walked in fights once
        more this visit (load_map marks them)."""
        return ("beat:" + n["id"]) in self.flags and "again" not in n

    def march(self):
        """Everyone on patrol takes a step when you do: so many cells the way they face, then a
        turn on the spot, then back. They wait for whatever is in the way, and stop once beaten."""
        for n in self.npcs:
            if "patrol" not in n or self.beaten(n):
                continue
            left = n.get("left", n["patrol"])
            if not left:
                n["face"] = {"up": "down", "down": "up", "left": "right", "right": "left"}[n["face"]]
                n["left"] = n["patrol"]
                continue
            dx, dy = DIRS[n["face"]]
            x, y = n["x"] + dx, n["y"] + dy
            if (x, y) != (self.px, self.py) and not self.blocked(x, y):
                n["x"], n["y"], n["left"] = x, y, left - 1

    def stroll(self):
        """Whoever has a "roam" line drifts about, so many cells round their spot at most: a step for
        every third of yours, or none. Come close and they stop and turn to you, or, if you are known
        for the wrong things, turn their back. (From the steps, not the dice, like grey_watch.)"""
        for n in self.npcs:
            if "roam" not in n:
                continue
            dx, dy = self.px - n["x"], self.py - n["y"]
            if abs(dx) + abs(dy) <= 2:
                if self.karma <= -4:
                    dx, dy = -dx, -dy
                n["face"] = ("right" if dx > 0 else "left") if abs(dx) > abs(dy) else "down" if dy > 0 else "up"
                continue
            k = (self.steps // 3 * 7 + n["x"] * 3 + n["y"] * 5 + len(n["name"])) % 6
            if self.steps % 3 or k > 3:
                continue
            f = ("up", "right", "down", "left")[k]
            x, y = n["x"] + DIRS[f][0], n["y"] + DIRS[f][1]
            if abs(x - n["home"][0]) + abs(y - n["home"][1]) <= n["roam"] and self.free(x, y):
                n["x"], n["y"], n["face"], n["push"] = x, y, f, 0

    def spotted(self):
        for n in self.npcs:
            if "team" not in n or self.beaten(n) or not self.party:
                continue
            dx, dy = DIRS[n["face"]]
            for k in range(1, n.get("sight", 3) + 1):
                x, y = n["x"] + dx * k, n["y"] + dy * k
                if (x, y) == (self.px, self.py):
                    # walk up to the player (fx/fy = where they started, for the walk-up animation)
                    n["fx"], n["fy"] = n["x"], n["y"]
                    n["x"], n["y"] = self.px - dx, self.py - dy
                    self.face = {"up": "down", "down": "up", "left": "right", "right": "left"}[n["face"]]
                    return ("trainer", n)
                if not data.TILES[self.tile(x, y)][1] or self.npc_at(x, y):
                    break
        return None

    def ng_levels(self):
        return min(NG_LEVELS_MAX, NG_LEVELS * self.ng)

    def trainer_team(self, n):
        if "crew" in n and self.crew:   # two levels up on the day you last walked with them
            return team([(s, min(100, lv + NG_LEVELS)) + ((mv,) if mv else ()) for s, lv, mv in self.crew], self.rnd)
        b = self.ng_levels()
        t = n["team2"] if "team2" in n and ("beat:" + n["id"]) in self.flags else n["team"]  # back again
        return team([(e[0], min(100, e[1] + b)) + tuple(e[2:]) for e in t] if b else t, self.rnd)

    def beat_trainer(self, n, caps, how="won"):
        """You won, or (how="caught") snared the wild critter that stood there. -> what their
        line asks of the screen: the jobs it moved along (talk.apply)."""
        if "drift" in n:
            return self.drifted(caps, True)
        if n.get("boss") and ("beat:" + n["id"]) not in self.flags:     # the tries a boss took, kept
            self.stats["tier:" + n["id"]] = min(3, self.stats.get("lost:" + n["id"], 0) + 1)   # for good
        self.flags.add("beat:" + n["id"])
        self.caps += caps
        if n.get("flag"):               # e.g. Vex's "boss": the Flats change and Doc's gifts start
            self.flags.add(n["flag"])
        ui = talk.apply(self, n.get(how, n.get("won", "")).split())     # reputation for the win
        n.pop("again", None)                                            # (maps.txt)
        if n.get("wild") and n in self.npcs:
            self.npcs.remove(n)         # a wild critter doesn't stay to talk
        return ui

    def lost_to(self, n):
        """A trainer beat you: counted per trainer ("lost:<id>"), for the ending and New Game+."""
        if "drift" in n:
            return self.drifted(0, False)
        self.count("lost:" + n["id"])
        return talk.apply(self, n.get("lost", "").split())

    def drifted(self, caps, won):
        """A fight with a drifter, or over a contract, is over: caps won, or 0."""
        self.caps += caps
        if self.tail:
            self.tail.done(won)
        elif won:
            self.stats["mark:won"] = 1      # (a contract: fight.leave_battle has the office pay)
        return ()

    def tier(self, tid):
        """How many tries the first win over trainer tid took: 1, 2 or 3 (three or more), and 0
        while they stand. The roads and messages after a boss open by it ("tier.vex>=2"). A win
        from before tiers were kept has only its count of losses to go by (migrate: v1.1.2)."""
        if ("beat:" + tid) not in self.flags:
            return 0
        return self.stats.get("tier:" + tid) or min(3, self.stats.get("lost:" + tid, 0) + 1)

    # ------------------------------------------------------------ karma, reputation, New Game+
    def karma_title(self):
        for k, title in data.KARMA_TITLES:
            if self.karma >= k:
                return title
        return data.KARMA_TITLES[-1][1]

    @staticmethod
    def rep_word(v):
        for k, word in data.REP_WORDS:
            if v >= k:
                return word
        return data.REP_WORDS[-1][1]

    def seal_legacy(self):
        """The ending was reached: mark the run finished (a NEW GAME+ can start from this save)."""
        self.flags.add("end")

    def new_game_plus(self, seed=1):
        """A fresh run that remembers this one: cycle + 1, this run's echo:<x> flags (and every
        past:<x> before them) become past:<x>, the numbers in PAST_KEYS plus karma, dex and notes
        go to .past, and Field Notes and the dex's "seen" marks carry over. Critters, items and
        caps don't."""
        w = World(seed)
        w.ng = self.ng + 1
        for f in self.flags:
            if f[:5] == "echo:":
                w.flags.add("past:" + f[5:])
            elif f[:5] in ("past:", "note:", "seen:"):
                w.flags.add(f)
        w.past = {k: self.stats.get(k, 0) for k in PAST_KEYS}
        w.past["karma"] = self.karma
        w.past["dex"] = talk.value(self, "dex")
        w.past["notes"] = talk.value(self, "notes")
        w.past["t"] = self.play_ms // 1000
        w.crew = [(m.species, m.level, list(m.moves)) for m in self.party]
        if "cheats" in self.stats:
            w.count("cheats")
        w.flags.add("again")            # its beginning is still to come (talk.txt, @again1 and on)
        w.load_map(*data.START)         # again, now that NG+-only people can show up
        return w

    # ------------------------------------------------------------ interaction (A button)
    def interact(self):
        x, y = self.facing_xy()
        if self.tile(x, y) == "C":                      # talk across a counter
            x, y = x + DIRS[self.face][0], y + DIRS[self.face][1]
        n = self.npc_at(x, y)
        if n:
            n["face"] = {"up": "down", "down": "up", "left": "right", "right": "left"}[self.face]
            role = n.get("role")
            if role == "doc":
                if not self.party:
                    return [("starter",)]
                return [("heal", n)]
            if role == "shop":
                return [("shop", n)]
            if "drift" in n or "team" in n and not self.beaten(n):
                return [("trainer", n)]
            said = n.get("after", ["..."]) if "team" in n else n.get("talk", ["..."])
            if isinstance(said, str):                   # a dialogue tree in talk.txt
                return [("tree", said, n)]
            ev = [("text", said, n)]
            if "note" in n:
                ev.append(("note", n["note"]))
            return ev
        if self.tile(x, y) == "P":
            return [("box",)]
        if self.tile(x, y) == "z":
            return [("rest",)]
        if self.tile(x, y) == "I":                      # a lever: its flags turn over, the gates follow
            for f in self.m["levers"][(x, y)].split():
                (self.flags.discard if f in self.flags else self.flags.add)(f)
            self.lay(self.wet)
            return [("sfx", "door")]
        lock = self.try_lock(x, y)
        if lock is not None:
            return [("text", lock)] if lock else [("sfx", "door")]
        sign = self.m["signs"].get((x, y))
        if sign:
            ev = [("text", sign)]
            nid = self.m.get("notes", {}).get((x, y))
            if nid:
                ev.append(("note", nid))
            return ev
        it = self.item_at(x, y)
        if it:
            self.flags.add("item:%s:%d:%d" % (self.map, x, y))
            if it.startswith("note:"):
                return [("sfx", "item"), ("text", ["Found a page of notes!"]), ("note", it[5:])]
            self.bag[it] = self.bag.get(it, 0) + 1
            return [("sfx", "item"), ("text", ["Found a %s!" % it])]
        return []

    # ------------------------------------------------------------ services
    def give_starter(self, species):
        m = Mon(species, 5 + self.ng_levels(), self.rnd)   # (New Game+: as far up as the road)
        self.party = [m]
        self.bag["Snare"] = self.bag.get("Snare", 0) + 5
        self.bag["Stim"] = self.bag.get("Stim", 0) + 2
        self.flags.add("starter")
        self.flags.add("echo:starter:" + species)     # New Game+ remembers who you chose first
        self.own(species)
        return m

    def join(self, species, level):
        """A critter comes along without a catch (the effect join.<Species>:<level>). "kin" is one of
        the kind that led your last run's party, as young as that level is."""
        if species == "kin":
            species = self.crew[0][0] if self.crew else data.STARTERS[self.rnd(3)]
            for sp in data.SPECIES:         # (back to the form it was hatched in)
                e = data.SPECIES[sp]
                if len(e) > 6 and e[6][1] == species:
                    species = sp
                    break
        self.flags.add("starter")           # (nobody without a critter: Doc has none to hand out)
        if self.room():
            self.add_caught(Mon(species, level + self.ng_levels(), self.rnd))

    # ---- critter log (the dex): seen in battle / caught
    def see(self, species):
        self.flags.add("seen:" + species)

    def own(self, species):
        self.flags.add("seen:" + species)
        self.flags.add("own:" + species)

    def dex_state(self, species):
        """0 = unknown, 1 = seen, 2 = caught."""
        if ("own:" + species) in self.flags:
            return 2
        return 1 if ("seen:" + species) in self.flags else 0

    # ---- field notes (track S.1): a found note is the flag "note:<id>"
    def has_note(self, nid):
        return ("note:" + nid) in self.flags

    def find_note(self, nid):
        """Add a note to the collection. True the first time, False if it was already there."""
        if self.has_note(nid):
            return False
        self.flags.add("note:" + nid)
        self.count("notes")
        return True

    def doc_note(self):
        """The note Doc hands out on this visit, or None: snakebite first once you've met a
        Rattler, then data.DOC_NOTES in order."""
        if ("seen:Rattler" in self.flags) and not self.has_note("snakebite"):
            return "snakebite"
        for nid in data.DOC_NOTES:
            if not self.has_note(nid):
                return nid
        return None

    def doc_gift(self):
        """After the boss, Doc finds homes for the starters you didn't pick, one per visit
        (1.5: every critter can be caught). -> species or None."""
        if "boss" not in self.flags:
            return None
        for sp in data.STARTERS:
            if ("own:" + sp) not in self.flags:
                return sp
        return None

    def heal_all(self):
        """Doc (or a blackout) heals every critter you own: the party and the box. Returns how
        many critters in the box needed it."""
        n = 0
        for m in self.storage:
            n += m.hp < m.maxhp or m.status is not None or m.pp != [data.MOVES[x][3] for x in m.moves]
            m.heal_full()
        for m in self.party:
            m.heal_full()
        return n

    def rest_here(self):
        """A clinic healed you: a blackout wakes you up here from now on."""
        self.heal = (self.map, self.px, self.py, self.face)

    def camp(self):
        """A rest spot on the road: the critters with you are healed. The box is the clinic's
        business, and a blackout still wakes you at the last clinic."""
        self.count("rest")
        self.stats.pop("water", None)
        for m in self.party:
            m.heal_full()

    def add_caught(self, m):
        self.own(m.species)
        if len(self.party) < PARTY_MAX:
            self.party.append(m)
            return "party"
        self.storage.append(m)
        return "storage"

    # ---- the storage box (the terminal in the clinic)
    def room(self):
        """Is there space for another catch, in the party or the box?"""
        return len(self.party) < PARTY_MAX or len(self.storage) < BOX_MAX

    def deposit(self, i):
        """Party -> box. Returns why not ("full", "last") or None when done. The party always
        keeps at least one critter that can still fight."""
        if len(self.storage) >= BOX_MAX:
            return "full"
        if not any(not m.fainted for j, m in enumerate(self.party) if j != i):
            return "last"
        self.storage.append(self.party.pop(i))
        return None

    def withdraw(self, i):
        """Box -> party. Returns "party" (it's full) or None when done."""
        if len(self.party) >= PARTY_MAX:
            return "party"
        self.party.append(self.storage.pop(i))
        return None

    def release(self, i):
        self.count("released")
        m = self.storage.pop(i)
        self.flags.add("echo:released:" + m.species)  # New Game+ remembers who you let go
        return m

    def buy(self, item, qty=1):
        price = data.ITEMS[item][0] * qty
        if price > self.caps:
            return False
        self.caps -= price
        self.bag[item] = self.bag.get(item, 0) + qty
        return True

    @staticmethod
    def sell_price(item):
        return data.ITEMS[item][0] // data.SELL_RATE

    def sell(self, item, qty=1):
        """Bag -> caps at half price. False if you don't have that many."""
        if qty < 1 or self.bag.get(item, 0) < qty:
            return False
        self.bag[item] -= qty
        self.caps += self.sell_price(item) * qty
        self.count("sold", qty)
        return True

    def blackout(self):
        """All critters fainted: lose half your caps, wake up at the clinic healed (Gen-1)."""
        self.count("blackouts")
        self.caps //= 2
        self.heal_all()
        try:
            self.load_map(*self.heal)
        except ValueError:              # the clinic's map can't be read: healed where you fell
            pass

    def lead_alive(self):
        return any(not m.fainted for m in self.party)

    # ------------------------------------------------------------ save / load
    def to_dict(self, flags=None):
        """flags: what to put there instead of the sorted names (a save writes them in pieces)."""
        return {"v": SAVE_V, "gv": data.VERSION, "map": self.map, "x": self.px, "y": self.py,
                "f": self.face, "party": [m.to_dict() for m in self.party],
                "box": [m.to_dict() for m in self.storage], "bag": self.bag, "caps": self.caps,
                "flags": flags or sorted(self.flags), "steps": self.steps, "seed": self.rnd.s, "heal": list(self.heal),
                "t": self.play_ms // 1000, "n": self.stats,
                "k": self.karma, "rep": self.rep, "ng": self.ng, "pa": self.past,
                "crew": [[s, lv] + mv for s, lv, mv in self.crew], "com": self.com}

    @classmethod
    def from_dict(cls, d):
        """Loads every save format so far. Unknown keys are ignored. Older formats are upgraded
        here: a v1 save (v1.0.x) has no play time ("t") or counters ("n"), so both start at 0, and
        a v1 or v2 save has no karma ("k"), reputation ("rep") or New Game+ legacy ("ng", "pa"),
        so those start empty. gv is the game version that wrote the save; it is rewritten on every
        save. Names renamed since the save was written are mapped through data.ALIASES."""
        d = migrate(alias(d))
        w = cls(d.get("seed", 1))
        w.play_ms = int(d.get("t", 0)) * 1000         # int(): a damaged value fails the load here
        w.stats = {k: int(c) for k, c in d.get("n", {}).items()}   # (and save.bak is tried)
        w.party = [Mon.from_dict(x) for x in d["party"]]
        w.storage = [Mon.from_dict(x) for x in d.get("box", [])]
        w.bag = {k: n for k, n in d["bag"].items() if k in data.ITEMS}
        w.caps = d["caps"]
        w.flags = d["flags"] if type(d["flags"]) is Flags else Flags(d["flags"])
        w.steps = d.get("steps", 0)
        w.karma = int(d.get("k", 0))
        w.rep = {k: int(v) for k, v in d.get("rep", {}).items()}
        w.ng = int(d.get("ng", 0))
        w.past = {k: int(v) for k, v in d.get("pa", {}).items()}
        w.crew = [(c[0], int(c[1]), [x for x in c[2:] if x in data.MOVES]) for c in d.get("crew", ())
                  if c[0] in data.SPECIES]      # (v1.8; a New Game+ from before has none)
        w.com = {k: [int(x) for x in c] for k, c in d.get("com", {}).items() if len(c) == 15}   # (v2.2)
        for m in w.party + w.storage:   # anything you hold counts as caught in the dex
            w.own(m.species)
        h = d.get("heal")           # (saves before v1.2 have none: the Peebles clinic)
        if h and len(h) == 4 and standable(*h):
            w.heal = tuple(h)
        name, x, y, f = d["map"], d["x"], d["y"], d["f"]
        if standable(name, x, y, f):
            w.load_map(name, x, y, f)
            n = w.npc_at(x, y)      # saved on the cell a beaten trainer walked up from: it is put a
            if n and ("beat:" + n["id"]) in w.flags:    # step ahead, the way it went, not back on top
                for f in (n["face"],) + tuple(DIRS):    # of you (also when it is back for more), or
                    dx, dy = DIRS[f]                    # beside you when high water is in the way
                    if not w.blocked(x + dx, y + dy):
                        n["x"], n["y"] = x + dx, y + dy
                        break
            elif n and ("patrol" in n or "team" not in n and "role" not in n):   # someone who moved in
                w.npcs.remove(n)            # since the save, or whose rounds start there: out this visit
        else:                       # a map that changed under the save: wake up at the clinic
            w.moved = "%s %s,%s" % (name, x, y)
            w.load_map(*w.heal)
        return w


def _rn(s):
    """A name, or a flag made of names joined by ":", through data.ALIASES (renamed names)."""
    a = data.ALIASES
    if s in a:
        return a[s]
    if ":" in s:
        return ":".join(a.get(p, p) for p in s.split(":"))
    return s


def alias(d):
    """A save dict with every renamed species, move, item and map name changed to its new name
    (tools/rename.py records each rename in data.ALIASES, so old saves keep loading)."""
    if not data.ALIASES:
        return d
    d = dict(d)

    def mon(m):
        m = dict(m)
        m["s"] = _rn(m["s"])
        m["m"] = [_rn(x) for x in m["m"]]
        return m
    d["party"] = [mon(m) for m in d["party"]]
    d["box"] = [mon(m) for m in d.get("box", [])]
    d["bag"] = {_rn(k): v for k, v in d["bag"].items()}
    if type(d["flags"]) is not Flags:       # (savefile.load has done it)
        d["flags"] = sorted(_rn(f) for f in d["flags"])
    d["crew"] = [[_rn(x) if type(x) is str else x for x in c] for c in d.get("crew", ())]
    d["map"] = _rn(d["map"])
    if d.get("heal"):
        d["heal"] = [_rn(d["heal"][0])] + list(d["heal"][1:])
    if "n" in d:
        d["n"] = {_rn(k): v for k, v in d["n"].items()}     # use:<item> counters
    return d
def standable(name, x, y, f):
    """Is (x, y) on map `name` a tile you can stand on, facing f? (Checks saved positions.)"""
    m = get_map(name) if isinstance(name, str) else None
    rows = m["rows"] if m else ()
    return f in DIRS and isinstance(x, int) and isinstance(y, int) and 0 <= y < len(rows) \
        and 0 <= x < len(rows[0]) and (data.TILES[rows[y][x]][1] or rows[y][x] in "LG")  # (a lock or a gate: open then)
