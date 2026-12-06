# dbound/fight.py - battle screen controller (mixin for App).
# Plays the engine's event list back as queued steps: text waits for A, HP bars drain over a
# few frames, fainted critters sink out of view, and the menu returns when the turn is over.
from dbound import art, data, blackbox
from dbound.battle import Battle, PLAYER, ENEMY
from dbound.ui import pages, S0, S3, TEXT_Y


class Fight:
    def start_battle(self, enemy_party, trainer):
        w = self.w
        self.bt = Battle(w.party, enemy_party, w.rnd, trainer=trainer, bag=w.bag)
        w.count("trainer" if trainer else "wild")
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
        blackbox.mark("battle %s %s Lv%d" % (bt.trainer["id"] if bt.trainer else "wild",
                                              bt.e.mon.species, bt.e.mon.level))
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
        items = []
        if r == "caught":
            m = bt.e.mon
            if w.add_caught(m) == "storage":
                items += self.pg(["Your party is full, so", "%s is in the box." % m.species,
                                  "Use a storage terminal:", "Doc's clinic or Tinroof."])
            else:
                items += self.pg(["%s joined your" % m.species, "party!"])
        elif r == "win" and bt.trainer:
            n = bt.trainer
            w.beat_trainer(n, bt.caps_won)
            items += self.pg(n.get("after", ["..."]))
            if "note" in n:
                items.append(("do", self.got_note, n["note"]))
        elif r == "win":
            w.caps += bt.caps_won
            w.count("wildcaps", bt.caps_won)    # (trainer prizes are known from the beat: flags)
        items.append(("do", self.leave_battle, r, bt.trainer))
        self.front(items)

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
            items += self.pg(["...You wake up on a cot", "back in town."])   # Dry Wells or Tinroof
            items += self.pg(["%s: Out cold, eh?" % who, "Your critters are fine."])
            items += self.pg(["Don't push so hard out", "there, courier."])
        elif r == "win" and trainer and trainer.get("ending"):
            items += [("jingle", "victory"), ("wait", 2400)]
            for page in trainer["ending"]:
                items += self.pg(page)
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
