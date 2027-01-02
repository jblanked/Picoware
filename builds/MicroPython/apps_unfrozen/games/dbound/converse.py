# dbound/converse.py - the dex and the terminals (mixin for App): the conversation page, the
# dex's MESSAGES page and the lists both read from talk.txt. A tree from talk.txt or the ending
# from ending.txt plays through talk.Talk. Nothing with choices is drawn over the map or a
# battle: a tree has the screen to itself, with who is talking at the top, the choices under
# them, what each could lead to under it, and the text on a page of its own (App.tell; A turns
# the page; the last page spoken stays while you choose). B at a choice leaves a conversation for later, unless a trainer stopped you. Screen
# effects ("fight", "note.heat", "title.Peebles", ...) are run here.
from dbound import talk, blackbox, art
from dbound.book import Book
from dbound.menus import window
from dbound.ui import S0, S1, S2, S3, HP_G, HP_R, F_S, F_M, F_B

TALK = Book("talk.txt")
ENDING = Book("ending.txt")
CHOICE_PITCH = 34            # a choice and, under it, what it could lead to
ROW = 23                     # a row of text on a full page
DEX_PAGES = ("dex", "msgs", "jobs", "notes")            # the dex's pages, as modes...
DEX_NAMES = ("CRITTERS", "MESSAGES", "JOBS", "NOTES")   # ...and as their tabs say it


class Converse:
    def open_talk(self, tid, npc=None, done=None, book=TALK, head=None, bark=False):
        """Start tree tid on the dex's conversation page. npc is who's talking (for "fight");
        done() runs when it ends. head: (page title, who, about what) for a tree that isn't a
        person in front of you. bark: open with the line they hail you with. A tree the card can't give us falls back to a plain line, so the
        game always goes on."""
        tk = talk.load(book, self.vm.storage, tid, self.w)
        self.tk = tk
        self.tk_npc, self.tk_done, self.tk_title, self.tk_sel = npc, done, None, 0
        self.tk_head = head or ("DEX LINK", npc["name"] if npc else "", self.w.map, npc["look"] if npc else "")
        # a trainer who stopped you wants an answer, and the ending is watched to its end
        self.tk_free = book is TALK and not (npc is not None and "team" in npc and not self.w.beaten(npc))
        self.tk_prev = self.mode if self.mode not in ("talk", "yesno") else "world"
        self.mode = "talk"
        self.last_page = None                   # (whatever was said on the map stays there)
        self.tk_bark = " ".join(npc.get("bark", ())) if bark else ""
        if tk is None:
            blackbox.line("talk %s unreadable" % tid)
            self.front(self.tell(self.tk_head, ["..."]) + [("do", self.talk_end)])
            return
        self.w.count("talks")
        self.talk_next()

    def talk_next(self):
        tk = self.tk
        ev = tk.step()
        k = ev[0]
        bark, self.tk_bark = self.tk_bark, ""
        if k == "say":                          # each line of the tree is a paragraph
            head = ("", self.tk_title, "", "") if self.tk_title else self.tk_head
            self.front(self.tell(head, ([bark] if bark else []) + ev[1]) + [("do", self.talk_next)])
            return
        if bark:                                # (a tree that opens with something else)
            self.front(self.tell(self.tk_head, [bark]))
        if k == "choose":
            self.mode = "talk"
            self.tk_sel = 0
            here = tk.node
            self.tk_hints = [talk.hints(tk.nodes, self.w, c, here) for c in tk.shown]
            self.redraw()
        elif k == "fx":
            self.talk_fx(ev[1])
        else:
            self.talk_end()

    def talk_fx(self, t):
        nxt = [("do", self.talk_next)]
        if t == "fight":
            n = self.tk_npc
            self.tk.node = None             # the conversation ends in the fight
            self.tk.fx = []
            self.talk_close()
            if n is not None and "team" in n:
                self.front([("do", self.start_battle, self.w.trainer_team(n), n)])
            return
        if t == "heal":                         # (a list's tree has nobody there to do it)
            self.front(nxt)
            if self.tk_npc is not None:
                self.doc_heal(self.tk_npc)
            return
        if t[:3] == "go.":                      # the courier post: off to another map
            self.tk.node = None
            self.tk.fx = []
            self.talk_close()
            self.mode = "world"
            self.ix = ()
            self.front([("do", self.travel, t[3:])])
            return
        if t in ("shop", "starter", "ending", "end", "bank", "contract") or t[:8] == "commune." or t[:6] == "games.":
            self.tk.node = None
            self.tk.fx = []
            done = self.tk_done
            self.talk_close()
            if t == "shop":
                self.front([("do", self.open_shop)])
            elif t[:8] == "commune.":
                self.front([("do", self.open_commune, t[8:])])
            elif t[:6] == "games.":
                self.front([("do", self.open_gamble, t[6:])])
            elif t == "bank":
                self.front([("do", self.open_gamble, t)])
            elif t == "contract":
                self.front([("do", self.open_contract)])
            elif t == "starter":
                self.front([("do", self.open_starter)])
            elif t == "ending":
                self.front([("do", self.play_ending)])
            if done and t == "end":
                self.front([("do", done)])
            return
        if t == "legacy":                       # (talk.apply already marked the run finished)
            blackbox.line("ending reached")
        elif t[:5] == "note.":
            self.front([("do", self.got_note, t[5:])] + nxt)
            return
        elif t[:4] == "job." or t[:5] in ("done.", "fail."):   # (talk.apply set the job's flags)
            self.front(self.job_says(t) + nxt)
            return
        elif t[:6] == "title.":
            self.tk_title = t[6:].replace("_", " ") or None
            self.last_page = None
        elif t[:4] == "sfx.":
            self.snd.sfx(t[4:])
        elif t[:7] == "jingle.":
            self.snd.jingle(t[7:])
        self.front(nxt)

    def talk_close(self):
        self.mode = self.tk_prev
        self.tk = None
        self.tk_title = None
        if self.mode in ("msgs", "jobs", "term"):   # back on a list: what it holds may have changed
            self.ix_load()

    def talk_end(self):
        """The tree ran out. A trainer who spotted you and wasn't talked down still fights."""
        n, done = self.tk_npc, self.tk_done
        fought = self.tk is not None and self.tk.fought
        self.talk_close()
        if n is not None and "team" in n and not self.w.beaten(n) and not fought:
            self.front([("do", self.start_battle, self.w.trainer_team(n), n)])
            return
        if done:
            self.front([("do", done)])
        self.q.append(("do", self.check_mail))  # what was said may have made someone write

    # ---- the dex's pages and the lists in talk.txt
    def open_dex(self):
        """START -> DEX: the critter list, or the messages when one is unread."""
        self.dex_go("msgs" if self.mail else "dex")
        self.redraw()

    def dex_go(self, mode):
        self.mode = mode
        self.sel["dexpg"] = self.sel["notespg"] = 0
        self.ix = ()
        if mode in ("msgs", "jobs"):
            self.ix_load("inbox" if mode == "msgs" else "jobs")

    def dex_turn(self, k):
        """Left / Right on a page of the dex: the page beside it, around the ends."""
        self.snd.sfx("blip")
        self.dex_go(DEX_PAGES[(DEX_PAGES.index(self.mode) + (1 if k == "right" else -1)) % len(DEX_PAGES)])

    def dex_tabs(self, i):
        """A clean screen with the dex's pages as tabs across the top; page i is the open one."""
        g = self.g
        g.clear(S0)
        for j in range(len(DEX_NAMES)):
            if j == i:
                g.rect(j * 80, 0, 80, 24, S3)
            g.center(6, DEX_NAMES[j], S0 if j == i else S2, F_M, j * 80, 80)
        g.rect(0, 24, 320, 2, S3)

    def ix_load(self, bid=None):
        """Read a list from talk.txt (the dex's @inbox and @jobs, a terminal's own): the entries
        whose condition holds right now. It is kept only while its page is open."""
        if bid is not None:
            self.ix_id = bid
        w = self.w
        ix = talk.index(TALK.block(self.vm.storage, self.ix_id) or () if self.ix_id else (), w)
        if self.ix_id == "jobs":                # the jobs taken: what is still open stands first
            st = talk.job_state
            ix = [e for e in ix if st(w, e[0]) == 1] + [e for e in ix if st(w, e[0]) > 1]
            for f in w.flags:
                if f[:5] == "mark:":            # the open contract, above them all (drifter.py)
                    ix.insert(0, ("contract", "Courier Office", "Contract: " + f[5:], "prop"))
        self.ix = ix
        n = len(self.ix) + (self.mode == "term")        # (a terminal's first row is its storage)
        self.sel["ix"] = max(0, min(self.sel.get("ix", 0), n - 1))
        if self.ix_id == "inbox":
            self.mail = sum(1 for e in self.ix if ("r:" + e[0]) not in self.w.flags)

    def check_mail(self, chime=True):
        """Count the messages nobody has read (the map's top bar shows the number), and say so
        on the map when one has just come in."""
        n = 0
        for e in talk.index(TALK.block(self.vm.storage, "inbox") or (), self.w):
            if ("r:" + e[0]) not in self.w.flags:
                n += 1
        new, self.mail = n > self.mail, n
        if new and chime and self.mode == "world":
            self.q += [("sfx", "item")] + self.pg(["Your dex chimes:", "a new message."])

    def ix_rows(self, y0, rows, empty, first=""):
        """The open list: a square marks what nobody has read, and who it is from stands right.
        A job has how it stands there, and its square while it is open. first: a row of its own
        above the list (a terminal's storage)."""
        g, ix, read = self.g, self.ix, self.w.flags
        jobs = self.ix_id == "jobs"
        k = 1 if first else 0
        n = len(ix) + k
        sel = self.sel.get("ix", 0)
        top = window(sel, n, rows)
        self.arrows(302, y0 - 4, y0 + rows * 20 - 10, top, n, rows)
        for i in range(top, min(n, top + rows)):
            y = y0 + (i - top) * 20
            if i == sel:
                g.cursor(10, y)
            if i < k:
                g.text(34, y, first, S3, F_M)
                continue
            e = ix[i - k]
            st = (talk.job_state(self.w, e[0]) or 1) if jobs else 0     # (1: the contract)
            if st == 1 or not jobs and ("r:" + e[0]) not in read:
                g.rect(22, y + 3, 6, 6, S3)
            g.text(34, y, e[2], S3, F_M)
            g.right(298, y, ("OPEN" if st == 1 else "DONE" if st == 2 else "FAILED") if jobs else e[1], S2, F_M)
        if not n:
            g.center(y0 + 56, empty, S2, F_B)

    def ix_open(self, title, k=0):
        """Play the entry under the cursor on the conversation page, and mark it read."""
        e = self.ix[self.sel.get("ix", 0) - k]
        self.snd.sfx("blip")
        if self.ix_id != "jobs":                # (a job shows how it stands instead)
            self.w.flags.add("r:" + e[0])
        self.open_talk(e[0], None, None, TALK, (title, e[1], e[2], e[3]))
        self.run_q()

    def d_msgs(self):
        """The MESSAGES page, and the JOBS page: the same list with other words."""
        jobs = self.mode == "jobs"
        self.dex_tabs(2 if jobs else 1)
        self.g.box(0, 26, 320, 198)
        self.ix_rows(40, 8, "No jobs yet." if jobs else "No messages.")
        self.g.textbox(["A: read   B: close", "Left/Right: other pages"], more=False)

    def k_msgs(self, k):
        if k in ("left", "right"):
            self.dex_turn(k)
        elif k in ("up", "down") and self.ix:
            self.cyc("ix", k, len(self.ix))
        elif k == "b":
            self.ix = ()
            self.mode = "start"
        elif k == "a" and self.ix:
            return self.ix_open("JOBS" if self.mode == "jobs" else "MESSAGES")
        self.redraw()

    d_jobs = d_msgs
    k_jobs = k_msgs

    def job_says(self, t):
        """A job was taken, finished or failed just now ("job.census", "done.census",
        "fail.census"): a page that says so, with the job's name from the @jobs list."""
        k, _, j = t.partition(".")
        name = j
        for e in talk.index(TALK.block(self.vm.storage, "jobs") or (), self.w):
            if e[0] == j:
                name = e[2]
        return [("sfx", "item" if k == "job" else "levelup" if k == "done" else "bump")] + self.pg(
            ["New job:" if k == "job" else "Job done:" if k == "done" else "Job failed:", name]
        ) + [("do", setattr, self, "last_page", self.last_page)]    # (the line spoken stays in the box)

    # ---- a terminal (the P tile): the critter storage, and the list its map names
    def open_term(self):
        """A terminal with nothing to read opens the storage at once, as it always did."""
        self.mode = "term"
        self.sel["ix"] = 0
        self.ix_load(self.w.m.get("terminal", ""))
        if not self.ix:
            self.open_box()

    def d_term(self):
        g = self.g
        self.dex_head("TERMINAL", "B: log off")
        g.text(12, 40, self.w.map, S2, F_M)
        g.rect(12, 58, 296, 2, S3)
        self.ix_rows(68, 7, "", "Critter storage")
        g.textbox(["A: open   B: log off"], more=False)

    def k_term(self, k):
        if k in ("up", "down"):
            self.cyc("ix", k, len(self.ix) + 1)
        elif k == "b":
            self.snd.sfx("blip")
            self.ix = ()
            self.mode = "world"
        elif k == "a":
            if self.sel.get("ix", 0):
                return self.ix_open("TERMINAL", 1)
            self.snd.sfx("blip")
            self.ix = ()
            self.open_box()
        self.redraw()

    # ---- the ending: epilogue slides from ending.txt
    def play_ending(self):
        blackbox.mark("ending")
        self.open_talk("ending", None, self.more_ending, ENDING)

    def more_ending(self):              # (three trees: the card reads each in one piece)
        self.open_talk("ending2", None, self.last_ending, ENDING)

    def last_ending(self):              # the courier's fall: every run ends here
        self.open_talk("ending3", None, self.after_ending, ENDING)

    def after_ending(self):
        if "end" not in self.w.flags:           # ending.txt couldn't be read: still finish
            self.w.seal_legacy()
        self.ask(["Save your legacy for", "NEW GAME+?"], self.do_save)

    # ---- screen + input
    def dex_head(self, title, hint=""):
        """A dex or terminal page: a clean screen under a title bar."""
        g = self.g
        g.clear(S0)
        g.rect(0, 0, 320, 32, S3)
        g.rect(0, 30, 320, 2, S2)
        g.text(10, 8, title, S0, F_B)
        if hint:
            g.right(312, 12, hint, S1, F_S)

    def d_sheet(self, head, rows, more=True):
        """A full page of speech or story. A head with nobody and no place is a cutscene: light
        words on a dark page, under their title."""
        g = self.g
        what, who, about, look = head
        if not (what or about or look):
            g.clear(S3)
            g.center(20, who, S0, F_B)
            g.rect(40, 44, 240, 2, S2)
            ink, y = S0, 64
        else:
            self.dex_head(what or about)
            g.rect(12, 42, 72, 72, S3)
            g.rect(14, 44, 68, 68, S1)
            if look == "note":                  # a page of the courier's notebook
                g.rect(28, 50, 42, 56, S3)
                g.rect(30, 52, 38, 52, S0)
                for i in range(6):
                    g.rect(35, 60 + i * 7, 28 if i % 3 else 20, 2, S2)
            elif look:                          # the person, at twice their size on the map
                g.rects(art.sprite_runs(look, "down"), 16, 46, 4)
            else:                               # nobody to show: a screen with lines on it
                g.rect(24, 54, 48, 34, S3)
                g.rect(28, 58, 40, 26, S0)
                g.rect(32, 63, 24, 2, S3)
                g.rect(32, 69, 32, 2, S3)
                g.rect(32, 75, 16, 2, S3)
                g.rect(40, 88, 16, 6, S3)
                g.rect(30, 94, 36, 4, S3)
            g.text(96, 56, who, S3, F_B if len(who) < 19 else F_M)     # (longer runs off the page)
            if what:
                g.text(96, 82, about, S2, F_M)
            g.rect(12, 122, 296, 2, S3)
            ink, y = S3, 131
        for s in rows:
            if s:
                g.text(16, y, s, ink, F_B)
            y += ROW
        if more:
            g.rect(296, 309, 12, 2, ink)
            g.rect(298, 311, 8, 2, ink)
            g.rect(300, 313, 4, 2, ink)

    def d_talk(self):
        """A choice: who is asking on the title bar, their last words, and the ways to answer. Under
        each stands what it could lead to right now (talk.hints)."""
        g = self.g
        tk = self.tk
        said = self.last_page or ()
        if self.page is not None or tk is None or not tk.shown:     # (a notice, or a pause)
            return self.d_sheet(("", self.tk_title, "", "") if self.tk_title else self.tk_head, said, False)
        _, who, _, look = self.tk_head
        self.dex_head("", "B: later" if self.tk_free else "")
        x = 10
        if look:
            g.rect(4, 0, 30, 30, S1)
            g.rects(art.sprite_runs(look, "down"), 3, 0, 2, 30)
            x = 42
        g.text(x, 8, who, S0, F_B if len(who) < 19 else F_M)
        top = 314 - len(tk.shown) * CHOICE_PITCH
        said = said[-((top - 44) // 20):]
        y = 40
        for s in said[1:] if said and not said[0] else said:
            if s:
                g.text(16, y, s, S3, F_B)
            y += 20
        g.rect(12, top - 8, 296, 2, S3)
        for i, c in enumerate(tk.shown):
            y = top + i * CHOICE_PITCH
            if i == self.tk_sel:
                g.cursor(12, y)
            g.text(26, y, c[2], S3, F_M)
            x = 26
            for s, tone in self.tk_hints[i]:
                if x + 6 * len(s) > 314:
                    break
                g.text(x, y + 15, s, HP_G if tone > 0 else HP_R if tone < 0 else S2, F_S)
                x += 6 * len(s) + 12

    def k_talk(self, k):
        tk = self.tk
        if tk is None or not tk.shown:
            return
        n = len(tk.shown)
        if k in ("up", "down"):
            self.tk_sel = (self.tk_sel + (1 if k == "down" else -1)) % n
            self.snd.sfx("blip")
            self.redraw()
        elif k == "a":
            self.snd.sfx("blip")
            tk.pick(self.tk_sel)
            self.last_page = None
            self.talk_next()
            self.run_q()
        elif k == "b" and self.tk_free:         # not now: nothing was chosen, nothing changes
            self.snd.sfx("blip")
            self.talk_close()
            self.last_page = None
            self.check_mail()                   # (what was said before the choice may count)
            self.run_q()
