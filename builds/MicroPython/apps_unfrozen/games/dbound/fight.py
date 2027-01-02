# dbound/fight.py - battle screen controller (mixin for App).
# Plays the engine's event list back as queued steps: text waits for A, HP bars drain over a
# few frames, fainted critters sink out of view, and the menu returns when the turn is over.
from dbound import art, data, blackbox
from dbound.battle import Battle, PLAYER, ENEMY
from dbound.ui import pages, S0, S3, TEXT_Y


class Fight:
    def start_battle(self, enemy_party, trainer):
        w = self.w
        if not w.party:                 # (CHEATS can put you before a boss with nobody at your side)
            self.front(self.pg(["You need a critter for", "that."]))
            return
        if w.easy:                      # CHEATS: EASY WINS
            for m in enemy_party:
                m.hp = 1
        rule = trainer.get("rule") if trainer else None
        self.bt = Battle(w.party, enemy_party, w.rnd, trainer=trainer, bag=w.bag,
                         rule=rule[0] if rule and w.allows(rule[1]) else None,
                         where=w.m.get("den", (0, "scrub"))[1])
        self.friend = False             # the Grey Coat is on the screen
        self.bt.friend = w.grey_luck()
        w.count("trainer" if self.bt.trainer else "wild")   # (a critter that stood on its tile: wild)
        self.dmon = [None, None]        # critter currently shown on each side
        self.disp = [0, 0]              # HP shown on each side's bar (animates)
        self.dmax = [0, 0]              # and the maximum beside it (a level-up raises it on cue)
        self.hide = [True, True]
        self.sink = [0, 0]
        self.bsel = 0
        self.msel = 0
        self.aim = 0                    # Drop A: 0 body, 1 head, 2 legs, 3 arms (after Wren's lesson)
        self.snared = False
        self.bstate = "events"
        self.snd.music("battle")
        self.snd.sfx("encounter")
        self.front([("anim", self.a_wipe()), ("do", self.enter_battle)])

    def enter_battle(self):
        art.drop_portraits()
        bt = self.bt
        n = bt.trainer or bt.fixed
        blackbox.mark("battle %s %s Lv%d" % (n["id"] if n else "wild", bt.e.mon.species, bt.e.mon.level))
        self.mode = "battle"
        self.play(bt.start())

    def play(self, ev):
        """Engine events -> queued steps (inserted at the front, then after_turn)."""
        bt = self.bt
        items, last_enemy_faint, thrown = [], -1, False
        for e in ev:
            k = e[0]
            if k == "text":
                if thrown:                  # first text after a throw that wasn't "catch":
                    items.append(("do", self.b_snare, False))   # it broke free
                    thrown = False
                items += [("say", p) for p in pages(e[1])]
            elif k == "sfx" and e[1] == "throw":
                items += [("do", self.b_snare, True), ("sfx", "throw"), ("wait", 450)]
                thrown = True
            elif k == "sfx" and e[1] == "catch":
                thrown = False
                items += [("sfx", "catch"), ("wait", 900)]
            elif k == "sfx":
                items.append(("sfx", e[1]))
            elif k == "hp":
                items.append(("anim", self.a_hp(e[1], e[2], e[3])))
            elif k == "faint":
                items.append(("anim", self.a_faint(e[1])))
                if e[1] == ENEMY:
                    last_enemy_faint = len(items)
            elif k == "friend":
                items.append(("do", setattr, self, "friend", e[1]))
            elif k == "send":
                items.append(("do", self.b_send, e[1], e[2], e[3]))
        if bt.result == "win" and last_enemy_faint >= 0:
            items.insert(last_enemy_faint, ("jingle", "victory", ""))   # then silence
        items.append(("do", self.after_turn))
        self.front(items)

    def act(self, ev):
        """Run a player action's events from an input handler."""
        self.bstate = "events"
        self.last_page = None
        self.play(ev)
        self.run_q()

    def b_snare(self, on):
        """Thrown snare: the wild critter vanishes into it (and pops back out on a miss)."""
        self.snared = on
        self.hide[ENEMY] = on

    def b_send(self, side, hp, mx):
        sd = self.bt.p if side == PLAYER else self.bt.e
        m = sd.mon
        self.dmon[side] = m
        self.disp[side] = hp            # (not m.hp: that is already the end of the turn)
        self.dmax[side] = mx
        self.hide[side] = False
        self.sink[side] = 0
        if side == ENEMY:
            self.w.see(m.species)
        self.snd.sfx("blip")

    def after_turn(self):
        bt = self.bt
        if bt.result:
            self.end_battle()
        elif bt.need_switch:
            self.open_party("forced")
        else:
            self.bstate = "menu"
            self.last_page = None

    def end_battle(self):
        bt, w = self.bt, self.w
        r = bt.result
        w.count(r)                      # win / lose / run / caught
        for it, n in bt.used.items():
            w.count("use:" + it, n)
        if bt.met:
            w.stats["grey:at"] = w.fights()
            w.count("grey:met")
            w.flags.add("echo:grey_coat")
        items = []
        n = bt.trainer or bt.fixed      # who stood there: a trainer, or a wild critter on its tile
        told = ()                       # jobs their "won", "caught" or "lost" line moved along
        if r == "caught":
            m = bt.e.mon
            if w.add_caught(m) == "storage":
                items += self.pg(["Your party is full, so", "%s is in the box." % m.species,
                                  "Use a storage terminal:", "Doc's or Hillsboro's."])
            else:
                items += self.pg(["%s joined your" % m.species, "party!"])
            if n:
                told = w.beat_trainer(n, 0, "caught")
        elif r == "win" and n:
            told = w.beat_trainer(n, bt.caps_won)
            after = n.get("after", () if bt.fixed else ["..."])
            if not isinstance(after, str):      # (a dialogue tree plays after the fade instead)
                items += self.pg(after) if bt.fixed else self.tell(n, [" ".join(after)])
                if "note" in n:
                    items.append(("do", self.got_note, n["note"]))
        elif r == "lose" and n:
            told = w.lost_to(n)
        elif r == "win":
            w.caps += bt.caps_won
            w.count("wildcaps", bt.caps_won)    # (trainer prizes are known from the beat: flags)
            if data.TECH in bt.e.mon.types and "job:boparts" in w.flags and w.stats.get("parts", 0) < 3:
                w.count("parts")                # Bo's Parts: a wild machine drops one until he has three
                items += [("sfx", "item")] + self.pg(["It dropped a scrap part!"])
        for t in told:
            items += self.job_says(t)
        for m in w.party:
            if r in ("win", "caught") and not m.fainted and m.next_form():
                items += self.pg(["%s is changing..." % m.species]) + [("do", self.evolve, m)]
        items.append(("do", self.leave_battle, r, n))
        self.front(items)

    def evolve(self, m):
        old = m.species
        m.evolve()
        self.w.own(m.species)
        self.w.count("evolved")
        art.drop_portraits()
        self.front([("sfx", "levelup"), ("wait", 700)] + self.pg(["%s became" % old, "%s!" % m.species]))

    def leave_battle(self, r, trainer):
        blackbox.mark("battle end " + r)    # before the portraits are dropped: battle-time heap
        self.bt = None
        self.dmon = [None, None]
        art.drop_portraits()
        w = self.w
        self.mode = "world"
        items = [("anim", self.a_fade())]
        if r == "lose":
            w.blackout()
            self.evict_tiles()                  # a map change without a warp
            blackbox.mark("map " + w.map)       # the blackout moved us (PLAYTEST-2, finding 5)
            who = next((n["name"] for n in w.npcs if n.get("role") == "doc"), "Doc")
            items += self.story("OUT COLD", "...You wake up on a cot back in town.",    # Peebles or Hillsboro
                                "%s: Out cold, eh? Your critters are fine." % who,
                                "Don't push so hard out there, courier.")
        elif r == "win" and trainer and (trainer.get("boss") or trainer.get("ending")):
            items += [("jingle", "victory"), ("wait", 2400)]
            items.append(("do", self.auto_save))
        if trainer and trainer["id"] == "mark":
            items.append(("do", self.contract_here))
        after = trainer.get("after") if r == "win" and trainer else None
        if isinstance(after, str):              # a dialogue tree after the fade (and any ending pages)
            items.append(("do", self.open_talk, after, trainer))
        else:                                   # (a tree looks for new messages itself, at its end)
            items.append(("do", self.check_mail))
        self.snd.music(w.m.get("music", "town"))
        self.front(items)

    # ---- animations
    def a_hp(self, side, hp, mx):
        self.dmax[side] = mx
        cur = self.disp[side]
        if self.dmon[side] is None or cur == hp:
            self.disp[side] = hp
            return
        for i in range(1, 7):
            self.disp[side] = cur + (hp - cur) * i // 6
            self.frame()
            yield 40

    def a_faint(self, side):
        if self.dmon[side] is None:
            return
        for s in (24, 60, 96):
            self.sink[side] = s
            self.frame()
            yield 60
        self.sink[side] = 0
        self.hide[side] = True

    # ---- screen + input
    def d_battle(self):
        self.bv.draw(self)
        if self.page is not None:
            return
        if self.bstate == "menu":
            self.bv.menu(self.bt.p.mon, self.bsel)
        elif self.bstate == "moves":
            m = self.bt.p.mon
            ok = "aim" in self.w.flags and self.msel < len(m.moves) and m.pp[self.msel] \
                and data.MOVES[m.moves[self.msel]][1]
            self.bv.moves(m, self.msel, self.aim if ok else None)
        elif self.last_page:
            self.g.textbox(self.last_page, more=False)
        else:
            self.g.box(0, TEXT_Y, 320, 96)

    def k_battle(self, k):
        bt = self.bt
        if self.bstate == "menu":
            if k in ("up", "down"):
                self.bsel ^= 2
            elif k in ("left", "right"):
                self.bsel ^= 1
            elif k == "a":
                self.snd.sfx("blip")
                c = self.bsel
                if c == 0:
                    self.bstate = "moves"
                    self.msel = min(self.msel, len(bt.p.mon.moves) - 1)
                elif c == 1:
                    self.open_party("battle")
                    return
                elif c == 2:
                    self.open_bag("battle")
                    return
                else:
                    self.act(bt.run())
                    return
            self.redraw()
        elif self.bstate == "moves":
            m = bt.p.mon
            n = len(m.moves)
            mv = data.MOVES[m.moves[self.msel]]
            if k in ("up", "down"):
                self.msel = (self.msel + (1 if k == "down" else -1)) % n
                self.aim = 0
            elif k in ("left", "right") and "aim" in self.w.flags and mv[1] and m.pp[self.msel]:
                d = 1 if k == "right" else 3
                self.aim = (self.aim + d) % 4
                if self.aim == 1 and mv[4] == "high_crit":     # it crits anyway: no head shot
                    self.aim = (self.aim + d) % 4
            elif k == "b":
                self.bstate = "menu"
                self.aim = 0
            elif k == "a":
                self.snd.sfx("blip")
                a, self.aim = self.aim, 0
                name = m.moves[self.msel]       # (a level-up in the turn can push it off the list)
                ev = bt.fight(self.msel, a)
                if a and ("text", "%s used %s!" % (m.species, name)) in ev:
                    self.w.count("aim")         # counted when fired: not asleep, stunned or out first
                self.act(ev)
                return
            self.redraw()
