# dbound/menus.py - every non-battle menu (mixin for App): START menu, party + summary,
# bag, shop (buy and sell), options, critter dex, field notes, starter pick, YES/NO prompt.
from dbound import art, data, notes
from dbound.mon import exp_for
from dbound.ui import pages, wrap, S0, S1, S2, S3, F_S, F_M, F_B, TEXT_Y
from dbound.scene import STATUS

START_ITEMS = ("CRITTERS", "BAG", "DEX", "NOTES", "SAVE", "OPTIONS", "QUIT")
SHOP_MENU = ("BUY", "SELL", "CANCEL")
BRIGHT = (100, 80, 60, 40)
PARTY_MSG = {"view": "Choose a critter.", "battle": "Bring out which one?",
             "forced": "Bring out which one?", "item": "Use it on which one?"}


def pad(s, n):
    return s + " " * max(1, n - len(s))


def window(sel, n, rows):
    """A list of n entries on a screen that fits `rows` of them: the first entry to draw, so
    that the selected one is on screen (near the middle while there is more either way)."""
    return max(0, min(sel - rows // 2, n - rows))


class Menus:
    def set_mode(self, m):
        self.mode = m

    def arrows(self, x, y0, y1, top, n, rows):
        """Small arrows above / below a windowed list when entries are hidden that way."""
        g = self.g
        if top:
            g.rect(x + 4, y0, 2, 2, S2)
            g.rect(x + 2, y0 + 2, 6, 2, S2)
            g.rect(x, y0 + 4, 10, 2, S2)
        if top + rows < n:
            g.more(x, y1)

    def cyc(self, name, k, n):
        """Up/Down cursor movement with wrap-around for menu `name` of n rows."""
        s = self.sel.get(name, 0)
        if k == "up":
            s = (s - 1) % n
        elif k == "down":
            s = (s + 1) % n
        self.sel[name] = s
        return s

    # ================================================================ YES / NO
    def ask(self, lines, yes, no=None):
        self.yn = (self.mode, pages(lines)[0], yes, no)
        self.sel["yn"] = 0
        self.mode = "yesno"
        self.redraw()

    def d_yesno(self):
        prev, q, _, _ = self.yn
        getattr(self, "d_" + prev)()
        self.g.textbox(q, more=False)
        self.g.menu(216, 136, 104, ("YES", "NO"), self.sel["yn"])

    def k_yesno(self, k):
        prev, q, yes, no = self.yn
        if k in ("up", "down"):
            self.sel["yn"] ^= 1
            self.redraw()
        elif k in ("a", "b"):
            self.mode = prev
            self.snd.sfx("blip")
            if k == "a" and self.sel["yn"] == 0:
                yes()
            elif no:
                no()
            else:
                self.redraw()

    # ================================================================ START menu
    def open_start(self):
        self.mode = "start"
        self.redraw()

    def d_start(self):
        self.d_world()
        self.g.menu(168, 36, 152, START_ITEMS, self.sel.get("start", 0))

    def k_start(self, k):
        if k in ("up", "down"):
            self.cyc("start", k, len(START_ITEMS))
        elif k in ("b", "start"):
            self.mode = "world"
        elif k == "a":
            self.snd.sfx("blip")
            it = START_ITEMS[self.sel.get("start", 0)]
            if it == "CRITTERS":
                return self.open_party("view")
            if it == "BAG":
                return self.open_bag("world")
            if it == "DEX":
                self.mode = "dex"
            elif it == "NOTES":
                self.sel["notespg"] = 0
                self.mode = "notes"
            elif it == "SAVE":
                return self.ask(["Save your progress?"], self.do_save)
            elif it == "OPTIONS":
                self.mode = "options"
            elif it == "QUIT":
                return self.ask(["Quit to the title?", "Unsaved progress is lost."], self.do_quit)
        self.redraw()

    def do_save(self):
        self.mode = "world"
        self.g.textbox(["Saving..."], more=False)
        self.g.d.swap()
        if self.save():
            self.q.append(("sfx", "item"))
            self.say(["Your progress was saved", "to the SD card."])
        else:
            self.say(["Save failed! Is the", "SD card in?"])
        self.run_q()

    def do_quit(self):
        self.w = None
        self.mode = "title"
        self.sel["title"] = 0
        art.drop_portraits()
        self.snd.music("town")
        self.redraw()

    # ================================================================ party
    def open_party(self, ctx):
        self.pctx = ctx
        self.pswap = -1
        party = self.w.party
        self.psel = 0
        if ctx in ("battle", "forced") and self.bt is not None:
            self.psel = self.bt.p.active
        self.mode = "party"
        self.redraw()

    def d_party(self):
        g = self.g
        g.clear(S0)
        party = self.w.party
        for i, m in enumerate(party):
            y = 6 + i * 36
            if i == self.psel:
                g.cursor(8, y + 2)
            elif i == self.pswap:
                g.hollow(8, y + 2)
            g.text(24, y, m.species, S3, F_B)
            g.text(160, y + 3, "OUT" if m.fainted else (STATUS.get(m.status) or ":L%d" % m.level), S3, F_M)
            g.text(24, y + 21, "HP:", S3, F_S)
            g.hpbar(46, y + 20, 150, m.hp, m.maxhp)
            g.right(312, y + 18, "%d/%3d" % (m.hp, m.maxhp), S3, F_M)
        if not party:
            g.center(80, "No critters yet.", S2, F_B)
        msg = "Move it where?" if self.pswap >= 0 else PARTY_MSG.get(self.pctx, "")
        g.textbox([msg], more=False)

    def k_party(self, k):
        party = self.w.party
        n = len(party)
        ctx = self.pctx
        if k in ("up", "down") and n:
            self.psel = (self.psel + (1 if k == "down" else -1)) % n
        elif k == "b":
            if ctx == "forced":
                return
            if self.pswap >= 0:
                self.pswap = -1
            else:
                return self.close_party()
        elif k == "a" and n:
            self.snd.sfx("blip")
            i = self.psel
            m = party[i]
            if ctx == "view":
                if self.pswap >= 0:
                    j = self.pswap
                    party[i], party[j] = party[j], party[i]
                    self.pswap = -1
                else:
                    self.mode = "psub"
                    self.sel["psub"] = 0
            elif ctx in ("battle", "forced"):
                if m.fainted:
                    self.say(["%s is out cold!" % m.species, "Pick another critter."])
                    return self.run_q()
                if i == self.bt.p.active:
                    self.say(["%s is already" % m.species, "out there!"])
                    return self.run_q()
                self.mode = "battle"
                return self.act(self.bt.switch(i))
            elif ctx == "item":
                if self.bt is not None:
                    self.mode = "battle"
                    return self.act(self.bt.use_item(self.item, i))
                return self.use_item_world(self.item, i)
        self.redraw()

    def close_party(self):
        ctx = self.pctx
        if ctx == "battle":
            self.mode = "battle"
            self.bstate = "menu"
        elif ctx == "item":
            self.mode = "bag"
        else:
            self.mode = "start"
        self.redraw()

    def d_psub(self):
        self.d_party()
        self.g.menu(176, 96, 144, ("SUMMARY", "SWITCH", "CANCEL"), self.sel.get("psub", 0))

    def k_psub(self, k):
        if k in ("up", "down"):
            self.cyc("psub", k, 3)
        elif k == "b":
            self.mode = "party"
        elif k == "a":
            c = self.sel.get("psub", 0)
            self.mode = "summary" if c == 0 else "party"
            self.slist, self.sback = self.w.party, "party"
            if c == 1:
                self.pswap = self.psel
        self.redraw()

    # summary of critter self.psel in list self.slist (party or box); B returns to self.sback
    def d_summary(self):
        g = self.g
        m = self.slist[self.psel]
        sp = data.SPECIES[m.species]
        g.clear(S0)
        g.box(0, 0, 320, 320)
        g.portrait(art.creature(m.species), 16, 16)
        g.text(112, 18, m.species, S3, F_B)
        g.text(112, 40, "Lv%d  %s" % (m.level, "OUT" if m.fainted else STATUS.get(m.status, "OK")), S3, F_M)
        g.text(112, 58, "/".join(m.types), S2, F_M)
        g.text(112, 79, "HP", S3, F_S)
        g.hpbar(128, 78, 120, m.hp, m.maxhp)
        g.right(306, 76, "%d/%d" % (m.hp, m.maxhp), S3, F_M)
        y = 108
        for name, val in (("STR", m.str), ("END", m.end), ("AGI", m.agi), ("INT", m.int)):
            g.text(24, y, name, S3, F_M)
            g.right(124, y, str(val), S3, F_M)
            y += 18
        g.text(156, 108, "EXP", S3, F_M)
        g.right(304, 108, str(m.exp), S3, F_M)
        g.text(156, 126, "TO NEXT", S3, F_M)
        g.right(304, 126, str(max(0, exp_for(m.level + 1) - m.exp)), S3, F_M)
        g.text(156, 150, "No.%03d" % (data.DEX.index(m.species) + 1), S2, F_M)
        g.rect(12, 182, 296, 2, S2)
        y = 192
        for i, mv in enumerate(m.moves):
            t = data.MOVES[mv]
            g.text(22, y, mv, S3, F_B)
            g.text(168, y + 3, t[0], S2, F_S)
            g.right(304, y + 2, "%d/%d" % (m.pp[i], t[3]), S3, F_M)
            y += 22
        for i, ln in enumerate(wrap(sp[5], 48)[:2]):
            g.text(18, 284 + i * 12, ln, S2, F_S)

    def k_summary(self, k):
        n = len(self.slist)
        if k in ("b", "a"):
            self.mode = self.sback
            if self.sback == "box":
                self.box_cursor(self.psel)
        elif k in ("up", "down") and n:
            self.psel = (self.psel + (1 if k == "down" else -1)) % n
        self.redraw()

    # ================================================================ bag
    def bag_rows(self):
        return [it for it in data.BAG if self.w.bag.get(it, 0) > 0]

    def open_bag(self, ctx):
        self.bctx = ctx
        self.sel["bag"] = 0
        self.mode = "bag"
        self.redraw()

    def d_bag(self):
        if self.bctx == "battle":
            self.bv.draw(self)
        else:
            self.d_world()
        rows = self.bag_rows()
        sel = min(self.sel.get("bag", 0), len(rows))
        self.sel["bag"] = sel
        names = [pad(it, 12) + "x%d" % self.w.bag[it] for it in rows] + ["CANCEL"]
        top = window(sel, len(names), 6)
        self.g.menu(72, 36, 248, names[top:top + 6], sel - top)
        self.arrows(300, 40, 36 + 24 * min(6, len(names)) + 10, top, len(names), 6)
        desc = data.ITEMS[rows[sel]][3] if sel < len(rows) else "Close the bag."
        self.g.textbox(pages(desc)[0], more=False)

    def k_bag(self, k):
        rows = self.bag_rows()
        if k in ("up", "down"):
            self.cyc("bag", k, len(rows) + 1)
        elif k == "b":
            return self.close_bag()
        elif k == "a":
            sel = self.sel.get("bag", 0)
            if sel >= len(rows):
                return self.close_bag()
            self.snd.sfx("blip")
            item = rows[sel]
            kind = data.ITEMS[item][1]
            if kind == "catch":
                if self.bctx == "battle":
                    if not (self.bt.trainer or self.w.room()):
                        self.say(["Your party and the box", "are full. Release one",
                                  "at the terminal first."])
                        return self.run_q()
                    self.mode = "battle"
                    return self.act(self.bt.use_item(item))
                self.say(["There's nothing to", "snare here."])
                return self.run_q()
            self.item = item
            self.open_party("item")
        self.redraw()

    def close_bag(self):
        if self.bctx == "battle":
            self.mode = "battle"
            self.bstate = "menu"
        else:
            self.mode = "start"
        self.redraw()

    def use_item_world(self, item, i):
        w = self.w
        m = w.party[i]
        kind, val = data.ITEMS[item][1], data.ITEMS[item][2]
        msg = None
        if kind == "heal" and not m.fainted and m.hp < m.maxhp:
            before = m.hp
            m.hp = min(m.maxhp, m.hp + val)
            msg = ["%s recovered" % m.species, "%d HP!" % (m.hp - before)]
        elif kind == "cure" and m.status == val:
            m.status = None
            msg = ["%s was cured!" % m.species]
        elif kind == "revive" and m.fainted:
            m.revive(val)
            msg = ["%s is back on" % m.species, "its feet!"]
        elif kind == "ap" and m.restore_ap(val):
            msg = ["%s's moves are" % m.species, "rested."]
        if msg:
            w.bag[item] -= 1
            w.count("use:" + item)
            self.q.append(("sfx", "item"))
        self.say(msg or ["It won't have any", "effect."])
        self.q.append(("do", self.set_mode, "bag"))
        self.run_q()

    # ================================================================ shop
    def open_shop(self, n=None):
        self.clerk = n or {"name": "Clerk"}
        self.sel["shop"] = 0
        self.sel["shopmenu"] = 0
        self.mode = "shopmenu"

    def stock(self):
        """What this shop sells: its npc's "stock", or the usual SHOP."""
        return self.clerk.get("stock", data.SHOP)

    def d_caps(self):
        g = self.g
        g.box(180, 34, 140, 50)
        g.text(194, 48, "CAPS", S3, F_M)
        g.right(306, 56, str(self.w.caps), S3, F_B)

    def d_shopmenu(self):
        self.d_world()
        self.d_caps()
        self.g.menu(12, 34, 140, SHOP_MENU, self.sel.get("shopmenu", 0))
        self.g.textbox(["%s: What'll it be?" % self.clerk["name"]], more=False)

    def k_shopmenu(self, k):
        if k in ("up", "down"):
            self.cyc("shopmenu", k, len(SHOP_MENU))
        elif k == "a" and self.sel.get("shopmenu", 0) < 2:
            self.snd.sfx("blip")
            if self.sel["shopmenu"] == 0:
                self.mode = "shop"
            else:
                self.sel["sell"] = 0
                self.mode = "sell"
        elif k in ("a", "b"):
            self.mode = "world"
            self.say(["%s: Come again!" % self.clerk["name"]])
            return self.run_q()
        self.redraw()

    def d_shop(self):
        g = self.g
        self.d_world()
        self.d_caps()
        sel = self.sel.get("shop", 0)
        g.box(12, 86, 308, 136)
        stock = self.stock()
        rows = list(stock) + ["CANCEL"]
        top = window(sel, len(rows), 5)
        self.arrows(155, 90, 212, top, len(rows), 5)
        for i in range(top, min(len(rows), top + 5)):
            it = rows[i]
            y = 98 + (i - top) * 22
            if i == sel:
                g.cursor(24, y + 2)
            g.text(36, y, it, S3, F_B)
            if it in data.ITEMS:
                g.right(304, y, "%dc" % data.ITEMS[it][0], S3, F_B)
        if self.mode == "qty":
            it = stock[sel]
            g.box(12, 34, 164, 50)          # beside CAPS, so no price in the list is covered
            g.text(26, 52, "x%02d" % self.qty, S3, F_B)
            g.right(162, 52, "%dc" % (self.qty * data.ITEMS[it][0]), S3, F_B)
            g.textbox(["How many?"], more=False)
        else:
            desc = data.ITEMS[rows[sel]][3] if sel < len(stock) else "Done buying."
            g.textbox(pages(desc)[0], more=False)

    def k_shop(self, k):
        stock = self.stock()
        if k in ("up", "down"):
            self.cyc("shop", k, len(stock) + 1)
        elif k == "a" and self.sel.get("shop", 0) < len(stock):
            it = stock[self.sel["shop"]]
            if self.w.caps < data.ITEMS[it][0]:
                self.say(["You don't have enough", "caps for that."])
                return self.run_q()
            self.snd.sfx("blip")
            self.qty = 1
            self.mode = "qty"
        elif k in ("a", "b"):
            self.mode = "shopmenu"
        self.redraw()

    def d_qty(self):
        self.d_shop()

    def k_qty(self, k):
        it = self.stock()[self.sel["shop"]]
        mx = max(1, min(99, self.w.caps // data.ITEMS[it][0]))
        if k == "up":
            self.qty = self.qty % mx + 1
        elif k == "down":
            self.qty = (self.qty - 2) % mx + 1
        elif k == "right":
            self.qty = min(mx, self.qty + 10)
        elif k == "left":
            self.qty = max(1, self.qty - 10)
        elif k == "b":
            self.mode = "shop"
        elif k == "a":
            self.mode = "shop"
            if self.w.buy(it, self.qty):
                self.q.append(("sfx", "item"))
                self.say(["%s x%d. Thank you!" % (it, self.qty)])
                return self.run_q()
        self.redraw()

    # ---- selling (1.4): anything in the bag, at half price
    def sell_rows(self):
        return self.bag_rows()

    def d_sell(self):
        g = self.g
        self.d_world()
        self.d_caps()
        rows = self.sell_rows() + ["CANCEL"]
        sel = min(self.sel.get("sell", 0), len(rows) - 1)
        self.sel["sell"] = sel
        g.box(12, 86, 308, 136)
        top = window(sel, len(rows), 5)
        self.arrows(155, 90, 212, top, len(rows), 5)
        for i in range(top, min(len(rows), top + 5)):
            it = rows[i]
            y = 98 + (i - top) * 22
            if i == sel:
                g.cursor(24, y + 2)
            g.text(36, y, it, S3, F_B)
            if it in data.ITEMS:
                g.text(196, y + 3, "x%d" % self.w.bag[it], S2, F_M)
                g.right(304, y, "%dc" % self.w.sell_price(it), S3, F_B)
        if self.mode == "sellqty":
            it = rows[sel]
            g.box(12, 34, 164, 50)
            g.text(26, 52, "x%02d" % self.qty, S3, F_B)
            g.right(162, 52, "%dc" % (self.qty * self.w.sell_price(it)), S3, F_B)
            g.textbox(["How many?"], more=False)
        else:
            who = self.clerk["name"]
            g.textbox(["%s: What're you" % who if rows[sel] != "CANCEL" else "%s: Anything else?" % who,
                       "selling?" if rows[sel] != "CANCEL" else ""], more=False)

    def k_sell(self, k):
        rows = self.sell_rows()
        if k in ("up", "down"):
            self.cyc("sell", k, len(rows) + 1)
        elif k == "a" and self.sel.get("sell", 0) < len(rows):
            self.snd.sfx("blip")
            self.qty = 1
            self.mode = "sellqty"
        elif k in ("a", "b"):
            self.mode = "shopmenu"
        self.redraw()

    def d_sellqty(self):
        self.d_sell()

    def k_sellqty(self, k):
        it = self.sell_rows()[self.sel["sell"]]
        mx = max(1, min(99, self.w.bag.get(it, 0)))
        if k == "up":
            self.qty = self.qty % mx + 1
        elif k == "down":
            self.qty = (self.qty - 2) % mx + 1
        elif k == "right":
            self.qty = min(mx, self.qty + 10)
        elif k == "left":
            self.qty = max(1, self.qty - 10)
        elif k == "b":
            self.mode = "sell"
        elif k == "a":
            self.mode = "sell"
            got = self.qty * self.w.sell_price(it)
            if self.w.sell(it, self.qty):
                self.q.append(("sfx", "item"))
                self.say(["Sold %s x%d" % (it, self.qty), "for %d caps." % got])
                return self.run_q()
        self.redraw()

    # ================================================================ options
    def opt_rows(self):
        s = self.snd
        return (("MUSIC", "ON" if s.music_on else "OFF"), ("SOUND FX", "ON" if s.sfx_on else "OFF"),
                ("VOLUME", str(s.volume)), ("SCREEN", "%d%%" % self.bright))

    def d_options(self):
        g = self.g
        g.clear(S0)
        g.box(0, 0, 320, 216)
        g.center(18, "OPTIONS", S3, F_B)
        sel = self.sel.get("opt", 0)
        for i, (a, b) in enumerate(self.opt_rows()):
            y = 52 + i * 36
            if i == sel:
                g.cursor(22, y + 2)
            g.text(36, y, a, S3, F_B)
            g.right(296, y, b, S3, F_B)
        hw = ["Audio: %s" % ("PWM speakers, SD WAVs" if self.snd.ok else "off (no audio pack)"),
              "Battery: %s" % ("%d%%" % self.batt if self.batt is not None else "n/a"),
              "Clock: %s" % (self.clock() or "not set (sync in WiFi)")]
        for i, s in enumerate(hw):
            g.text(14, 230 + i * 14, s, S2, F_M)
        g.text(14, 300, "Left/Right change   B back", S2, F_S)

    def k_options(self, k):
        s = self.snd
        if k in ("up", "down"):
            self.cyc("opt", k, 4)
        elif k == "b":
            self.save_opts()
            self.mode = "start"
        elif k in ("left", "right", "a"):
            i = self.sel.get("opt", 0)
            d = -1 if k == "left" else 1
            if i == 0:
                s.toggle_music()
            elif i == 1:
                s.sfx_on = not s.sfx_on
            elif i == 2:
                s.set_volume(s.volume + 10 * d)
            else:
                j = BRIGHT.index(self.bright) if self.bright in BRIGHT else 0
                self.set_brightness(BRIGHT[(j - d) % len(BRIGHT)])
            s.sfx("blip")
        self.redraw()

    # ================================================================ critter dex
    def d_dex(self):
        g = self.g
        w = self.w
        g.clear(S0)
        names = data.DEX
        sel = self.sel.get("dex", 0)
        seen = sum(1 for sp in names if w.dex_state(sp))
        own = sum(1 for sp in names if w.dex_state(sp) == 2)
        g.box(0, 0, 196, 224)
        top = window(sel, len(names), 10)
        self.arrows(180, 10, 210, top, len(names), 10)
        for i in range(top, min(len(names), top + 10)):
            sp = names[i]
            y = 12 + (i - top) * 20
            st = w.dex_state(sp)
            if i == sel:
                g.cursor(12, y)
            g.text(24, y, "%03d" % (i + 1), S2, F_M)
            if st == 2:
                g.rect(56, y + 3, 6, 6, S3)
            g.text(68, y, sp if st else "----------", S3, F_M)
        g.text(206, 8, "SEEN %d" % seen, S3, F_M)
        g.text(206, 24, "OWN  %d" % own, S3, F_M)
        sp = names[sel]
        st = w.dex_state(sp)
        if st:
            g.portrait(art.creature(sp), 220, 56)
            g.text(206, 146, "/".join(data.SPECIES[sp][0]), S2, F_M)
        pg = pages(data.SPECIES[sp][5] if st == 2 else ("Seen, not caught yet." if st else "No data."))
        i = self.sel.get("dexpg", 0) % len(pg)
        g.textbox(pg[i], more=i < len(pg) - 1)     # A turns the entry's page (Gen-1 style)

    def k_dex(self, k):
        if k in ("up", "down"):
            self.cyc("dex", k, len(data.DEX))
            self.sel["dexpg"] = 0
        elif k == "a":
            self.sel["dexpg"] = self.sel.get("dexpg", 0) + 1
        elif k == "b":
            self.sel["dexpg"] = 0
            self.mode = "start"
        self.redraw()

    # ================================================================ field notes (S.1)
    def note_text(self, nid):
        """The note's lines, read from the card once per note shown (not every frame)."""
        c = getattr(self, "_note", None)
        if c is None or c[0] != nid:
            c = (nid, notes.lines(self.vm.storage, nid))
            self._note = None if c[1] is notes.SMUDGED else c    # retry a failed read next time
        return c[1]

    def d_notes(self):
        g = self.g
        w = self.w
        g.clear(S0)
        sel = self.sel.get("notes", 0)
        found = sum(1 for n in data.NOTES if w.has_note(n[0]))
        g.box(0, 0, 320, 224)
        g.text(16, 10, "FIELD NOTES", S3, F_B)
        g.right(304, 13, "%d/%d" % (found, len(data.NOTES)), S3, F_M)
        top = window(sel, len(data.NOTES), 8)
        self.arrows(296, 36, 210, top, len(data.NOTES), 8)
        for i in range(top, min(len(data.NOTES), top + 8)):
            n = data.NOTES[i]
            y = 38 + (i - top) * 22
            if i == sel:
                g.cursor(16, y)
            g.text(30, y, n[1] if w.has_note(n[0]) else "-----------", S3, F_M)
        nid = data.NOTES[sel][0]
        pg = pages(self.note_text(nid) if w.has_note(nid) else ["Not found yet."]) or [[""]]
        i = self.sel.get("notespg", 0) % len(pg)
        g.textbox(pg[i], more=i < len(pg) - 1)     # A turns the note's page, like the dex

    def k_notes(self, k):
        if k in ("up", "down"):
            self.cyc("notes", k, len(data.NOTES))
            self.sel["notespg"] = 0
        elif k == "a":
            self.sel["notespg"] = self.sel.get("notespg", 0) + 1
        elif k == "b":
            self.sel["notespg"] = 0
            self._note = None
            self.mode = "start"
        self.redraw()

    # ================================================================ starter
    def open_starter(self):
        self.front(self.pg(["Doc: There you are! A", "courier needs a partner",
                            "out there. Pick one."]))
        self.sel["starter"] = 0
        self.mode = "starter"

    def d_starter(self):
        g = self.g
        g.clear(S0)
        g.center(14, "Pick your partner", S3, F_B)
        sel = self.sel.get("starter", 0)
        for i, sp in enumerate(data.STARTERS):
            x = 14 + i * 104
            if i == sel:
                g.rect(x - 6, 42, 92, 140, S3)
                g.rect(x - 2, 46, 84, 132, S0)
            g.portrait(art.creature(sp), x, 52)
            g.center(138, sp, S3, F_B, x - 6, 92)
            g.center(160, data.SPECIES[sp][0][0], S2, F_M, x - 6, 92)
        g.textbox(pages(data.SPECIES[data.STARTERS[sel]][5])[0], more=False)

    def k_starter(self, k):
        n = len(data.STARTERS)
        s = self.sel.get("starter", 0)
        if k in ("left", "right"):
            self.sel["starter"] = (s + (1 if k == "right" else -1)) % n
            self.snd.sfx("blip")
        elif k == "a":
            sp = data.STARTERS[s]
            return self.ask(["Take %s, the" % sp, "%s critter?" % data.SPECIES[sp][0][0]],
                            lambda: self.take_starter(sp))
        elif k == "b":
            self.mode = "world"
            self.say(["Doc: Take your time."])
            return self.run_q()
        self.redraw()

    def take_starter(self, sp):
        self.w.give_starter(sp)
        art.drop_portraits()
        self.mode = "world"
        self.q += [("jingle", "heal")]
        self.say(["You received %s!" % sp])
        self.say(["Doc: And take 5 Snares", "and 2 Stims."])
        self.say(["Weaken a wild critter,", "then throw a Snare to", "catch it. Route 1 is", "north of town. Go on!"])
        self.say(["Wild ones bite when", "grabbed. Snare, never", "hands."])
        self.run_q()
