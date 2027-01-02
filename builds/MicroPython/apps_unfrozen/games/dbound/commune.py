# dbound/commune.py - the communes: build, staff and link the places the courier founds. A steward's
# tree opens the page (effect commune.<id>); converse.py loads this file then and close() unloads it,
# so it costs no memory in play. Nothing else may import it. The days since the last look are worked
# out when a page opens (settle), from the steps walked: nothing has to run while you walk.
# A commune is a list in World.com, by its id in commune.txt:
from dbound import blackbox
from dbound.book import Book
from dbound.ui import S0, S2, S3, F_S, F_M, F_B

DAY, PEOPLE, FOOD, WATER, SCRAP, BUNKS, STAFF, LINES = 0, 1, 2, 3, 4, 5, 10, 14
# [day settled, people, food, water, scrap, levels of bunks garden well workshop watch,
#  hands at garden well workshop watch, supply lines (a bit for each place in commune.txt)]
NEW = (2, 6, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
DAY_STEPS = 400                 # (four hours: world.HOUR_STEPS)
DAYS_MAX = 20                   # a long absence counts as this many days
STORE = 60                      # the most of each thing a commune can keep
LEVELS = 3
YIELD = (3, 4, 2)               # what a pair of hands brings in a day: food, water, scrap
RAID_EVERY = 4
SCRAP_CAPS = 5
WORKS = ("BUNKS", "GARDEN", "WELL", "WORKSHOP", "WATCH")
HINTS = ("Two more beds for each level.", "A pair of hands grows food for three.",
         "A gallon a head, every day.", "Scrap builds, and it sells.", "Raiders count the guards first.")


def beds(c):
    return 2 + 2 * c[BUNKS]


def hands(c):
    """People with nothing to do. Each supply line takes one to walk it."""
    return c[PEOPLE] - sum(c[STAFF:LINES]) - sum(1 for i in range(8) if c[LINES] >> i & 1)


def cost(c, i):
    """What the next level of work i takes: (caps, scrap), or None when there is none."""
    lv = c[BUNKS + i]
    return (50 * (lv + 1), 5 * lv) if lv < LEVELS else None


def linked(com, ids, a, b):
    return a in com and b in com and bool(com[a][LINES] >> ids.index(b) & 1 or com[b][LINES] >> ids.index(a) & 1)


def group(com, ids, a):
    """Everyone a's supply lines reach, a first."""
    out = [a]
    for x in out:
        out += [y for y in ids if y not in out and linked(com, ids, x, y)]
    return out


def trim(c):
    """Fewer people than posts: hands go idle, the lines and the workshop first."""
    while hands(c) < 0:
        if c[LINES]:
            c[LINES] &= c[LINES] - 1
        else:
            i = next(i for i in (STAFF + 2, STAFF + 3, STAFF, STAFF + 1) if c[i])
            c[i] -= 1


def day(com, ids, n, tell):
    """Day n, for every commune at once: work, meals, sharing, who comes and goes, raiders."""
    for a in com:
        c = com[a]
        for i in range(3):
            c[FOOD + i] += YIELD[i] * c[STAFF + i]
        c[FOOD] -= c[PEOPLE]
        c[WATER] -= c[PEOPLE]
    for a in com:                               # what one lacks, the best stocked of its lines sends
        c = com[a]
        for i in (FOOD, WATER):
            while c[i] < 0:
                b = max(group(com, ids, a), key=lambda x: com[x][i])
                if com[b][i] <= 0:
                    break
                com[b][i] -= 1
                c[i] += 1
    for a in com:
        c = com[a]
        if c[FOOD] < 0 or c[WATER] < 0:
            tell(a, "No %s. " % ("water" if c[WATER] < 0 else "food") +
                 ("Someone left." if c[PEOPLE] > 1 else "One stays on."))
            c[PEOPLE] = max(1, c[PEOPLE] - 1)
            trim(c)
        elif c[PEOPLE] < beds(c) and c[FOOD] >= c[PEOPLE] and c[WATER] >= c[PEOPLE]:
            c[PEOPLE] += 1
            tell(a, "Someone new moved in.")
        for i in (FOOD, WATER, SCRAP):
            c[i] = max(0, min(STORE, c[i]))
        if (n + ids.index(a)) % RAID_EVERY == 0:
            wants = (c[FOOD] + c[WATER] + c[SCRAP]) // 30
            guard = c[STAFF + 3] * 2 + c[BUNKS + 4] + sum(1 for b in ids if b != a and linked(com, ids, a, b))
            if wants > guard:
                for i in (FOOD, WATER, SCRAP):
                    c[i] -= c[i] // 3
                tell(a, "Raiders took a third.")
            elif wants:
                tell(a, "Raiders looked, and left.")


def settle(w, ids):
    """Bring every commune up to today. -> {id: [what happened there, newest last]}"""
    com, now, news = w.com, w.steps // DAY_STEPS, {}

    def tell(a, s):
        ls = news.setdefault(a, [])
        ls.append(s)
        del ls[:-2]
    if com:
        last = max(c[DAY] for c in com.values())
        for n in range(max(last, now - DAYS_MAX) + 1, now + 1):
            day(com, ids, n, tell)
        for c in com.values():
            c[DAY] = now
    mark(w, ids)
    return news


def mark(w, ids):
    """The flags the towns and the ending read: three on one road, and three grown ones."""
    for f, on in (("com:linked", any(len(group(w.com, ids, a)) >= 3 for a in w.com)),
                  ("com:strong", sum(1 for c in w.com.values() if c[PEOPLE] >= 6) >= 3)):
        if on:
            w.flags.add(f)


class Commune:
    def __init__(self, a, cid):
        w = a.w
        self.a, self.id = a, cid
        self.sites = [[s.strip() for s in ln.split("|")] for ln in Book("commune.txt").block(a.vm.storage, "sites")]
        self.ids = [s[0] for s in self.sites]
        k = self.ids.index(cid)
        self.name, self.near = self.sites[k][1], self.sites[k][2].split()
        self.news = settle(w, self.ids)
        if cid not in w.com:
            w.com[cid] = [w.steps // DAY_STEPS] + list(NEW)
            w.flags.add("com:" + cid)
        self.c = w.com[cid]
        self.sel, self.msg = 0, ""
        a.d_commune, a.k_commune = self.draw, self.key
        a.mode = "commune"
        blackbox.mark("commune")
        a.redraw()

    def close(self):
        a = self.a
        a.d_commune = a.k_commune = None        # (see cheats.py: a deleted attribute keeps its value)
        del a.d_commune, a.k_commune
        from sys import modules
        modules.pop("dbound.commune", None)
        del modules["dbound"].commune
        a.free_memory()
        a.mode = "world"
        a.redraw()

    def rows(self):
        c, com = self.c, self.a.w.com
        out = [("BUNKS", "%d beds" % beds(c))]
        for i in range(1, 5):
            lv = c[BUNKS + i]
            out.append((WORKS[i], "%d of %d hands" % (c[STAFF + i - 1], 2 * lv) if lv else "not built"))
        for b in self.near:
            out.append(("LINE: " + self.sites[self.ids.index(b)][1].upper(),
                        "no commune" if b not in com else "OPEN" if linked(com, self.ids, self.id, b) else "none"))
        return out + [("REST HERE", ""), ("SELL SCRAP", "%d caps" % (c[SCRAP] * SCRAP_CAPS))]

    def hint(self):
        i, n = self.sel, 5 + len(self.near)
        if self.msg:
            return self.msg
        if i < 5:
            p = cost(self.c, i)
            return HINTS[i] if p is None else "A: level %d, %d caps%s" % (
                self.c[BUNKS + i] + 1, p[0], " and %d scrap" % p[1] if p[1] else "")
        return "Shares food, water and guards. Takes one hand." if i < n else \
            "Beds, a meal and water for your critters." if i == n else "%d caps apiece." % SCRAP_CAPS

    def draw(self):
        g, c = self.a.g, self.c
        g.clear(S0)
        g.box(0, 0, 320, 320)
        g.text(16, 12, self.name.upper(), S3, F_B)
        g.right(304, 14, "%d caps" % self.a.w.caps, S3, F_M)
        g.text(16, 36, "People %d of %d, %d idle" % (c[PEOPLE], beds(c), hands(c)), S3, F_M)
        g.text(16, 54, "Food %d (%+d)  Water %d (%+d)  Scrap %d" % (
            c[FOOD], YIELD[0] * c[STAFF] - c[PEOPLE], c[WATER], YIELD[1] * c[STAFF + 1] - c[PEOPLE], c[SCRAP]), S3, F_M)
        rows = self.rows()
        for i, r in enumerate(rows):
            y = 80 + i * 19
            if i == self.sel:
                g.cursor(16, y)
            g.text(30, y, r[0], S3, F_M)
            g.right(304, y, r[1], S3, F_M)
        for i, s in enumerate(self.news.get(self.id, ())):
            g.text(16, 256 + i * 13, s, S2, F_S)
        g.text(16, 284, self.hint(), S3, F_S)
        g.text(16, 300, "A build, use   Left/Right hands   B back", S2, F_S)

    def key(self, k):
        i, n, c, w = self.sel, 5 + len(self.near), self.c, self.a.w
        self.msg = ""
        if k in ("up", "down"):
            self.sel = (i + (1 if k == "down" else -1)) % (n + 2)
        elif k in ("b", "start"):
            return self.close()
        elif k in ("left", "right") and 0 < i < 5:
            self.staff(i, 1 if k == "right" else -1)
        elif 5 <= i < n and k in ("a", "left", "right"):
            self.line(self.near[i - 5])
        elif k != "a":
            return
        elif i < 5:
            p = cost(c, i)
            if p is None:
                self.msg = "That's as good as it gets."
            elif w.caps < p[0] or c[SCRAP] < p[1]:
                self.msg = "Not enough %s." % ("caps" if w.caps < p[0] else "scrap here")
            else:
                w.caps -= p[0]
                c[SCRAP] -= p[1]
                c[BUNKS + i] += 1
                if i:                           # (idle hands go straight to the new post)
                    self.staff(i, 1)
                self.msg = "Built. Everyone helped."
                self.a.snd.sfx("item")
        elif i == n:
            if min(c[FOOD], c[WATER]) < 1:
                self.msg = "There's nothing to spare."
            else:
                c[FOOD] -= 1
                c[WATER] -= 1
                w.heal_all()
                self.msg = "Your critters are rested."
                self.a.snd.sfx("heal")
        elif c[SCRAP]:
            w.caps += c[SCRAP] * SCRAP_CAPS
            c[SCRAP] = 0
            self.a.snd.sfx("item")
        self.a.redraw()

    def staff(self, i, d):
        c, j = self.c, STAFF + i - 1
        if not c[BUNKS + i]:
            self.msg = "Build it first."
        elif d > 0 and hands(c) < 1:
            self.msg = "Nobody is idle."
        elif 0 <= c[j] + d <= 2 * c[BUNKS + i]:
            c[j] += d

    def line(self, b):
        com, me, it = self.a.w.com, 1 << self.ids.index(self.id), 1 << self.ids.index(b)
        if b not in com:
            self.msg = "Nobody lives there yet."
        elif linked(com, self.ids, self.id, b):
            self.c[LINES] &= ~it
            com[b][LINES] &= ~me
        elif hands(self.c) < 1:
            self.msg = "Nobody is idle."
        else:
            self.c[LINES] |= it
            mark(self.a.w, self.ids)
            self.a.snd.sfx("item")
