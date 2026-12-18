# dbound/box.py - the storage terminal in Doc's clinic (mixin for App). Two lists, the party
# and the box: Left/Right switches between them, A opens the actions for the critter under the
# cursor (store or take it, read its summary, release it from the box), B logs off.
# Gen-1 rules: a 7th catch goes to the box, the box is only reachable here, and the party
# always keeps at least one critter that can still fight.
from dbound.ui import S0, S2, S3, F_M, F_B, TEXT_Y
from dbound.scene import STATUS
from dbound.world import PARTY_MAX, BOX_MAX

ROWS = 8                                        # list rows on screen, 22 px each
EMPTY = ("No critters yet.", "The box is empty.")
REFUSED = {"last": ["Keep at least one", "critter that can fight."],
           "full": ["The box is full.", "Release one first."],
           "party": ["Your party is full.", "Store a critter first."]}


class Box:
    def open_box(self):
        self.btab = 0                           # 0 = party, 1 = box
        self.bcur = [0, 0]
        self.btop = 0                           # first box row on screen
        self.mode = "box"

    def box_list(self):
        return self.w.storage if self.btab else self.w.party

    def box_cursor(self, i):
        """Put the cursor of the current list on row i (clamped) and scroll the box to it."""
        n = len(self.box_list())
        i = max(0, min(i, n - 1))
        self.bcur[self.btab] = i
        if self.btab:
            self.btop = max(0, min(self.btop, i, n - ROWS))
            if i >= self.btop + ROWS:
                self.btop = i - ROWS + 1

    def box_acts(self):
        return ("TAKE", "SUMMARY", "RELEASE", "CANCEL") if self.btab else ("STORE", "SUMMARY", "CANCEL")

    def d_box(self):
        g, w = self.g, self.w
        g.clear(S0)
        for t in (0, 1):
            x = 8 + t * 156
            label = "BOX %d/%d" % (len(w.storage), BOX_MAX) if t else "PARTY %d/%d" % (len(w.party), PARTY_MAX)
            if t == self.btab:
                g.rect(x, 6, 148, 26, S3)
            g.center(11, label, S0 if t == self.btab else S2, F_B, x, 148)
        g.rect(8, 34, 304, 2, S3)
        lst = self.box_list()
        top = self.btop if self.btab else 0
        for r in range(min(ROWS, len(lst) - top)):
            i = top + r
            m = lst[i]
            y = 42 + r * 22
            if i == self.bcur[self.btab]:
                g.cursor(8, y + 2)
            g.text(20, y, m.species, S3, F_B)
            g.text(134, y + 3, "OUT" if m.fainted else (STATUS.get(m.status) or "Lv%d" % m.level), S3, F_M)
            g.hpbar(182, y + 5, 70, m.hp, m.maxhp)
            g.right(314, y + 3, "%d/%d" % (m.hp, m.maxhp), S3, F_M)
        if not lst:
            g.center(110, EMPTY[self.btab], S2, F_B)
        if top:                                 # more rows above / below: small arrows
            g.rect(159, 36, 2, 2, S2)
            g.rect(157, 38, 6, 2, S2)
            g.rect(155, 40, 10, 2, S2)
        if top + ROWS < len(lst):
            g.more(155, 218)
        g.textbox(["A: choose  B: log off", "Left/Right: party/box"], more=False)

    def k_box(self, k):
        n = len(self.box_list())
        if k in ("left", "right"):
            self.btab ^= 1
            self.snd.sfx("blip")
        elif k in ("up", "down") and n:
            self.box_cursor((self.bcur[self.btab] + (1 if k == "down" else -1)) % n)
        elif k == "b":
            self.snd.sfx("blip")
            self.mode = "world"
        elif k == "a" and n:
            self.snd.sfx("blip")
            self.sel["boxsub"] = 0
            self.mode = "boxsub"
        self.redraw()

    def d_boxsub(self):
        self.d_box()
        acts = self.box_acts()
        self.g.menu(176, TEXT_Y - 24 - 24 * len(acts), 144, acts, self.sel.get("boxsub", 0))

    def k_boxsub(self, k):
        acts = self.box_acts()
        if k in ("up", "down"):
            self.cyc("boxsub", k, len(acts))
        elif k == "b":
            self.mode = "box"
        elif k == "a":
            act = acts[self.sel.get("boxsub", 0)]
            w, i = self.w, self.bcur[self.btab]
            self.mode = "box"
            if act == "SUMMARY":
                self.slist, self.psel, self.sback = self.box_list(), i, "box"
                self.mode = "summary"
            elif act == "RELEASE":
                sp = w.storage[i].species
                return self.ask(["Release %s?" % sp, "It won't come back."], lambda: self.box_release(i))
            elif act in ("STORE", "TAKE"):
                m = self.box_list()[i]
                why = w.deposit(i) if act == "STORE" else w.withdraw(i)
                if why:
                    self.say(REFUSED[why])
                else:
                    self.box_cursor(i)
                    self.q.append(("sfx", "item"))
                    self.say(["%s went into" % m.species, "the box."] if act == "STORE"
                             else ["%s joined your" % m.species, "party!"])
                return self.run_q()
        self.redraw()

    def box_release(self, i):
        m = self.w.release(i)
        self.box_cursor(i)
        self.say(["%s scampers off" % m.species, "into the scrub."])
        self.run_q()
