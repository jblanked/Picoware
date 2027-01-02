# dbound/cheats.py - the testers' CHEATS page: jump to a chapter or a place, change the party, the bag
# and what people think of you. OPTIONS turns it on. menus.py loads this file when the page opens and
# close() unloads it, so it costs no memory in play. Nothing else may import it.
from dbound import blackbox, data, world
from dbound.book import Book
from dbound.menus import window
from dbound.mon import Mon
from dbound.ui import S0, S2, S3, F_S, F_M, F_B


class Cheats:
    def __init__(self, a):
        self.a = a
        self.pick = ()                          # the list a row opened
        a.d_cheats, a.k_cheats, a.d_pick, a.k_pick = self.d_page, self.k_page, self.d_pick, self.k_pick
        a.mode = "cheats"
        blackbox.mark("cheats")
        a.redraw()

    def close(self):
        a = self.a
        # MicroPython keeps the value of a deleted attribute in memory, and this whole module with it
        a.d_cheats = a.k_cheats = a.d_pick = a.k_pick = None
        del a.d_cheats, a.k_cheats, a.d_pick, a.k_pick
        from sys import modules
        modules.pop("dbound.cheats", None)
        del modules["dbound"].cheats
        a.free_memory()

    # Rows 0 to 2 open a list, the others change something where they stand.
    def rows(self):
        w = self.a.w
        return (("GO TO CHAPTER", ">"), ("GO TO A PLACE", ">"), ("ADD A CRITTER", ">"),
                ("BOSS TRIES", str(self.a.sel.get("tries", 1))),
                ("NO FIGHTS ON ROADS", "ON" if w.peace else "OFF"), ("EASY WINS", "ON" if w.easy else "OFF"),
                ("HEAL EVERYONE", ""), ("LEVELS", "Lv%d" % w.party[0].level if w.party else "-"),
                ("CAPS", str(w.caps)), ("FILL THE BAG", ""),
                ("ALL FIELD NOTES", str(sum(1 for n in data.NOTES if w.has_note(n[0])))),
                ("KARMA", "%+d" % w.karma)) + tuple(
                    (name.upper(), "%+d" % w.rep.get(key, 0)) for key, name in data.FACTIONS) + (
                        ("START NEW GAME+", ""),)

    def show(self, title, rows, sel, hint):
        g = self.a.g
        g.clear(S0)
        g.box(0, 0, 320, 320)
        g.text(16, 14, title, S3, F_B)
        top = window(sel, len(rows), 13)
        self.a.arrows(296, 34, 286, top, len(rows), 13)
        for i in range(top, min(len(rows), top + 13)):
            y = 42 + (i - top) * 19
            if i == sel:
                g.cursor(16, y)
            g.text(30, y, rows[i][0], S3, F_M)
            g.right(288, y, rows[i][1], S3, F_M)
        g.text(16, 300, hint, S2, F_S)

    def d_page(self):
        self.show("CHEATS", self.rows(), self.a.sel.get("cheat", 0), "A use   Left/Right change   B back")

    def k_page(self, k):
        w, i = self.a.w, self.a.sel.get("cheat", 0)
        d = -1 if k == "left" else 1
        if k in ("up", "down"):
            self.a.cyc("cheat", k, len(self.rows()))
        elif k in ("b", "start"):
            self.close()
            self.a.mode = "start"
        elif i < 3:
            if k == "a":
                self.open_pick(i)
        elif i == 3:                            # (it only matters to the next GO TO CHAPTER)
            self.a.sel["tries"] = (self.a.sel.get("tries", 1) - 1 + d) % 3 + 1
        elif i == 12 + len(data.FACTIONS):
            if k == "a":
                return self.a.ask(["Start NEW GAME+ with", "this party behind you?"], self.new_run)
        else:
            self.a.snd.sfx("blip")
            self.cheat()
            if i == 4:
                w.peace = not w.peace
            elif i == 5:
                w.easy = not w.easy
            elif i == 6:
                w.heal_all()
            elif i == 7:
                w.party[:] = [self.relevel(m, m.level + 5 * d) for m in w.party]
            elif i == 8:
                w.caps = max(0, w.caps + 1000 * d)
            elif i == 9:
                for it in data.BAG:
                    w.bag[it] = 1 if data.ITEMS[it][1] == "kit" else max(20, w.bag.get(it, 0))
            elif i == 10:
                for n in data.NOTES:
                    w.find_note(n[0])
            elif i == 11:
                w.karma += d
            else:
                f = data.FACTIONS[i - 12][0]
                w.rep[f] = w.rep.get(f, 0) + d
        self.a.redraw()

    def cheat(self):
        """This game is a tester's from here on: the save report says so, and SAVE asks first."""
        w = self.a.w
        if not w.stats.get("cheats"):
            w.cheated = True
        w.count("cheats")

    def new_run(self):
        old = self.a.w
        self.cheat()
        old.seal_legacy()
        self.a.w = w = old.new_game_plus(seed=old.rnd.s)
        w.peace, w.easy, w.cheated = old.peace, old.easy, True
        self.close()
        self.a.evict_tiles()
        self.a.enter_world()
        self.a.redraw()

    def relevel(self, m, lv):
        """The critter at another level, in the form and with the moves that level gives."""
        lv = max(2, min(100, lv))
        n = Mon(m.species, lv, dvs=m.dvs)
        while n.next_form():
            n = Mon(n.next_form(), lv, dvs=m.dvs)
        self.a.w.own(n.species)
        return n

    def open_pick(self, i):
        """The list behind row i: chapters (cheats.txt), every map there is, or every critter."""
        st = self.a.vm.storage
        if i == 0:
            self.pick = [[s.strip() for s in c.split("|")] for c in Book("cheats.txt").block(st, "chapters") or ()]
        elif i == 1:
            self.a.free_memory()
            self.pick = [(m, "") for m in world.MAPBOOK.ids(st)]
            world.MAPBOOK.forget()              # (its index was built among those names: read it afresh)
        else:
            self.pick = [(s, "/".join(data.SPECIES[s][0])) for s in data.DEX]
        self.a.sel["pick"] = 0
        self.a.mode = "pick"

    def d_pick(self):
        c = self.a.sel.get("cheat", 0)
        self.show(("CHAPTER", "PLACE", "CRITTER")[c], [(p[0], p[1] if c == 2 else "") for p in self.pick],
                        self.a.sel["pick"], "A choose   Left/Right ten rows   B back")

    def k_pick(self, k):
        w, n, i, c = self.a.w, len(self.pick), self.a.sel["pick"], self.a.sel.get("cheat", 0)
        if k in ("up", "down") and n:
            self.a.cyc("pick", k, n)
        elif k in ("left", "right") and n:
            self.a.sel["pick"] = max(0, min(n - 1, i + (10 if k == "right" else -10)))
        elif k != "a" or not n:
            self.pick, self.a.mode = (), "cheats"
        elif c == 2:
            if not w.room():
                self.a.say(["Your party and the box", "are full."])
                return self.a.run_q()
            self.cheat()
            w.add_caught(Mon(self.pick[i][0], w.party[0].level if w.party else 5, w.rnd))
            w.flags.add("starter")
            self.a.snd.sfx("item")
            self.pick, self.a.mode = (), "cheats"
        else:
            name = self.pick[i][0 if c else 1]
            if world.get_map(name) is None:     # (the card can't give it right now)
                self.a.say(world.NO_MAP)
                return self.a.run_q()
            self.cheat()
            if c == 0:
                self.chapter(self.pick[:i + 1])
            self.land(name)
            self.close()
            self.a.evict_tiles()
            self.a.enter_world()
        self.a.redraw()

    def land(self, name):
        """Stand on a free cell beside one of the map's ways out, on plain ground if there is any."""
        w = self.a.w
        w.load_map(name, 0, 0, "down")
        best = None
        for x, y in w.m["warps"]:
            for face, (dx, dy) in world.DIRS.items():
                a, b = x + dx, y + dy
                if 0 <= a < w.w and 0 <= b < w.h and (a, b) not in w.m["warps"] and not w.blocked(a, b) \
                        and not w.bad_air(a, b):
                    plain = w.tile(a, b) not in ":~w^v<>"
                    if plain or best is None:
                        best = (a, b, face)
                    if plain:
                        break
        if best:
            w.load_map(name, *best)

    def chapter(self, rows):
        """Set the story to the start of the last of these chapters: the bosses before it beaten,
        everything else open. Your critters, dex, notes and what you carry stay."""
        w = self.a.w
        w.flags = type(w.flags)(f for f in w.flags if f.split(":")[0] in ("own", "seen", "note", "past")
                                or f[:13] == "echo:starter:")
        for s in [s for s in w.stats if s.split(":")[0] in ("tier", "lost")]:
            del w.stats[s]
        for row in rows:
            new = row[4].split()
            w.flags.update(new)
            if new[0][:5] == "beat:":
                w.stats["tier:" + new[0][5:]] = self.a.sel.get("tries", 1)
        lv = int(rows[-1][2])
        if not w.party:
            w.give_starter(data.STARTERS[0])
        for sp in rows[-1][3].split():
            if len(w.party) < 4:
                w.add_caught(Mon(sp, 2, w.rnd))
        for j, m in enumerate(w.party):         # (nobody is made weaker)
            want = lv - 3 if j else lv
            if m.level < want:
                w.party[j] = self.relevel(m, want)
        w.heal_all()
