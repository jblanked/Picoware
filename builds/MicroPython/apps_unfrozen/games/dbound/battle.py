# dbound/battle.py - Gen-1 style turn-based battle engine (pure Python, host-testable).
#
# Formulas re-implemented from reading the pokered disassembly (engine/battle/core.asm,
# engine/items/item_effects.asm, engine/battle/experience.asm); no code or data copied:
#   damage   = ((2L/5 + 2) * Power * A / D) / 50 + 2, STAB x1.5, type x2/x0.5/x0,
#              then x(217..255)/255; a crit doubles L and ignores stat stages
#   crit     = random byte < base AGI / 2   (x8 for high-crit moves, x4 for a head shot, cap 255)
#   accuracy = random byte < acc% * 255 * stage(acc) * stage(-eva)
#   catch    = Snare is the basic ball: Rand1 in 0..255, status bonus, W = MaxHP*255/12 / (HP/4)
#   escape   = F = AGI_player*32 / (AGI_enemy/4 mod 256) + 30*tries
#   exp      = base_exp * enemy level / 7, x1.5 vs trainers, split between participants;
#              every other critter still standing gets half a share (the bench)
# Every action returns a list of events for the UI to play back:
#   ("text", s)  ("hp", side, hp, maxhp)  ("faint", side)  ("send", side, hp, maxhp)
#   ("sfx", name)  ("status", side)
from dbound import data
from dbound.mon import Mon

STAGE = (25, 28, 33, 40, 50, 66, 100, 150, 200, 250, 300, 350, 400)   # /100, index stage+6
PLAYER, ENEMY = 0, 1
STRUGGLE = "Struggle"
# The rules of the ground (a "rule" line in maps.txt) and what is said before the fight.
RULES = {
    "shell": "Its shell locks tighter with every turn!",      # END and INT +1 a turn
    "storm": "Lightning walks the ridge. It strikes whoever moves first!",    # 1 in 3: stunned
    "sand": "Blowing sand! The slower critter gets its blow in first.",
    "quake": "The ground isn't done shaking. Brace when it groans!",    # every 3rd turn: 1/8 of max HP
    "smoke": "Smoke! Any move that needs a good aim goes wide.",     # accuracy under 95: x3/4
    "cut": "House rules: whatever heals yours heals theirs.",       # a healing item heals both
    "glow": "The glass glows. Anything that doesn't glow too gets weaker here.",
    "pair": "Two captains, one line. Every third turn they trade places!",
    "fire": "The floor is hot! Three turns on it, and a critter starts to burn.",  # what glows doesn't
    "cavein": "The roof is loose. GRIT moves bring half of it down!",   # GRIT moves hit x1.5
}

AILS = ("poison", "stun", "sleep", "burn")


def mult(stage):
    return STAGE[stage + 6]


class Side:
    def __init__(self, party):
        self.party = party
        self.active = 0
        for i, m in enumerate(party):
            if not m.fainted:
                self.active = i
                break
        self.reset()

    def reset(self):
        self.st = {"atk": 0, "def": 0, "spd": 0, "spc": 0, "acc": 0, "eva": 0}
        self.stay = 0                   # turns this one has stood there (the "fire" rule counts them)

    @property
    def mon(self):
        return self.party[self.active]

    def next_alive(self):
        for i, m in enumerate(self.party):
            if not m.fainted:
                return i
        return -1


class Battle:
    def __init__(self, player_party, enemy_party, rnd, trainer=None, bag=None, rule=None, where="scrub"):
        self.rnd = rnd                  # rnd(n) -> 0..n-1
        self.p = Side(player_party)
        self.e = Side(enemy_party)
        self.fixed = trainer if trainer and trainer.get("wild") else None  # a wild critter that stood
        self.trainer = trainer = None if self.fixed else trainer            # on its tile: wild rules
        # (trainer: an npc dict from the map, or None for wild)
        self.rule = rule                # the ground's own rule (RULES), or None
        self.turns = 0                  # full turns so far (the aftershocks count them)
        self.braced = [False, False]    # who raised END this turn, and keeps its feet in one
        self.where = where              # what wild critters come out of
        # a wild boss: it fights with its head, and no snare holds it until it is back
        self.big = bool(self.fixed and self.fixed.get("boss"))
        self.bag = bag if bag is not None else {}
        self.result = None              # None | "win" | "lose" | "run" | "caught"
        self.need_switch = False        # player must pick a replacement
        self.met = False                # the Grey Coat came
        self.runs = 0
        self.caps_won = 0
        self.participants = {self.p.active}
        self.used = {}                  # item -> how many were used up in this battle
        self.friend = 0                 # how likely (of 256, a turn) the Grey Coat steps in when it
                                        # goes badly: once a battle, and only where fight.py says so
        heal = trainer.get("heals") if trainer else None
        self.heals_left = heal[1] if heal else 0   # ("Stim", 2): the boss's own items

    # ------------------------------------------------------------ helpers
    def name(self, side):
        m = (self.p if side == PLAYER else self.e).mon
        return m.species if side == PLAYER else ("Wild " if not self.trainer else "Foe ") + m.species

    def side(self, s):
        return self.p if s == PLAYER else self.e

    def sent(self, s):
        """The "send" event. It holds the HP of this moment: the screen plays a turn back after the
        engine has finished it, when the critter may have been hit already."""
        m = self.side(s).mon
        return ("send", s, m.hp, m.maxhp)

    def start(self):
        ev = []
        if self.trainer:
            ev.append(("text", "%s squares up!" % self.trainer["name"]))
            ev.append(self.sent(ENEMY))
            ev.append(("text", "%s lets %s loose!" % (self.trainer["name"], self.e.mon.species)))
        else:
            ev.append(self.sent(ENEMY))
            ev.append(("text", ("The %s stands its ground!" if self.fixed else
                                "A %s bursts out of the " + self.where + "!") % self.e.mon.species))
        ev.append(self.sent(PLAYER))
        ev.append(("text", "You're up, %s!" % self.p.mon.species))
        if self.rule:
            ev.append(("text", RULES[self.rule]))
        return ev

    def arena(self, ev):
        """The ground's rule, once at the end of every turn that leaves both critters standing."""
        braced, self.braced = self.braced, [False, False]
        self.turns += 1
        if self.rule == "quake" and self.turns % 3 == 2 and not self.result:
            ev.append(("text", "The ground groans..."))    # (also when yours just went down)
        if not self.rule or self.result or self.need_switch:
            return
        if self.rule == "shell" and self.e.st["def"] < 6:
            self.e.st["def"] += 1
            self.e.st["spc"] = min(6, self.e.st["spc"] + 1)     # (special moves meet the shell, too)
            ev.append(("text", "%s's shell locks tighter!" % self.name(ENEMY)))
        elif self.rule == "storm" and self.rnd(3) == 0:
            s = PLAYER if self.eff_speed(self.p) >= self.eff_speed(self.e) else ENEMY
            m = self.side(s).mon
            if not m.status:
                m.status = "stun"
                ev.append(("sfx", "crit"))
                ev.append(("status", s))
                ev.append(("text", "Lightning! %s is stunned!" % self.name(s)))
        elif self.rule == "pair":
            fresh, self.e.stay = self.e.stay < 0, 0
            if fresh or self.turns % 3:         # (one just sent in for a fallen one isn't traded at once)
                return
            n = len(self.e.party)
            for i in range(1, n):
                j = (self.e.active + i) % n
                if not self.e.party[j].fainted:
                    self.e.active = j
                    self.e.reset()
                    ev += [("text", "They trade places!"), self.sent(ENEMY),
                           ("text", "%s steps in!" % self.name(ENEMY))]
                    break
        elif self.rule == "fire":
            for s in (PLAYER, ENEMY):
                m = self.side(s).mon
                self.side(s).stay += 1
                if self.side(s).stay >= 3 and not m.status and not self.immune(m, "burn"):
                    m.status = "burn"
                    ev += [("sfx", "crit"), ("status", s), ("text", "The floor burns %s!" % self.name(s))]
        elif self.rule == "glow":
            for s in (PLAYER, ENEMY):
                m = self.side(s).mon
                if m.hp > 1 and data.RAD not in data.SPECIES[m.species][0]:     # (it knocks nobody out)
                    m.hp = max(1, m.hp - max(1, m.maxhp // 16))
                    ev += [("hp", s, m.hp, m.maxhp), ("text", "The glow wears %s down." % self.name(s))]
        elif self.rule == "quake" and self.turns % 3 == 0:
            ev += [("sfx", "crit"), ("text", "Aftershock!")]
            for s in (PLAYER, ENEMY):
                m = self.side(s).mon
                if braced[s]:
                    ev.append(("text", "%s braced for it." % self.name(s)))
                elif m.hp > 1:                  # (it knocks nobody out)
                    m.hp = max(1, m.hp - max(1, m.maxhp // 8))
                    ev.append(("hp", s, m.hp, m.maxhp))

    def grey_coat(self, ev):
        """Somebody nobody ever gets to talk to: now and then, when your critters are in trouble, they
        see to every one still standing, a Super Stim each, and wake and unpoison all of them."""
        m = self.p.mon
        up = [c for c in self.p.party if not c.fainted]
        if not self.friend or self.result or not up or not (
                m.fainted or m.hp * 3 < m.maxhp or sum(1 for c in up if c.status in ("sleep", "poison")) * 2 > len(up)):
            return
        if self.rnd(256) >= self.friend:
            return
        self.friend = 0
        self.met = True
        ev += [("friend", True), ("sfx", "item"), ("text", "Somebody in a grey coat is standing beside you.")]
        for c in up:
            c.hp = min(c.maxhp, c.hp + data.ITEMS["Super Stim"][2])
            if c.status in ("sleep", "poison"):
                c.status = None
                c.sleep = 0
        ev.append(("sfx", "heal"))
        if not m.fainted:
            ev.append(("hp", PLAYER, m.hp, m.maxhp))
        ev += [("text", "A Super Stim for each of your critters. Nobody sleeps, nobody's poisoned."),
               ("friend", False), ("text", "Then there's only you, and the wind.")]

    def eff_speed(self, side):
        m = side.mon
        s = m.agi * mult(side.st["spd"]) // 100
        return s // 4 if m.status == "stun" else s

    # ------------------------------------------------------------ enemy choice
    # Wild critters pick a move at random (Gen-1). Trainers score every move with AP left and
    # use the best one 3 turns in 4; on the 4th they pick by weight among the useful ones, so
    # they still vary and sometimes reach for a stat move. A trainer with "heals" in its data
    # (bosses) may spend one on a critter below a quarter HP instead of attacking.
    def enemy_move(self):
        """Enemy action this turn: a move name, STRUGGLE, or ("heal", item)."""
        m = self.e.mon
        usable = [i for i in range(len(m.moves)) if m.pp[i] > 0]
        if not usable:
            return STRUGGLE
        if not self.trainer and not self.big:
            return m.moves[usable[self.rnd(len(usable))]]
        heal = self.trainer and self.trainer.get("heals")
        if heal and self.heals_left > 0 and 0 < m.hp * 4 < m.maxhp and self.rnd(2) == 0:
            return ("heal", heal[0])
        scores = [self.ai_score(m.moves[i]) for i in usable]
        best = max(scores)
        if best <= 0:
            return m.moves[usable[self.rnd(len(usable))]]
        if self.rnd(4):
            top = [usable[j] for j, s in enumerate(scores) if s == best]
            return m.moves[top[self.rnd(len(top))]]
        r = self.rnd(sum(s for s in scores if s > 0))
        for j, s in enumerate(scores):
            if s > 0:
                if r < s:
                    return m.moves[usable[j]]
                r -= s
        return m.moves[usable[0]]

    def estimate(self, s, move, head=False):
        """Expected damage of `move` by side s's active critter on the other side's, before the
        random spread, crits included: p in 256 hits crit (double level, raw stats, as damage()
        does) and the rest use the stat stages. Accuracy is applied by ai_score."""
        me, foe = self.side(s), self.side(1 - s)
        m, t = me.mon, foe.mon
        mtype, power = data.MOVES[move][0], data.MOVES[move][1]
        if not power:
            return 0
        if mtype in data.PHYSICAL:
            a, d, sa, sd = m.str, t.end, "atk", "def"
        else:
            a, d, sa, sd = m.int, t.int, "spc", "spc"
        p = self.crit_chance(m, data.MOVES[move][4] == "high_crit", head)
        out = 0
        sore = 2 if sa == "atk" and m.status == "burn" else 1
        for lv, x, y, w in ((m.level, a * mult(me.st[sa]) // 100 // sore, d * mult(foe.st[sd]) // 100, 256 - p),
                            (2 * m.level, a, d, p)):
            if x > 255 or y > 255:
                x, y = x // 4, y // 4
            dmg = min(997, (2 * lv // 5 + 2) * power * max(1, x) // max(1, y) // 50) + 2
            if mtype in m.types:
                dmg += dmg // 2
            if mtype == data.GRIT and self.rule == "cavein":
                dmg += dmg // 2
            for tt in t.types:
                dmg = dmg * data.CHART[mtype].get(tt, 10) // 10
            out += dmg * w
        return out // 256 * 236 // 255      # 236: the mean of the 217..255 roll

    def ai_score(self, move):
        """How much the enemy trainer wants `move` now (0 = pointless). Damage moves score their
        expected damage (capped at the foe's HP, so overkill isn't preferred, with a bonus for a
        likely knockout). Status and stat moves score a share of the best attack, and only when
        they would do something."""
        me, foe = self.e, self.p
        m, t = me.mon, foe.mon
        mtype, power, acc, _, eff, chance = data.MOVES[move]
        if power:
            if self.immune(t, None, mtype):   # x0 on the type chart. (A hit too weak to estimate,
                return 0                      # 0 below, still lands for 1 or more: it scores 1.)
            dmg = self.estimate(ENEMY, move)
            acc = self.aim(acc)
            sc = min(dmg, t.hp) * acc // 100
            if dmg >= t.hp:
                sc += t.hp * acc // 200       # finishing blow
            if eff in AILS and not t.status and not self.immune(t, eff):
                sc += sc * chance // 200
            return max(1, sc)
        best = 0
        for mv in m.moves:
            if data.MOVES[mv][1]:
                best = max(best, min(self.estimate(ENEMY, mv), t.hp))
        best = max(best, 4)
        if best >= t.hp:                      # it can finish the foe: just attack
            return 0
        if eff in AILS:
            if t.status or self.immune(t, eff, mtype):
                return 0
            k = {"sleep": 12, "stun": 9, "poison": 7, "burn": 8}[eff]
            return best * k * self.aim(acc) // 1000
        if eff == "heal_half":
            if m.hp * 3 < m.maxhp:
                return best * 2
            return best // 2 if m.hp * 2 < m.maxhp else 0
        hale = m.hp * 2 > m.maxhp
        if eff in ("atk_down", "acc_down"):
            if self.immune(t, eff, mtype):
                return 0
            k = "atk" if eff == "atk_down" else "acc"
            return best // 2 if hale and foe.st[k] > -2 else 0
        if eff in ("def_up", "atk_up", "spd_up2"):
            k = {"def_up": "def", "atk_up": "atk", "spd_up2": "spd"}[eff]
            return best // 2 if hale and me.st[k] < 2 else 0
        return 0

    @staticmethod
    def immune(t, eff, mtype=None):
        """Would status effect `eff` do nothing to critter t? Poison never takes on VENOM or TECH, and
        what glows (RAD) doesn't burn.
        With mtype, the type of a status move aimed at t, a x0 on the type chart counts as well."""
        if mtype:
            for tt in t.types:
                if data.CHART[mtype].get(tt, 10) == 0:
                    return True
        return (eff == "poison" and (data.VENOM in t.types or data.TECH in t.types)
                or eff == "burn" and data.RAD in t.types)

    def enemy_heal(self, item, ev):
        """A boss spends one of its heals (the turn's action)."""
        m = self.e.mon
        self.heals_left -= 1
        m.hp = min(m.maxhp, m.hp + data.ITEMS[item][2])
        ev.append(("text", "%s used a %s!" % (self.trainer["name"], item)))
        ev.append(("sfx", "item"))
        ev.append(("hp", ENEMY, m.hp, m.maxhp))
        ev.append(("text", "%s recovered HP!" % self.name(ENEMY)))

    def enemy_act(self, emove, ev):
        if isinstance(emove, tuple):
            self.enemy_heal(emove[1], ev)
        else:
            self.use_move(ENEMY, emove, ev)

    # ------------------------------------------------------------ player actions
    def fight(self, idx, aim=0):
        """aim (3.2): 0 body, 1 head, 2 legs, 3 arms. An aimed shot costs 2 AP. Only attacks can be
        aimed, and a high-crit move has no head shot (it crits anyway)."""
        m = self.p.mon
        if all(pp <= 0 for pp in m.pp):
            move, aim = STRUGGLE, 0
        else:
            if m.pp[idx] <= 0:
                return [("text", "No AP left for that move!")]
            move = m.moves[idx]
            mv = data.MOVES[move]
            if not mv[1] or (aim == 1 and mv[4] == "high_crit"):
                aim = 0
            if aim and m.pp[idx] < 2:
                return [("text", "Not enough AP to aim!")]
        return self.turn(move, aim)

    def turn(self, pmove, aim=0):
        ev = []
        emove = self.enemy_move()
        ps, es = self.eff_speed(self.p), self.eff_speed(self.e)
        if isinstance(emove, tuple):        # items go before moves, as the player's do
            first = ENEMY
        else:
            if self.rule == "sand":
                ps, es = es, ps
            first = PLAYER if ps > es or (ps == es and self.rnd(2) == 0) else ENEMY
        order = (PLAYER, ENEMY) if first == PLAYER else (ENEMY, PLAYER)
        for s in order:
            if self.result or self.need_switch:
                break
            me = self.side(s)
            if me.mon.fainted:
                continue
            if s == PLAYER:
                self.use_move(s, pmove, ev, aim)
            else:
                self.enemy_act(emove, ev)
            if self.check_faints(ev):
                break
            self.residual(s, ev)
            if self.check_faints(ev):
                break
        self.arena(ev)
        self.grey_coat(ev)
        return ev

    def enemy_only(self, ev):
        """Enemy acts after the player used an item / switched / failed to run or catch. Poison
        then ticks on both sides, as it does in turn(): the player's too, unless the battle is
        over or the player's critter already went down (a fainted one never ticks twice)."""
        if self.result:
            return ev
        self.enemy_act(self.enemy_move(), ev)
        if not self.check_faints(ev):
            self.residual(ENEMY, ev)
            self.check_faints(ev)
        if not self.result and not self.need_switch:
            self.residual(PLAYER, ev)
            self.check_faints(ev)
        self.arena(ev)
        self.grey_coat(ev)
        return ev

    def switch(self, idx):
        ev = []
        if idx == self.p.active or self.p.party[idx].fainted:
            return [("text", "Can't switch to that one.")]
        forced = self.need_switch
        if not forced:
            ev.append(("text", "%s, fall back!" % self.p.mon.species))
        self.p.active = idx
        self.p.reset()
        self.participants.add(idx)
        self.need_switch = False
        ev.append(self.sent(PLAYER))
        ev.append(("text", "You're up, %s!" % self.p.mon.species))
        return ev if forced else self.enemy_only(ev)

    def use_item(self, item, idx=None):
        if self.bag.get(item, 0) <= 0:
            return [("text", "You have no %s." % item)]
        kind = data.ITEMS[item][1]
        if kind == "catch":
            return self.throw(item)
        if kind == "kit":                       # carried, never used up
            return [("text", "It won't have any effect.")]
        target = self.p.party[self.p.active if idx is None else idx]
        ev = []
        if kind == "heal":
            if target.fainted or target.hp >= target.maxhp:
                return [("text", "It won't have any effect.")]
            got = min(target.maxhp - target.hp, data.ITEMS[item][2])
            target.hp += got
            if target is self.p.mon:
                ev.append(("hp", PLAYER, target.hp, target.maxhp))
            ev.append(("text", "%s recovered HP!" % target.species))
            m = self.e.mon
            if self.rule == "cut" and m.hp < m.maxhp:
                m.hp = min(m.maxhp, m.hp + got)
                ev += [("hp", ENEMY, m.hp, m.maxhp), ("text", "%s takes a cut!" % self.name(ENEMY))]
        elif kind == "cure":
            if target.status != data.ITEMS[item][2]:
                return [("text", "It won't have any effect.")]
            target.status = None
            if target is self.p.mon:
                self.p.stay = -1                # (the floor starts counting again from the next turn)
            ev.append(("status", PLAYER))
            ev.append(("text", "%s was cured!" % target.species))
        elif kind == "revive":
            if not target.fainted:
                return [("text", "It won't have any effect.")]
            target.revive(data.ITEMS[item][2])          # (never the critter out there: it is up)
            ev.append(("text", "%s is back on its feet!" % target.species))
        elif kind == "ap":
            if not target.restore_ap(data.ITEMS[item][2]):
                return [("text", "It won't have any effect.")]
            ev.append(("text", "%s's moves are rested." % target.species))
        self.spend(item)
        ev.insert(0, ("text", "Used %s." % item))
        return self.enemy_only(ev)

    def spend(self, item):
        self.bag[item] -= 1
        self.used[item] = self.used.get(item, 0) + 1

    def throw(self, item):
        ev = []
        if self.trainer:
            return [("text", "You can't snare a trainer's critter!")]
        if self.big and "again" not in self.fixed:
            return [("text", "It's far too strong to snare!")]
        self.spend(item)
        ev.append(("text", "You threw a %s!" % item))
        ev.append(("sfx", "throw"))
        ok, shakes = self.catch_roll(self.e.mon, data.ITEMS[item][2])
        if ok:
            ev.append(("sfx", "catch"))
            ev.append(("text", "Snared! %s is yours!" % self.e.mon.species))
            self.result = "caught"
            return ev
        ev.append(("text", ("It tore right out!", "It wriggled loose!", "So close! It slipped out!",
                             "Argh! It chewed through!")[min(shakes, 3)]))
        return self.enemy_only(ev)

    def catch_roll(self, m, factor):
        """Gen-1 catch: returns (caught, shakes)."""
        r1 = self.rnd(256)
        sv = 25 if m.status == "sleep" else (12 if m.status else 0)
        if r1 < sv:
            return True, 3
        r1 -= sv
        rate = data.SPECIES[m.species][2]
        w = (m.maxhp * 255 // factor) // max(m.hp // 4, 1)
        x = min(w, 255)
        if r1 <= rate:
            if w > 255 or self.rnd(256) <= x:
                return True, 3
        y = rate * 100 // 255
        z = y * x // 255 + (10 if m.status == "sleep" else 5 if m.status else 0)
        return False, (0 if z < 10 else 1 if z < 30 else 2 if z < 70 else 3)

    def run(self):
        if self.trainer:
            return [("text", "%s blocks the way out!" % self.trainer["name"])]
        self.runs += 1
        ps, es = self.p.mon.agi, self.e.mon.agi
        b = (es // 4) % 256
        if ps >= es or b == 0 or ps * 32 // b + 30 * self.runs > 255 or \
                self.rnd(256) < ps * 32 // b + 30 * self.runs:
            self.result = "run"
            return [("sfx", "run"), ("text", "You slipped away!")]
        return self.enemy_only([("text", "Couldn't get away!")])

    def aim(self, acc):
        """A move's accuracy on this ground."""
        return acc * 3 // 4 if self.rule == "smoke" and acc < 95 else acc

    # ------------------------------------------------------------ move resolution
    def use_move(self, s, move, ev, aim=0):
        me, foe = self.side(s), self.side(1 - s)
        m, t = me.mon, foe.mon
        # status that blocks acting
        if m.status == "sleep":
            m.sleep -= 1
            if m.sleep > 0:
                ev.append(("text", "%s is out like a light." % self.name(s)))
                return
            m.status = None
            ev.append(("status", s))
            ev.append(("text", "%s woke up!" % self.name(s)))
            return
        if m.status == "stun" and self.rnd(256) < 63:
            ev.append(("text", "%s is stunned stiff!" % self.name(s)))
            return
        if move == STRUGGLE:
            mtype, power, acc, eff, chance = None, 50, 100, None, 0
        else:
            i = m.moves.index(move)
            m.pp[i] -= 2 if aim else 1
            mtype, power, acc, _, eff, chance = data.MOVES[move]
        ev.append(("text", "%s used %s!" % (self.name(s), move)))
        # accuracy (status moves that only raise the user's stats never miss)
        self_target = eff in ("def_up", "atk_up", "spd_up2", "heal_half")
        if not self_target:
            thr = self.aim(acc) * 255 // 100
            thr = thr * mult(me.st["acc"]) // 100 * mult(-foe.st["eva"]) // 100
            if aim:                         # an aimed shot hits 7 times in 8
                thr = thr * 7 // 8
            thr = max(1, min(255, thr))
            if self.rnd(256) >= thr:
                ev.append(("sfx", "miss"))
                ev.append(("text", "But it missed!"))
                return
        if power:
            crit = self.crit_roll(m, eff == "high_crit", aim == 1)
            dmg, e10 = self.damage(m, me, t, foe, mtype, power, crit)
            if e10 == 0:
                ev.append(("text", "%s shrugs it off." % self.name(1 - s)))
                return
            t.hp = max(0, t.hp - dmg)
            ev.append(("sfx", "crit" if crit else "super" if e10 > 10 else "weak" if e10 < 10 else "hit"))
            ev.append(("hp", 1 - s, t.hp, t.maxhp))
            if crit:
                ev.append(("text", "A critical hit!"))
            if e10 > 10:
                ev.append(("text", "It hits a weak spot!"))
            elif e10 < 10:
                ev.append(("text", "It barely leaves a mark..."))
            if move == STRUGGLE:
                m.hp = max(0, m.hp - max(1, dmg // 2))
                ev.append(("hp", s, m.hp, m.maxhp))
                ev.append(("text", "%s is hit with recoil!" % self.name(s)))
            if eff and eff != "high_crit" and not t.fainted and self.rnd(100) < chance:
                self.apply_effect(s, eff, ev, secondary=True)
            if aim > 1 and not t.fainted:   # a hit leg slows it, a hit arm weakens it (to -2)
                k = "spd" if aim == 2 else "atk"
                if foe.st[k] > -2:
                    foe.st[k] -= 1
                    ev.append(("text", "%s's %s fell!" % (self.name(1 - s), "AGI" if aim == 2 else "STR")))
        elif eff:
            if not self_target and self.immune(t, None, mtype):   # x0 on the type chart: no effect
                ev.append(("text", "%s shrugs it off." % self.name(1 - s)))
                return
            self.apply_effect(s, eff, ev, secondary=False)

    @staticmethod
    def crit_chance(m, high, head=False):
        """Crit odds in 256: base AGI // 2, x8 for a high-crit move, x4 for a head shot, cap 255."""
        b = data.SPECIES[m.species][1][3] // 2
        return min(255, b * 8 if high else b * 4 if head else b)

    def crit_roll(self, m, high, head=False):
        return self.rnd(256) < self.crit_chance(m, high, head)

    def damage(self, m, me, t, foe, mtype, power, crit):
        if mtype is None or mtype in data.PHYSICAL:
            a, d, sa, sd = m.str, t.end, "atk", "def"
        else:
            a, d, sa, sd = m.int, t.int, "spc", "spc"
        lvl = m.level
        if crit:
            lvl *= 2
        else:
            a = a * mult(me.st[sa]) // 100
            d = d * mult(foe.st[sd]) // 100
            if sa == "atk" and m.status == "burn":      # a burn halves STR, but not a critical hit's
                a //= 2
        if a > 255 or d > 255:
            a, d = a // 4, d // 4
        a, d = max(1, a), max(1, d)
        dmg = min(997, (2 * lvl // 5 + 2) * power * a // d // 50) + 2
        if mtype and mtype in m.types:
            dmg += dmg // 2
        if mtype == data.GRIT and self.rule == "cavein":
            dmg += dmg // 2
        e10 = 10
        if mtype:
            for tt in t.types:
                k = data.CHART[mtype].get(tt, 10)
                dmg = dmg * k // 10
                e10 = e10 * k // 10
        if e10 == 0:
            return 0, 0
        if dmg > 1:
            r = 0
            while r < 217:
                r = self.rnd(256)
            dmg = dmg * r // 255
        return max(1, dmg), e10

    def apply_effect(self, s, eff, ev, secondary):
        me, foe = self.side(s), self.side(1 - s)
        t = foe.mon
        if eff in AILS:
            if t.status:
                if not secondary:
                    ev.append(("text", "But it failed!"))
                return
            if self.immune(t, eff):
                if not secondary:
                    ev.append(("text", "%s shrugs it off." % self.name(1 - s)))
                return
            t.status = eff
            if eff == "sleep":
                t.sleep = 1 + self.rnd(7)
            ev.append(("status", 1 - s))
            ev.append(("text", "%s %s" % (self.name(1 - s), {"poison": "was poisoned!", "stun": "is stunned!",
                                                              "sleep": "fell asleep!", "burn": "was burned!"}[eff])))
        elif eff in ("atk_down", "acc_down", "def_down"):
            k = eff[:3]
            if foe.st[k] <= -6:
                ev.append(("text", "Nothing happened!"))
                return
            foe.st[k] -= 1
            ev.append(("text", "%s's %s fell!" % (self.name(1 - s), "STR" if k == "atk" else
                                                   "END" if k == "def" else "accuracy")))
        elif eff in ("def_up", "atk_up", "spd_up2"):
            k, n = {"def_up": ("def", 1), "atk_up": ("atk", 1), "spd_up2": ("spd", 2)}[eff]
            if me.st[k] >= 6:
                ev.append(("text", "Nothing happened!"))
                return
            me.st[k] = min(6, me.st[k] + n)
            if k == "def":
                self.braced[s] = True
            ev.append(("text", "%s's %s %s!" % (self.name(s), {"def": "END", "atk": "STR", "spd": "AGI"}[k],
                                                 "rose sharply" if n > 1 else "rose")))
        elif eff == "heal_half":
            m = me.mon
            if m.hp >= m.maxhp:
                ev.append(("text", "But it failed!"))
                return
            m.hp = min(m.maxhp, m.hp + m.maxhp // 2)
            ev.append(("hp", s, m.hp, m.maxhp))
            ev.append(("text", "%s repaired itself!" % self.name(s)))

    def residual(self, s, ev):
        m = self.side(s).mon
        if m.status in ("poison", "burn") and not m.fainted:
            m.hp = max(0, m.hp - max(1, m.maxhp // 16))
            ev.append(("hp", s, m.hp, m.maxhp))
            ev.append(("text", ("Venom eats at %s!" if m.status == "poison" else "The burn stings %s!") % self.name(s)))

    # ------------------------------------------------------------ fainting / end of battle
    def check_faints(self, ev):
        """Handle any fainted active critter. Returns True if the turn must stop."""
        stop = False
        if self.e.mon.fainted:
            stop = True
            ev.append(("sfx", "faint"))
            ev.append(("faint", ENEMY))
            ev.append(("text", "%s went down!" % self.name(ENEMY)))
            self.award_exp(ev)
            nxt = self.e.next_alive()
            if nxt >= 0:
                self.e.active = nxt
                self.e.reset()
                self.e.stay = -1                # (sent in as the turn ends: it has stood for none yet)
                self.participants = {self.p.active} if not self.p.mon.fainted else set()
                ev.append(self.sent(ENEMY))
                ev.append(("text", "%s lets %s loose!" % (self.trainer["name"], self.e.mon.species)))
            elif self.p.next_alive() >= 0:      # a win needs a critter still standing: a double
                self.result = "win"             # KO that leaves none is a loss (below), no prize
                if self.trainer:
                    self.caps_won = self.trainer.get("reward", 20) * self.e.mon.level
                    ev.append(("text", "You beat %s!" % self.trainer["name"]))
                    ev.append(("text", "%s pays up: %d caps." % (self.trainer["name"], self.caps_won)))
                elif not self.fixed:        # 1.4: wild fights pay a little, too (a critter on its
                    self.caps_won = data.WILD_CAPS * self.e.mon.level
                    ev.append(("text", "You found %d caps in the %s." % (self.caps_won, self.where)))  # tile: "won")
        if self.p.mon.fainted:
            stop = True
            ev.append(("sfx", "faint"))
            ev.append(("faint", PLAYER))
            ev.append(("text", "%s went down!" % self.p.mon.species))
            self.participants.discard(self.p.active)
            if self.result != "win":
                if self.p.next_alive() >= 0:
                    self.need_switch = True
                else:
                    self.result = "lose"
                    ev.append(("text", "No critters left to fight!"))
                    ev.append(("text", "The heat takes you..."))
        return stop

    def award_exp(self, ev):
        e = self.e.mon
        alive = [i for i in self.participants if not self.p.party[i].fainted]
        n = data.SPECIES[e.species][3] * e.level // 7
        if self.trainer:
            n = n * data.TRAINER_BASE_EXP_BONUS // 10
        n = max(1, n // max(1, len(alive)))     # (no fighter left standing: the bench halves it all)
        bench = [i for i, m in enumerate(self.p.party) if i not in alive and not m.fainted]
        for i in sorted(alive) + bench:         # the bench: every other critter still standing
            m = self.p.party[i]
            k = n if i in alive else max(1, n // 2)
            if i in alive:
                ev.append(("text", "%s gained %d EXP!" % (m.species, k)))
            elif i == bench[0]:
                ev.append(("text", "The rest got %d EXP." % k))
            for msg in m.gain_exp(k):
                if "grew to" in msg:
                    ev.append(("sfx", "levelup"))
                    if i == self.p.active:
                        ev.append(("hp", PLAYER, m.hp, m.maxhp))
                ev.append(("text", msg))
