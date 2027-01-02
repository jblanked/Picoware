# dbound/gamble.py - the tables: three games to play for caps. A dealer's tree opens the page (the effect
# games.<the most a bet may be>); converse.py loads this file then and close() unloads it, like a commune's
# page (commune.py). Nothing else may import it. The box at the Courier Office (Bank) lies here too, because it is
# opened and closed the same way. Every game says what it pays, and the house keeps a little
# of every cap on average: about 1 in 100 at Twenty-One played well, 1 in 8 on the Derby, 1 in 6 at River Dice.
from sys import modules
from dbound import art, blackbox, data
from dbound.ui import S0, S1, S2, S3, F_S, F_M, F_B, F_XL

GAMES = ("TWENTY-ONE", "RIVER DICE", "CRITTER DERBY")
ABOUT = (("Closer to 21 than the house,", "and never over. An ace is 1 or 11.", "Pays 1 to 1, a natural 3 to 2."),
         ("Two dice. Under seven, over", "seven, or the seven itself.", "Pays 1 to 1. The seven, 4 to 1."),
         ("Four critters, one lap. The", "quick ones win more often,", "and so they pay less."))
STAKES = (10, 25, 50, 100, 250, 500, 1000, 2500, 5000, 10000, 20000)
CALLS = (("UNDER 7", 20), ("SEVEN", 50), ("OVER 7", 20))    # what comes back, in tenths of the stake
WINS = (16, 10, 8, 6)           # of 40 races, how many the quickest wins, the next, and so on
PAYS = (22, 35, 44, 59)         # and what comes back on each, in tenths
LAP = 24                        # frames of a race
RANK = "A23456789TJQK"


def total(hand):
    """(what a hand counts, is an ace in it worth 11?)"""
    n = sum(min(c + 1, 10) for c in hand)
    return (n + 10, True) if 0 in hand and n <= 11 else (n, False)


def field(rnd):
    """Four runners, the quickest first."""
    left = [s for s in data.DEX]
    out = [left.pop(rnd(len(left))) for _ in range(4)]
    out.sort(key=lambda s: -data.SPECIES[s][1][3])
    return out


def first(rnd):
    """Which of the four wins, by WINS."""
    r = rnd(40)
    for i in range(4):
        r -= WINS[i]
        if r < 0:
            return i


class Gamble:
    def __init__(self, a, limit):
        self.a, self.limit = a, int(limit)
        self.g, self.sel, self.state = 0, 0, "pick"     # the game, the cursor, pick / bet / hand / show / done
        self.stake, self.msg = 0, ""
        self.mine, self.house, self.dice, self.runners, self.at = [], [], (), [], [0] * 4
        a.d_gamble, a.k_gamble = self.draw, self.key
        a.mode = "gamble"
        blackbox.mark("gamble")
        a.redraw()

    def close(self):
        a = self.a
        a.d_gamble = a.k_gamble = None          # (see cheats.py: a deleted attribute keeps its value)
        del a.d_gamble, a.k_gamble
        modules.pop("dbound.gamble", None)
        del modules["dbound"].gamble
        a.free_memory()
        a.mode = "world"
        a.redraw()

    # ---- caps
    def most(self):
        """The highest stake they can put down here, as an index, or -1."""
        return max([i for i, s in enumerate(STAKES) if s <= min(self.limit, self.a.w.caps)] or [-1])

    def put(self, n):
        self.a.w.caps -= n
        self.bet += n

    def settle(self, tenths, msg):
        """The round is over: tenths of the stake come back (0: lost, 10: even)."""
        w, back = self.a.w, self.bet * tenths // 10
        w.caps += back
        w.count("bet:n")
        if back > self.bet:
            w.count("bet:won", back - self.bet)
            self.msg = "%s +%d caps." % (msg, back - self.bet)
            self.a.snd.sfx("item")
        else:
            w.count("bet:lost", self.bet - back)
            self.msg = msg if back == self.bet else "%s -%d caps." % (msg, self.bet - back)
            self.a.snd.sfx("bump")
        self.state = "done"

    # ---- the screen
    def draw(self):
        g, st = self.a.g, self.state
        g.clear(S0)
        g.box(0, 0, 320, 320)
        g.text(16, 14, "THE TABLES" if st == "pick" else GAMES[self.g], S3, F_B)
        g.right(304, 16, "%d caps" % self.a.w.caps, S3, F_M)
        g.rect(12, 36, 296, 2, S2)
        if st == "pick":
            for i, s in enumerate(GAMES + ("LEAVE",)):
                if i == self.sel:
                    g.cursor(24, 58 + i * 30)
                g.text(40, 56 + i * 30, s, S3, F_B)
            if self.sel < 3:
                for i, s in enumerate(ABOUT[self.sel]):
                    g.text(24, 196 + i * 20, s, S3, F_M)
            g.text(24, 276, self.msg or "Bets up to %d caps." % self.limit, S3, F_M)
            g.text(16, 300, "A play   B leave", S2, F_S)
            return
        (self.d_cards, self.d_dice, self.d_race)[self.g]()
        if st == "hand":
            for i, s in enumerate(self.acts()):
                if i == self.sel:
                    g.cursor(18 + i * 100, 242)
                g.text(30 + i * 100, 240, s, S3, F_B)
        elif st == "bet" and self.g != 0:
            g.text(24, 240, "Pays %d.%d times the stake." % (self.pays() // 10, self.pays() % 10), S3, F_M)
        elif st == "done":
            g.text(24, 240, self.msg, S3, F_M)
        g.text(24, 268, "Stake  %s %d %s" % (("<", STAKES[self.stake], ">") if st == "bet" else ("", self.bet, "")), S3, F_B)
        g.text(16, 300, "A bet   Left/Right stake   B back" if st == "bet" else
               "A again   B back" if st == "done" else "", S2, F_S)

    def pays(self):
        return CALLS[self.sel][1] if self.g == 1 else PAYS[self.sel]

    def d_cards(self):
        g, st = self.a.g, self.state
        for y, who, hand in ((50, "House", self.house), (142, "You", self.mine)):
            shut = st == "hand" and who == "House"
            g.text(24, y, who if not hand else "%s: %s" % (who, "?" if shut else total(hand)[0]), S3, F_M)
            for i, c in enumerate(hand[-7:]):
                x = 24 + i * 38
                g.rect(x, y + 18, 34, 52, S3)
                g.rect(x + 2, y + 20, 30, 48, S2 if shut and i else S0)
                if not (shut and i):
                    g.center(y + 36, "10" if RANK[c] == "T" else RANK[c], S3, F_B, x, 34)
        if st == "bet":
            g.text(24, 100, "The cards are shuffled.", S2, F_M)

    def d_dice(self):
        g = self.a.g
        for i, d in enumerate(self.dice):
            x = 92 + i * 76
            g.rect(x, 52, 60, 60, S3)
            g.rect(x + 3, 55, 54, 54, S0)
            g.center(70, str(d), S3, F_XL, x, 60)
        for i, (s, _) in enumerate(CALLS):
            if i == self.sel:
                g.cursor(90, 140 + i * 28)
            g.text(104, 138 + i * 28, s, S3, F_B)

    def d_race(self):
        g = self.a.g
        g.rect(290, 46, 3, 184, S1)
        for i, s in enumerate(self.runners):
            y = 46 + i * 46
            g.portrait(art.creature(s), 84 + self.at[i], y, 1)
            g.rect(12, y + 43, 296, 1, S1)
            if i == self.sel:
                g.cursor(14, y + 6)
            g.text(24, y + 6, s[:9], S3, F_S)
            g.text(24, y + 20, "x%d.%d" % (PAYS[i] // 10, PAYS[i] % 10), S3, F_M)

    # ---- the keys
    def key(self, k):
        st = self.state
        if st == "hand":
            n = len(self.acts())
            if k in ("left", "right"):
                self.sel = (self.sel + (1 if k == "right" else -1)) % n
            elif k == "a":
                self.card(self.acts()[self.sel])
        elif st == "pick":
            if k in ("up", "down"):
                self.sel = (self.sel + (1 if k == "down" else -1)) % 4
                self.msg = ""
            elif k in ("b", "start") or k == "a" and self.sel == 3:
                return self.close()
            elif k == "a":
                if self.most() < 0:
                    self.msg = "You're out of caps to bet."
                else:
                    self.g, self.sel = self.sel, 0
                    self.table()
        elif k == "b":
            self.state, self.sel, self.msg = "pick", self.g, ""
        elif st == "done":
            if k == "a":
                if self.most() < 0:
                    self.state, self.sel, self.msg = "pick", self.g, "You're out of caps to bet."
                else:
                    self.table()
        elif k in ("left", "right"):
            self.stake = max(0, min(self.most(), self.stake + (1 if k == "right" else -1)))
        elif k in ("up", "down") and self.g:
            self.sel = (self.sel + (1 if k == "down" else -1)) % (3 if self.g == 1 else 4)
        elif k == "a":
            self.play()
            return self.a.run_q()
        self.a.redraw()

    def table(self):
        """A fresh round: the stake stays as it was, while they can still pay it."""
        self.state, self.msg = "bet", ""
        self.stake, self.bet = max(0, min(self.stake, self.most())), 0
        self.mine, self.house, self.dice = [], [], ()
        if self.g == 2:
            art.drop_portraits()
            self.runners, self.at = field(self.a.w.rnd), [0] * 4

    def play(self):
        a, rnd = self.a, self.a.w.rnd
        self.put(STAKES[self.stake])
        if self.g == 0:
            self.mine, self.house = [rnd(13), rnd(13)], [rnd(13), rnd(13)]
            self.sel, self.state = 0, "hand"
            if total(self.mine)[0] == 21 or total(self.house)[0] == 21:
                self.stand()
            return
        self.state = "show"
        if self.g == 1:
            self.dice = (rnd(6) + 1, rnd(6) + 1)
            a.q += [("sfx", "throw"), ("anim", self.a_dice(self.dice)), ("do", self.thrown)]
        else:
            a.q += [("sfx", "spot"), ("anim", self.a_race(first(rnd))), ("do", self.ran)]

    # Twenty-One
    def acts(self):
        return ("HIT", "STAND") + (("DOUBLE",) if len(self.mine) == 2 and self.a.w.caps >= self.bet else ())

    def card(self, what):
        if what == "DOUBLE":
            self.put(self.bet)
        if what != "STAND":
            self.mine.append(self.a.w.rnd(13))
            self.sel = 0
            self.a.snd.sfx("blip")
            if total(self.mine)[0] > 21:
                return self.settle(0, "Over 21.")
        if what != "HIT" or total(self.mine)[0] == 21:
            self.stand()

    def stand(self):
        """The house draws up to 17, unless somebody was dealt a 21 (a natural)."""
        me, ace = total(self.mine)[0], [len(h) == 2 and total(h)[0] == 21 for h in (self.mine, self.house)]
        while not (ace[0] or ace[1]) and total(self.house)[0] < 17:
            self.house.append(self.a.w.rnd(13))
        it = total(self.house)[0]
        if ace[0] != ace[1]:
            self.settle(25 if ace[0] else 0, "A natural!" if ace[0] else "The house has a natural.")
        elif it > 21 or me > it:
            self.settle(20, "The house goes over!" if it > 21 else "You win!")
        else:
            self.settle(10 if me == it else 0, "Even. You keep your stake." if me == it else "The house wins.")

    # River Dice
    def a_dice(self, end):
        for i in range(8):
            self.dice = (1 + i * 5 % 6, 1 + (i * 7 + 2) % 6)
            self.a.frame()
            yield 70
        self.dice = end

    def thrown(self):
        n = sum(self.dice)
        hit = self.sel == (0 if n < 7 else 1 if n == 7 else 2)
        self.settle(CALLS[self.sel][1] if hit else 0, "It's %d!" % n)

    # Critter Derby
    def a_race(self, win):
        rnd = self.a.w.rnd
        late = [0 if i == win else 2 + rnd(5) for i in range(4)]       # frames behind the winner
        luck = [rnd(41) - 20 for _ in range(4)]                         # ahead or behind, halfway round
        for t in range(1, LAP + 1):
            self.at = [max(0, min(166, 166 * t // (LAP + late[i]) + luck[i] * t * (LAP - t) * 4 // (LAP * LAP)))
                       for i in range(4)]
            self.a.frame()
            yield 90
        self.win = win

    def ran(self):
        self.settle(PAYS[self.sel] if self.win == self.sel else 0, "%s wins!" % self.runners[self.win])


class Bank(Gamble):
    """Your box at the Courier Office, the same one from every terminal: what lies in it (the counter
    "bank") is safe when you black out. It pays nothing and costs nothing."""
    AMOUNTS = (10, 50, 100, 500, 1000, 5000, 10000, 0)      # (0: all of it)

    def __init__(self, a, _):
        super().__init__(a, 0)
        self.stake = 2

    def draw(self):
        g, w = self.a.g, self.a.w
        n = self.AMOUNTS[self.stake]
        g.clear(S0)
        g.box(0, 0, 320, 320)
        g.text(16, 14, "YOUR BOX", S3, F_B)
        g.rect(12, 36, 296, 2, S2)
        for y, s, v in ((54, "With you", w.caps), (80, "In the box", w.stats.get("bank", 0))):
            g.text(24, y, s, S3, F_M)
            g.right(296, y, "%d caps" % v, S3, F_B)
        for i, s in enumerate(("PUT IN", "TAKE OUT", "LEAVE")):
            if i == self.sel:
                g.cursor(24, 128 + i * 30)
            g.text(40, 126 + i * 30, s, S3, F_B)
        if self.sel < 2:
            g.right(296, 126 + self.sel * 30, "< %s >" % (n or "ALL"), S3, F_B)
        g.text(24, 226, self.msg or "A blackout costs half of what", S3, F_M)
        if not self.msg:
            g.text(24, 246, "you carry. Never what's in here.", S3, F_M)
        g.text(16, 300, "A do it   Left/Right how much   B leave", S2, F_S)

    def key(self, k):
        w = self.a.w
        if k in ("up", "down"):
            self.sel = (self.sel + (1 if k == "down" else -1)) % 3
            self.msg = ""
        elif k in ("left", "right"):
            self.stake = (self.stake + (1 if k == "right" else -1)) % len(self.AMOUNTS)
        elif k in ("b", "start") or k == "a" and self.sel == 2:
            return self.close()
        elif k == "a":
            have = w.stats.get("bank", 0) if self.sel else w.caps
            n = min(have, self.AMOUNTS[self.stake] or have)
            self.msg = "%d caps %s." % (n, "out of the box" if self.sel else "in the box") if n else "There's nothing to move."
            w.caps += n if self.sel else -n
            w.count("bank", -n if self.sel else n)
            self.a.snd.sfx("item" if n else "bump")
        self.a.redraw()
