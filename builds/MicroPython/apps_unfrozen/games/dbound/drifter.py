# dbound/drifter.py - drifters: strangers who follow the courier and ask for a fight. world.shadow() loads
# this file when one picks up your trail and drop() unloads it, so it costs no memory in between; nothing
# else may import it. Who they are comes from a seed (the counter "drift:seed"), so it is the same one after
# a map change or a load. Who fights for them is worked out when they step out, from your party as it stands
# at that moment: a close fight, whoever you travel with.
# The Courier Office's contracts (v3.2) lie here too, because they pick the same teams: somebody wanted, a big
# critter or a parcel, in a place you know. One is open at a time, as the flag "mark:<map>"; the counter "mark:seed"
# says what it is, "mark:pay" what it pays and "mark:done" how many are closed. Where they lead and what they say is
# contract.txt (docs/AUTHORING.md).
from sys import modules
from dbound import data, talk
from dbound.book import Book
from dbound.mon import Mon
from dbound.world import DIRS, Rng

FIRST = ("Ragged", "Quiet", "Lucky", "Grey-Eyed", "One-Boot", "Long", "Red", "Patient", "Crooked", "Sleepless")
LAST = ("Hob", "Mercer", "Tull", "Vesper", "Cray", "Dell", "Hazel", "Knox", "Lark", "Pell", "Rudd", "Sparrow", "Teague", "Wick")
LOOKS = ("drifter", "prospector", "miner", "caravan", "elder", "rook")
HAIL = ("I've been behind you for two hills. You never look back. Let's see if you should.",
        "I've watched how you fight. I packed for it.",
        "People say you carry a lot of caps, courier. I carry some, too.",
        "No hard feelings. I pick one courier a week, and it's your week.",
        "You walk like somebody who wins. I'd like to see that from the front.",
        "I could have gone for your pack last night. I'd sooner ask.")
WEAK = "You've seen better days, so I picked mine to suit. I don't rob the tired."
WON = ("Ha! Worth every mile. Here, I pay what I owe.", "That's the best fight I've lost this year.",
       "So that's how it's done. Take it. I'll earn more.")
NO = ("Suit yourself. The road's long, and I'm on it.", "Not today, then. I can wait.")
SEEN = ["Somebody is behind you.", "They stop when you stop."]
RARE = ("Clawmaw", "Sparkjaw", "Brineback", "Shardwyrm")     # one of a kind: no drifter has one
NEXT, LATER = 500, 250          # steps until the next one picks you up, at the least: after a fight, a no
EDGE = 26                       # how close the fight should be: % of your side left standing at the end, as
                                # duel() counts it (tests/test_drifter.py holds what that comes to)
PURSE = (80, 300)               # the purse, in caps a level of their best: the least and the most


def hit(a, b):
    """About what a's best move takes off b in a turn, times 100."""
    best = 100
    for m in a.moves:
        t, p, acc, _, eff, _ = data.MOVES[m]
        if p:
            x, y = (a.str, b.end) if t in data.PHYSICAL else (a.int, b.int)
            d = (2 * a.level // 5 + 2) * p * x // max(1, y) // 50 + 2
            if t in a.types:
                d += d // 2
            for k in b.types:
                d = d * data.CHART[t].get(k, 10) // 10
            if eff == "high_crit":
                d += d * min(255, data.SPECIES[a.species][1][3] // 2 * 8) // 256
            best = max(best, d * acc)
    return best


def duel(mine, foes):
    """One after another, best first: what is left of the side still standing, in % of all its HP now.
    Below zero when that is theirs."""
    i = j = 0
    a, b = [m.hp for m in mine], [m.hp for m in foes]
    while i < len(a) and j < len(b):
        p, q = hit(mine[i], foes[j]), hit(foes[j], mine[i])
        ta, tb = (b[j] * 100 + p - 1) // p, (a[i] * 100 + q - 1) // q       # turns until the other is down
        if ta <= tb:
            a[i] -= (ta - 1) * q // 100
            j += 1
        else:
            b[j] -= (tb - 1) * p // 100
            i += 1
        if i < len(a) and a[i] <= 0:
            i += 1
    if i < len(a):
        return sum(a[i:]) * 100 // sum(m.hp for m in mine)
    return -sum(b[j:]) * 100 // sum(m.hp for m in foes)


def pool(lv):
    """Every species somebody could have at level lv: nobody too young for its form, or too old."""
    young = {}
    for s in data.DEX:
        e = data.SPECIES[s]
        if len(e) > 6:
            young[e[6][1]] = e[6][0]
    return [s for s in data.DEX if s not in RARE and lv >= young.get(s, 0)
            and not (len(data.SPECIES[s]) > 6 and lv >= data.SPECIES[s][6][0]) and sum(data.SPECIES[s][1]) <= 230 + 5 * lv]


def build(party, rnd, edge=EDGE):
    """A team for a close fight with this party, as it stands: as many as you have on their feet (one more now
    and then), every other one picked against your best, and all at the level where duel() calls it close."""
    mine = sorted([m for m in party if not m.fainted], key=lambda m: -m.level)
    top = mine[0].level
    left = pool(top)
    foes = []
    for i in range(min(6, len(mine) + (rnd(3) == 0))):
        some = [left[rnd(len(left))] for _ in range(1 + 3 * (i % 2 == 0))]
        m = max([Mon(s, top, rnd) for s in some], key=lambda f: hit(f, mine[0]))
        left.remove(m.species)
        foes.append(m)
    off = [rnd(3) for _ in foes]
    off[-1] = 0                         # (the best of them comes last)
    best, near = top, None
    whole = sum(m.hp for m in mine) * 100 // sum(m.maxhp for m in mine)
    edge -= max(0, 24 - top) * len(mine) - (100 - whole) // 2     # (the young waste turns, and so does
    lo, hi = 2, min(100, top + 15)                                      # whoever only has to finish you off)
    while lo <= hi:                     # the higher they are, the less is left of you
        lv = (lo + hi) // 2
        level(foes, off, lv, rnd)
        k = duel(mine, foes)
        if near is None or abs(k - edge) < near:
            best, near = lv, abs(k - edge)
        if k > edge:
            lo = lv + 1
        else:
            hi = lv - 1
    level(foes, off, best, rnd)
    return foes


def level(foes, off, lv, rnd):
    for i in range(len(foes)):
        m = foes[i]
        foes[i] = Mon(m.species, max(2, lv - off[i]), dvs=m.dvs)


class Drifter:
    mark = False

    def __init__(self, w):
        self.w = w
        s = w.stats
        if "drift:seed" not in s:
            s["drift:seed"] = (w.rnd.s ^ w.steps * 7919) % 99991 + 1
            s["drift:left"] = 25 + s["drift:seed"] % 40     # steps they only follow you
        r = Rng(s["drift:seed"])
        self.n = {"id": "drifter", "x": 0, "y": 0, "face": "down", "sight": 0, "drift": True,
                  "name": "%s %s" % (FIRST[r(len(FIRST))], LAST[r(len(LAST))]), "look": LOOKS[r(len(LOOKS))]}
        self.hail, self.pay, self.no = HAIL[r(len(HAIL))], WON[r(len(WON))], NO[r(len(NO))]
        self.told = s["drift:left"] < 25

    # ---- on the road
    def step(self):
        """The courier took a step. -> events"""
        w, n = self.w, self.n
        if not any(x is n for x in w.npcs) or self.far() > 7 or not self.far():
            self.place()
            return []
        s = w.stats
        if s["drift:left"] > 0:
            s["drift:left"] -= 1
            for _ in range(2):              # (they catch up, and then keep their distance)
                if self.far() > 3:
                    self.move()
            self.look()
            if self.far() > 4 or self.told:
                return []
            self.told = True
            return [("text", SEEN)]
        for _ in range(2):
            if self.reach():
                return [("trainer", n)]
            self.move()
        return [("trainer", n)] if self.reach() else []

    def far(self):
        return abs(self.n["x"] - self.w.px) + abs(self.n["y"] - self.w.py)

    def place(self):
        """Just out of sight, behind the courier if there is ground to stand on."""
        w, n = self.w, self.n
        w.npcs = [x for x in w.npcs if x is not n]
        dx, dy = DIRS[w.face]
        for i in (0, 1, -1, 2, -2, 3, -3):
            for k in (-1, 1):                   # behind, or else ahead
                x, y = w.px + dx * 5 * k + dy * i, w.py + dy * 5 * k + dx * i
                if w.free(x, y):
                    n["x"], n["y"] = x, y
                    w.npcs.append(n)
                    return self.look()

    def look(self):
        dx, dy = self.w.px - self.n["x"], self.w.py - self.n["y"]
        self.n["face"] = ("right" if dx > 0 else "left") if abs(dx) > abs(dy) else "down" if dy > 0 else "up"

    def move(self):
        """A step nearer, if there is one."""
        w, n = self.w, self.n
        far, to = self.far(), None
        for f in DIRS:
            x, y = n["x"] + DIRS[f][0], n["y"] + DIRS[f][1]
            d = abs(x - w.px) + abs(y - w.py)
            if d < far and w.free(x, y) and (to is None or max(abs(x - w.px), abs(y - w.py)) < to[0]):
                to = (max(abs(x - w.px), abs(y - w.py)), x, y, f)
        if to:
            n["x"], n["y"], n["face"] = to[1:]

    def reach(self):
        """In a straight line, with nothing between, at most four cells off: they walk up. -> True"""
        w, n = self.w, self.n
        for f in DIRS:
            for k in range(1, 5):
                x, y = w.px + DIRS[f][0] * k, w.py + DIRS[f][1] * k
                if (x, y) == (n["x"], n["y"]):
                    n["fx"], n["fy"] = x, y             # (for the walk-up, as in world.spotted)
                    n["x"], n["y"] = w.px + DIRS[f][0], w.py + DIRS[f][1]
                    self.look()
                    w.face = f
                    return True
                if not w.free(x, y):
                    break
        return False

    # ---- the challenge
    def challenge(self, a):
        """They have stepped out, or you turned on them: now they pick their critters and name the purse."""
        w, n = self.w, self.n
        foes = build(w.party, w.rnd)
        top = foes[-1].level
        n["reward"] = max(PURSE[0], min(PURSE[1], w.caps // 2 // top))      # (battle.py: caps a level)
        n["after"] = [self.pay]
        weak = sum(m.hp for m in w.party) * 2 < sum(m.maxhp for m in w.party)

        def yes():
            a.q.append(("do", a.start_battle, foes, n))
            a.run_q()

        def no():
            a.q += a.tell(n, [self.no])
            self.over(LATER)
            a.run_q()
        a.front(a.tell(n, [WEAK if weak else self.hail, "%d of mine against yours, for %d caps. Well?" % (
            len(foes), n["reward"] * top)]) + [("do", a.ask, ["Fight for", "%d caps?" % (n["reward"] * top)], yes, no)])

    def done(self, won):
        """The fight is over."""
        self.w.count("drift:won" if won else "drift:lost")
        self.over()

    def over(self, wait=NEXT):
        """Fought or turned down: they are gone, and some day another one picks up your trail."""
        s = self.w.stats
        s["drift:next"] = self.w.steps + wait + s.pop("drift:seed") % wait
        s.pop("drift:left")
        self.drop()

    def drop(self):
        """Out of sight (indoors, in a town) or gone: this file's memory is free again."""
        w = self.w
        w.npcs = [x for x in w.npcs if x is not self.n]
        w.tail = None
        unload()


def unload():
    modules.pop("dbound.drifter", None)
    if hasattr(modules["dbound"], "drifter"):
        del modules["dbound"].drifter


# ---------------------------------------------------------------- contracts
BOOK = Book("contract.txt")
KINDS = ("wanted", "wanted", "wanted", "wanted", "wanted", "beast", "beast", "beast", "parcel", "parcel")
PAY = {"wanted": 90, "beast": 70, "parcel": 35}     # caps for every level of your best
EXTRA = ("Field Kit", "Pick-Me-Up", "Wire Snare", "Trail Mix")      # with every fifth one
CLERK = ("CONTRACT", "Courier Office", "", "clerk")


def rank(w):
    """Every five contracts closed: harder ones, and a tenth more pay. 5 at the most."""
    return min(5, w.stats.get("mark:done", 0) // 5)


def offer(st, w):
    """The contract that the counter "mark:seed" stands for -> (kind, who, look, [what the card says of it], the
    generator, to draw the place from), or None when the card can't be read."""
    s = w.stats
    if "mark:seed" not in s:
        s["mark:seed"] = (w.rnd.s ^ w.steps * 7919) % 99991 + 1
    r = Rng(s["mark:seed"])
    kind = KINDS[r(len(KINDS))]
    names = BOOK.block(st, "names") or ("Nobody",)
    who = names[r(len(names))]
    look = LOOKS[r(len(LOOKS))]
    ls = BOOK.block(st, kind)
    return (kind, who, look, [x.strip() for x in ls[r(len(ls))].split("|")], r) if ls else None


def board(a):
    """The contracts at a Courier Office terminal: one is read out, and you take it, or not."""
    w, st = a.w, a.vm.storage
    s = w.stats
    if s.get("mark:won"):
        return pay(a)
    at = [f[5:] for f in w.flags if f[:5] == "mark:"]
    c = offer(st, w)
    places = []
    for ln in BOOK.block(st, "places") or ():           # [who you have beaten there] map | near where
        i = ln.find("]")
        if talk.test(w, ln[1:i]):
            places.append([x.strip() for x in ln[i + 1:].split("|")])
    near = [p[1] for p in places if p[0] in at]
    if not at and c and places:
        p = places[max(c[4](len(places)), c[4](len(places)))]   # (rather where you have been lately)
        at, near = [p[0]], [p[1]]
        s["mark:pay"] = PAY[c[0]] * max([m.level for m in w.party] or [5]) * (10 + rank(w)) // 10
    if not c or not at:
        a.front(a.tell(CLERK, ["Nothing for you on the board. Get to know the roads first: we only send a courier where they have won a fight."])
                + [("do", unload)])
        return
    on = ("mark:" + at[0]) in w.flags
    what = c[3][0].replace("WHO", c[1])
    says = [what, "Where: %s%s. Pays: %d caps." % (at[0], ", near " + near[0] if near else "", s.get("mark:pay", 0))]

    def end(take):
        if take:
            w.flags.add("mark:" + at[0])
        else:
            w.flags.discard("mark:" + at[0])
            s["mark:seed"] = s["mark:seed"] * 7919 % 99991 + 1      # (the next one on the board)
            s.pop("mark:pay", 0)
        unload()
        a.front(a.tell(CLERK, ["It's yours. Walk around there, and you'll meet. JOBS on your dex keeps the place."] if take else
                       ["Back on the board it goes. There will be another one."]))
        a.run_q()
    if on:
        a.front(a.tell(CLERK, ["Your open contract."] + says) + [("do", a.ask, ["Give it up?"], lambda: end(False), lambda: (unload(), a.redraw()))])
    else:
        a.front(a.tell(CLERK, ["Contract %d. %s" % (s.get("mark:done", 0) + 1, says[0]), says[1]])
                + [("do", a.ask, ["Take it?"], lambda: end(True), lambda: end(False))])


class Mark(Drifter):
    """Who or what an open contract is about. They stand somewhere on its map, out of your sight when you
    come in, and wait for you."""
    mark = True

    def __init__(self, w, st):
        self.w, self.map = w, w.map
        c = offer(st, w)
        if not c:
            raise MemoryError               # (the card can't be read: world.shadow tries again later)
        self.kind, who, look, self.says, _ = c
        self.n = {"id": "mark", "x": 0, "y": 0, "face": "down", "sight": 0, "drift": True, "name": who, "look": look}
        if self.kind == "beast":
            self.n["wild"] = True
            left = [s for s in data.DEX if 200 < sum(data.SPECIES[s][1]) <= 230 + 5 * self.top()]
            sp = left[w.stats["mark:seed"] % len(left)]
            self.n.update(name=self.says[1], look="critter", team=[(sp, self.top() + 4 + rank(w))])
        self.place()

    def top(self):
        return min(95, max(m.level for m in self.w.party))

    def step(self):
        """The courier took a step: nobody here moves. -> events"""
        if not any(x is self.n for x in self.w.npcs):
            self.place()
        return []

    def place(self):
        """On open ground that you can walk to, six steps away at the least."""
        w, n = self.w, self.n
        seen = bytearray(w.w * w.h)
        todo, spots = [(w.px, w.py)], []
        while todo:
            x, y = todo.pop()
            k = 0
            for dx, dy in DIRS.values():
                i, j = x + dx, y + dy
                if 0 <= i < w.w and 0 <= j < w.h and w.free(i, j):
                    k += 1
                    if not seen[j * w.w + i]:
                        seen[j * w.w + i] = 1
                        todo.append((i, j))
            if k > 2 and abs(x - w.px) + abs(y - w.py) > 5:     # (never in a narrow way)
                spots.append(y * w.w + x)
        if spots:
            spots.sort()
            k = spots[w.stats["mark:seed"] % len(spots)]
            n["x"], n["y"] = k % w.w, k // w.w
            w.npcs.append(n)
            self.look()

    def challenge(self, a):
        """You speak to them. Before a fight this file's memory is freed: who won is left in the counter
        "mark:won" (world.drifted), and pay() settles it afterwards."""
        w, n = self.w, self.n
        if self.kind == "parcel":
            self.drop()
            w.stats["mark:won"] = 1
            a.front(a.tell(n, [self.says[1]]) + [("do", a.open_contract)])
            return
        if self.kind == "beast":
            self.drop()
            a.front(a.pg([n["name"] + "!"]) + [("do", a.free_memory), ("do", a.start_battle, w.trainer_team(n), n)])
            return
        a.free_memory()
        foes = build(w.party, w.rnd, EDGE - 2 - 2 * rank(w))
        n["reward"], n["after"] = 20, ["That's that, then. I'll come quietly."]

        def fight():
            self.drop()
            a.q += [("do", a.free_memory), ("do", a.start_battle, foes, n)]
            a.run_q()

        def spare():
            w.karma += 1
            w.count("mark:free")
            self.drop()
            close(w)
            a.q += a.tell(n, ["I won't forget it, courier. You never saw me."])
            a.run_q()
        a.front(a.tell(n, [self.says[1]]) + [("do", a.ask, ["Bring them in?"], fight,
                lambda: a.ask(["Let them go", "for good?"], spare, a.redraw))])


def pay(a):
    """Beaten, caught, or handed over: the office pays, and with every fifth there is something extra."""
    w = a.w
    s = w.stats
    caps = s.get("mark:pay", 0)
    w.caps += caps
    w.count("mark:done")
    k = s["mark:done"]
    says = ["Contract %d closed. The Courier Office pays %d caps." % (k, caps)]
    if k % 5 == 0:
        it = EXTRA[k // 5 % len(EXTRA)]
        w.bag[it] = w.bag.get(it, 0) + 1
        says.append("That makes %d. There is a %s with it%s." % (
            k, it, ", and from now on the harder ones are yours" if k <= 25 else ""))
    close(w)
    a.front([("sfx", "levelup")] + a.tell(CLERK, says) + [("do", unload)])


def close(w):
    for f in [f for f in w.flags if f[:5] == "mark:"]:
        w.flags.discard(f)
    for k in ("mark:seed", "mark:pay", "mark:won"):
        w.stats.pop(k, 0)
