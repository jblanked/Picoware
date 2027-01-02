# dbound/mon.py - a creature ("critter"): Gen-1 style stats with DVs, experience and level-ups.
from dbound import data

STAT_NAMES = ("HP", "STR", "END", "AGI", "INT")


def exp_for(level):
    """Medium-fast growth curve (level^3)."""
    return level * level * level


def team(entries, rnd):
    """A trainer's critters from its data: (species, level) or (species, level, [moves])."""
    return [Mon(e[0], e[1], rnd, moves=e[2] if len(e) > 2 else None) for e in entries]


class Mon:

    def __init__(self, species, level, rnd=None, moves=None, dvs=None):
        self.species = species
        self.level = level
        if dvs is None:
            r = rnd or (lambda n: n // 2)
            a, d, s, c = r(16), r(16), r(16), r(16)
            # Gen-1: the HP DV is built from the low bits of the other four
            dvs = (((a & 1) << 3) | ((d & 1) << 2) | ((s & 1) << 1) | (c & 1), a, d, s, c)
        self.dvs = tuple(dvs)
        self.exp = exp_for(level)
        if moves is None:
            moves = []
            for lv, m in data.learnset(species):
                if lv <= level and m not in moves:
                    moves.append(m)
            moves = moves[-4:]
        self.moves = list(moves)
        self.pp = [data.MOVES[m][3] for m in self.moves]
        self.status = None        # None | "poison" | "stun" | "sleep" | "burn"
        self.sleep = 0
        self.calc()
        self.hp = self.maxhp

    # ---- derived
    @property
    def types(self):
        return data.SPECIES[self.species][0]

    def calc(self):
        base = data.SPECIES[self.species][1]
        out = []
        for i in range(5):
            v = (base[i] + self.dvs[i]) * 2 * self.level // 100
            out.append(v + (self.level + 10 if i == 0 else 5))
        self.maxhp, self.str, self.end, self.agi, self.int = out

    def stat(self, i):
        return (self.maxhp, self.str, self.end, self.agi, self.int)[i]

    @property
    def fainted(self):
        return self.hp <= 0

    def heal_full(self):
        self.hp = self.maxhp
        self.status = None
        self.sleep = 0
        self.pp = [data.MOVES[m][3] for m in self.moves]

    def revive(self, pct):
        """Back from fainting with pct % of max HP (at least 1), no status."""
        self.hp = max(1, self.maxhp * pct // 100)
        self.status = None
        self.sleep = 0

    def restore_ap(self, n):
        """Every move regains n uses, up to its maximum. False if none was missing."""
        full = [data.MOVES[m][3] for m in self.moves]
        if self.pp == full:
            return False
        self.pp = [min(f, p + n) for f, p in zip(full, self.pp)]
        return True

    # ---- growth
    def gain_exp(self, n):
        """Add experience; returns messages for level-ups and new moves."""
        msgs = []
        self.exp += n
        while self.level < 100 and self.exp >= exp_for(self.level + 1):
            old = self.maxhp
            self.level += 1
            self.calc()
            self.hp += self.maxhp - old
            msgs.append("%s grew to Lv%d!" % (self.species, self.level))
            for lv, m in data.learnset(self.species):
                if lv == self.level and m not in self.moves:
                    if len(self.moves) < 4:
                        self.moves.append(m)
                        self.pp.append(data.MOVES[m][3])
                        msgs.append("%s learned %s!" % (self.species, m))
                    else:
                        gone = self.moves.pop(0)
                        self.pp.pop(0)
                        self.moves.append(m)
                        self.pp.append(data.MOVES[m][3])
                        msgs.append("%s forgot %s and" % (self.species, gone))
                        msgs.append("learned %s!" % m)
        return msgs

    def next_form(self):
        """The species this one is ready to become (data.SPECIES' last field), or None."""
        e = data.SPECIES[self.species]
        return e[6][1] if len(e) > 6 and self.level >= e[6][0] else None

    def evolve(self):
        """Become the next form: same DVs, moves and scars, new body."""
        old = self.maxhp
        self.species = self.next_form()
        self.calc()
        self.hp += self.maxhp - old

    # ---- save/load
    def to_dict(self):
        return {"s": self.species, "l": self.level, "d": list(self.dvs), "x": self.exp,
                "m": self.moves, "p": self.pp, "h": self.hp, "st": self.status, "sl": self.sleep}

    @classmethod
    def from_dict(cls, d):
        # A later version may have dropped a saved move or lowered a base stat: keep the moves
        # that still exist (the level's own set if none do) and never more HP than the maximum.
        mv = [x for x in d["m"] if x in data.MOVES]
        m = cls(d["s"], d["l"], moves=mv or None, dvs=d["d"])
        m.exp = d["x"]
        if len(mv) == len(d["m"]):
            m.pp = list(d["p"])
        elif mv:
            m.pp = [p for x, p in zip(d["m"], d["p"]) if x in data.MOVES]
        m.hp = max(0, min(d["h"], m.maxhp))
        m.status = d.get("st")
        m.sleep = d.get("sl", 0)
        return m
