# dbound/link.py - battles over WiFi: START, then LINK. The one module that is not loaded with the
# game: open_link() (menus.py) imports it, and it forgets itself when LINK closes.
#
# A pocket server on somebody's phone or board plays the battle (server/dustlink.py says what goes
# over the line). This side picks critters, sends a choice and shows what came of it. While LINK is
# open it stands in for parts of the app: methods set on the app object hide the class's own.
import errno
import json
import socket
from random import getrandbits
from utime import ticks_ms, ticks_diff
from picoware.system.buttons import BUTTON_0, BUTTON_9, BUTTON_COLON, BUTTON_PERIOD
from dbound import art, blackbox, data
from dbound.battle import Battle, ENEMY
from dbound.fight import Fight
from dbound.mon import Mon
from dbound.ui import S0, S2, S3, F_S, F_M, F_B

LINK = 1                # the version of what goes over the line, as the server's own LINK
PORT = 4748
LATE = 2500             # ms until a request without an answer is given up
REJOIN = 15000          # ms until the WiFi is tried again
NOT_YET = (errno.EAGAIN, errno.EINPROGRESS, errno.ENOTCONN)
HINTS = {"NAME": "Left/Right: change", "FIGHT": "A: find a rival", "PRACTICE": "A: against the server",
         "SERVER": "A: type its address"}
LOOKS = ("drifter", "prospector", "clerk", "elder", "kid", "stranger")      # how the others look


def address(h):
    """Is h four numbers and perhaps a port? Anything else would count as a name, and the game would
    stand still while a name server is asked for it."""
    ip, colon, port = h.partition(":")
    n = ip.split(".")
    return len(n) == 4 and all(x.isdigit() and int(x) < 256 for x in n) and (
        not colon or port.isdigit() and 0 < int(port) < 65536)


class Seat:
    """The World's place while a match is on the screen: the critters as the server made them, aim
    for everyone, and nothing that counts. The solo game is out of reach."""
    flags = ("aim",)
    play_ms = 0

    def __init__(self, party):
        self.party = party

    def see(self, species):
        pass

    count = see


class Far(Battle):
    """A battle as the screen needs it. A choice goes to the server instead of being played here."""

    def __init__(self, link, foe):
        self.link = link
        Battle.__init__(self, link.team, [], None, trainer={"id": "link", "name": foe, "look": LOOKS[
            sum(ord(c) for c in foe) % len(LOOKS)]})

    def turn(self, move, aim=0):
        m = self.p.mon
        self.link.choose(["m", m.moves.index(move) if move in m.moves else 0, aim])
        return []

    def switch(self, i):
        self.link.choose(["s", i])
        return []


class Link:
    def __init__(self, a):
        self.a, self.w = a, a.w                 # the app, and the World of the solo game
        o = a.opts.get("link")
        self.kept = o if type(o) is dict else {}
        self.name = self.was("name", str)
        self.home = self.was("host", str)       # the address typed last
        if not address(self.home):
            self.home = ""
        self.tally = self.was("vs", dict)       # rival: [won, lost]
        self.sel = 0
        self.picks = [0, 1, 2][:len(a.w.party)]
        self.typed = None                       # an address being typed
        self.note = ("Looking for a server...",)
        self.host, self.at = "", 0              # where the server is, or is looked for next
        self.found = None                       # what it said of itself
        self.id = None                          # our seat there; "" while we ask for one
        self.n = 0                              # how many events of the match we have seen
        self.todo = []                          # requests that have to get through, in order
        self.q = self.s = None                  # the request on its way, and its connection
        self.t = ticks_ms()                     # when that was sent, or the last one ended
        self.wait = 0                           # ms from then to the next one
        self.misses = 0
        self.t_wifi = None
        self.flat = False                       # saved for a low battery: a word about it is due
        self.logged = []
        a.d_link, a.k_link, a.idle = self.draw, self.key, self.idle
        a.k_battle, a.after_turn = self.k_battle, self.after_turn
        a.mode = "link"
        blackbox.mark("link")
        a.redraw()
        a.doze(False)

    def was(self, k, kind):
        v = self.kept.get(k)
        return v if type(v) is kind else kind()

    def keep(self):
        """Name, address and tally, in options.json. (Nothing of LINK goes into the save.)"""
        new = {"name": self.name, "host": self.home, "vs": dict(self.tally)}
        if new != self.kept:
            self.kept = self.a.opts["link"] = new
            self.a.save_opts()

    def close(self):
        a = self.a
        self.hang()
        self.keep()
        # MicroPython keeps the value of a deleted attribute in memory, and this whole module with it
        a.d_link = a.k_link = a.idle = a.k_battle = a.after_turn = None
        del a.d_link, a.k_link, a.idle, a.k_battle, a.after_turn
        a.mode = "start"
        a.doze(True)
        from sys import modules
        modules.pop("dbound.link", None)
        del modules["dbound"].link
        a.free_memory()
        a.redraw()

    # ---- the line: one short connection per request, looked after in idle(); nothing ever waits
    def idle(self, now):
        """Every frame without a key press."""
        if self.a.low_due:
            self.low()
        if self.typed is not None:
            return self.digit()                 # (nothing else goes on meanwhile)
        if self.flat and self.a.mode == "link":
            self.flat = False
            self.say("Battery low! Your game", "was saved automatically.")
        r = None
        try:
            if self.s is None:
                if ticks_diff(now, self.t) < self.wait:
                    return
                if not self.online(now):
                    return self.missed("no WiFi") if self.id is not None else None
                self.t = now
                self.dial(self.todo[0] if self.todo else {"op": "poll", "id": self.id, "n": self.n} if self.id
                          else {"op": "hi"})
            r = self.hear()
        except Exception as e:                  # nobody there, or an answer that makes no sense
            if not isinstance(e, OSError) or e.errno not in NOT_YET:
                return self.missed("%s %s" % (type(e).__name__, e))
        if r is not None:
            self.hang()
            try:
                self.take(r)
            except Exception as e:              # whatever a server says, the game goes on
                if self.log("odd answer to " + self.q["op"]):
                    blackbox.error("link", e)
                self.found = None
                self.drop("The server sent", "something odd.")
        elif ticks_diff(now, self.t) > LATE:
            self.missed("no answer")

    def low(self):
        """The battery is nearly empty. The map saves the solo game then, so do it from here, too,
        in the middle of a match as well."""
        a = self.a
        if self.w.cheated:              # (cheats.py: your own save stays as it is)
            a.low_due = False
            return
        seat, a.w, a.low_due = a.w, self.w, False       # (a failed save is tried again at the next reading)
        a.low_saved = self.flat = a.save()
        a.w = seat

    def log(self, what):
        """A line in log.txt, unless LINK wrote it before: most troubles come back every second."""
        s = "link %s: %s" % (self.host, what)
        new = s not in self.logged and len(self.logged) < 20
        if new:
            self.logged.append(s)
            blackbox.line(s)
        return new

    def online(self, now):
        """Is there a WiFi? Then self.host is where to ask next: until the server is found the
        gateway (a phone with a hotspot, or a board with a network of its own, is that itself) and
        the address typed last take turns. If not, the network that Picoware knows is joined."""
        w = getattr(self.a.vm, "wifi", None)
        lan = getattr(w, "wlan", None)
        if lan is None:
            self.tell("No WiFi in this device.")
        elif w.is_connected():
            if self.found is None:
                at = [h for h in (lan.ifconfig()[2], self.home) if h and h != "0.0.0.0"]
                self.host = at[self.at % len(at)] if at else ""
            return bool(self.host)
        elif self.t_wifi is None or ticks_diff(now, self.t_wifi) > REJOIN:
            self.t_wifi = now
            from picoware.system.settings import Settings
            n = getattr(Settings(self.a.vm.storage), "wifi_settings", None)
            if n and n["ssid"]:
                # Picoware itself would do this on the second core, where the music plays
                self.log("joins the WiFi")
                lan.active(True)
                lan.connect(n["ssid"], n["password"])
                self.tell("Joining the WiFi", "".join(c if " " <= c <= "~" else "?" for c in n["ssid"][:23]))
            else:
                self.tell("No WiFi yet. Set it up", "in Picoware's WiFi app.")
        return False

    def dial(self, q):
        self.q = q
        self.s = s = socket.socket()
        self.out, self.got = json.dumps(q).encode() + b"\n", b""
        s.setblocking(False)
        h = self.host.split(":")
        try:
            s.connect(socket.getaddrinfo(h[0], int(h[1]) if len(h) > 1 else PORT)[0][-1])
        except OSError as e:
            if e.errno not in NOT_YET:
                raise

    def hear(self):
        """The answer, once all of it is here: a dict."""
        if self.out:
            self.out = self.out[self.s.send(self.out):]
        b = self.s.recv(1024)
        self.got += b
        if self.got[-1:] == b"\n":
            return dict(json.loads(self.got))
        if not b or len(self.got) > 4096:
            raise ValueError("no answer")

    def hang(self):
        if self.s is not None:
            self.s.close()
        self.s = None
        self.t = ticks_ms()

    def send(self, q):
        """Something that has to get through: before the next look at what is new, and right now."""
        self.todo.append(q)
        self.hang()
        self.wait = 0

    def missed(self, why):
        """No answer. What has to get through is sent again, but nobody waits for a goodbye."""
        self.log(why)
        self.hang()
        self.wait = 500
        self.misses += 1
        if self.todo and self.todo[-1]["op"] == "leave":
            self.todo = []
        if self.misses > 1:
            if self.id is None:
                self.found = None
                self.tell("No server answers.", "SERVER takes an address.")
            elif self.a.bt is None:
                self.tell("The server is silent.", "Trying again...")
            else:
                self.hush()
        if self.found is None:
            self.at += 1

    def take(self, r):
        """What the server answered."""
        op = self.q["op"]
        if self.todo:
            self.todo.pop(0)
        self.wait = 0 if self.todo else 1000
        if op == "hi":
            return self.greeted(r)
        self.misses = 0
        if op == "join":
            if self.todo:                       # given up meanwhile: now there is a seat to leave
                self.todo[0]["id"] = r.get("id")
                return
            if "id" not in r:
                self.id = None
                self.log("join %s" % r)
                if r.get("err") == "full":
                    return self.say("This server is full.")
                return self.say("The server refuses", "these critters.")
            self.id, self.n, self.team = r["id"], 0, []
            for sp, lv, mx, moves in r["team"]:
                m = Mon(sp, lv, moves=moves)
                m.hp = m.maxhp = mx
                self.team.append(m)
        elif op == "leave":
            return
        elif "err" in r:                        # it forgot us, silent as we were
            return self.join() if self.a.bt is None else self.drop("This match is gone.")
        if r["ask"] == "join":
            self.tell("Waiting for another", "player.")
        else:
            self.play(r)

    def greeted(self, r):
        self.wait = 2000
        mine, its = data.VERSION.split("-")[0], str(r.get("v")).split("-")[0][:8]
        if r.get("game") != "dustbound":
            return self.missed("no Dustbound")
        self.misses = 0
        self.found = None
        if r["link"] != LINK or its != mine:    # its critters and moves may be others than ours
            return self.tell("The server has %s," % its, "this game %s." % mine)
        self.found = r
        self.picks = [i for i in self.picks if self.may(i)]
        self.log("found %s L%s" % (r["v"], r["lv"]))
        if self.name not in r["names"]:
            self.name = r["names"][ticks_ms() % len(r["names"])]
        self.tell("Everyone fights at L%d." % r["lv"] if r["lv"] else "Everyone at their own L.",
                  "Someone is waiting!" if r["wait"] else "Nobody is waiting yet.")

    def may(self, i):
        """Can critter i come along? The bosses' own stay out while everyone fights at one level."""
        return data.SPECIES[self.w.party[i].species][2] > self.found["rate"]

    def join(self, solo=0):
        """Ask for a seat. The mark is for the case that the answer gets lost: the same join again
        finds the same seat."""
        self.id, self.solo = "", solo
        self.tell("Asking for a seat...")
        self.send({"op": "join", "mark": 1 + getrandbits(30), "name": self.name, "solo": solo, "team": [
            {"s": m.species, "l": m.level, "m": m.moves, "d": list(m.dvs)}
            for m in [self.a.w.party[i] for i in self.picks]]})

    def leave(self):
        self.todo = [q for q in self.todo if q["op"] != "act"]  # (its answer would bring the match back)
        self.send({"op": "leave", "id": self.id})
        self.id = None

    # ---- a match. The battle screen is the solo game's (fight.py), fed from here
    def play(self, r):
        """Show what happened since the last answer; after_turn() then does what the server asks for."""
        a = self.a
        items = []
        if a.bt is None:
            self.begin(r["foe"])
            items = a.pg("%s squares up!" % r["foe"])
        elif a.q or a.page is not None or a.mode != "battle" and r["ask"] != "over":
            return                              # not now: it is asked for again
        elif a.mode != "battle":
            a.mode = "battle"                   # the end of the match closes the party or a question
        elif not r["ev"] and r["ask"] == self.ask:
            self.r = r
            return self.hush()
        # what is only used later, in frames of its own, is looked at now: idle() is ready for nonsense
        if len(r["st"]) != 2 or type(r["foe"]) is not str or r["ask"] == "over" and r["win"] not in (0, 1, 2):
            raise ValueError("answer")
        self.r, self.n, self.ask = r, r["n"], r["ask"]
        i, hps, pp = r["me"]
        for m, hp in zip(self.team, hps):
            m.hp = hp
        self.team[i].pp = pp
        for e in r["ev"]:
            k = e[0]
            if k == "text":
                items += a.pg(e[1])
            elif k == "sfx":
                items.append(("sfx", e[1]))
            elif e[1] not in (0, 1) or k in ("hp", "send") and not 0 <= e[2] <= e[3] > 0:
                raise ValueError(k)
            elif k == "hp":
                items.append(("anim", a.a_hp(e[1], e[2], e[3])))
            elif k == "faint":
                items.append(("anim", a.a_faint(e[1])))
            elif k == "send":
                items.append(("do", self.sent, e, Mon(e[4], e[5]) if e[1] else self.team[e[6]]))
            elif k == "status":
                items.append(("do", self.marks))
        a.bstate = "events"
        a.last_page = None
        a.front(items + [("do", self.after_turn)])
        a.run_q()

    def begin(self, foe):
        a = self.a
        art.drop_portraits()
        blackbox.mark("link battle")
        a.w, a.bt = Seat(self.team), Far(self, foe)
        a.dmon, a.disp, a.dmax, a.hide, a.sink = [None, None], [0, 0], [0, 0], [True, True], [0, 0]
        a.bsel = a.msel = a.aim = 0
        a.snared = False
        a.mode = "battle"
        a.snd.music("battle")
        a.snd.sfx("encounter")

    def sent(self, e, m):
        bt = self.a.bt
        if e[1] == ENEMY:
            bt.e.party = [m]
        else:
            bt.p.active = e[6]
        self.a.b_send(e[1], e[2], e[3])

    def choose(self, what):
        self.ask = "sent"
        self.send({"op": "act", "id": self.id, "n": self.n, "t": self.r["t"], "a": what})

    def marks(self):
        """The two critters' status, as it is at the end of what is being shown."""
        bt = self.a.bt
        bt.p.mon.status, bt.e.mon.status = self.r["st"]

    def after_turn(self):
        a = self.a
        a.last_page = None
        self.marks()
        if self.ask == "act":
            a.bstate = "menu"
        elif self.ask == "swap":
            a.open_party("forced")
        elif self.ask == "over":
            self.done()
        self.hush()

    def hush(self):
        """What the text box says while the other side thinks, or the server is silent."""
        a, r = self.a, self.r
        if a.mode != "battle" or a.bstate != "events" or a.q or a.page is not None:
            return
        if self.misses > 1:
            t = ["The server is silent.", "Trying again..."]
        elif self.ask != "wait":                # (a choice on its way: no flash of words in every turn)
            t = None
        elif "gone" in r:
            t = ["%s is silent" % r["foe"], "for %d s." % r["gone"]]
        else:
            t = ["Waiting for %s..." % r["foe"]]
        if t != a.last_page:
            a.last_page = t
            a.redraw()

    def score(self):
        """Count the match, unless it was practice: -> how it stands with this rival."""
        won, foe = self.r["win"], self.r["foe"].split(" ")[0]       # ("FLINT 2": both chose FLINT)
        if won == 2:
            return "Nobody won."
        if self.solo:
            return "You win!" if won else "You lose."
        t = self.tally.get(foe, (0, 0))
        t = self.tally[foe] = [t[0] + won, t[1] + 1 - won]      # (a new list: keep() compares)
        self.keep()
        return "You %d, %s %d." % (t[0], foe, t[1])

    def done(self):
        if self.r["win"] == 1:
            self.a.snd.jingle("victory")
        self.leave()
        self.a.ask([self.score(), "Fight again?"], self.again, self.over)

    def again(self):
        self.over()
        self.join(self.solo)

    def quit(self):
        self.r["win"] = 0
        self.score()
        self.leave()
        self.over()

    def drop(self, *why):
        """Out of a match that can't go on, whatever is on the screen."""
        a = self.a
        self.todo = []
        if self.id:
            self.leave()
        a.q, a.page, a.anim, a.hold_ms = [], None, None, 0
        if a.bt is not None:
            self.over()
        self.say(*why)

    def over(self):
        """Back to LINK's own screen, and the World to its place."""
        a = self.a
        a.w, a.bt, a.dmon = self.w, None, [None, None]
        a.yn = None                             # (the last question led back in here)
        art.drop_portraits()
        a.snd.music(a.w.m.get("music", "town"))
        a.mode = "link"
        self.note = ("Looking for a server...",)
        a.redraw()

    def k_battle(self, k):
        a = self.a
        if a.bstate == "menu" and k == "a" and a.bsel == 2:
            a.say(["No bags in a link", "battle."])
            a.run_q()
        elif a.bstate == "menu" and k == "a" and a.bsel == 3 or a.bstate == "events" and k == "b":
            a.ask(["Give up this match?"], self.quit)
        else:
            Fight.k_battle(a, k)

    # ---- the screen
    def tell(self, *note):
        """The two lines at the foot of the screen."""
        if note != self.note:
            self.note = note
            if self.a.mode == "link":
                self.a.redraw()

    def say(self, *note):
        """The same, for long enough to read it."""
        self.hang()
        self.wait = 4000
        self.tell(*note)

    def rows(self):
        """What the cursor moves over: [(label, value)]."""
        out = [("NAME", "<%s>" % self.name if self.name else "-")]
        for i, m in enumerate(self.a.w.party):
            out.append(("%s %s" % (self.picks.index(i) + 1 if i in self.picks else "-", m.species), "L%d" % m.level))
        return out + [("FIGHT", ""), ("PRACTICE", ""),
                      ("SERVER", self.typed + "_" if self.typed is not None else
                       self.host if self.found else self.home or "-")]

    def draw(self):
        g = self.a.g
        g.clear(S0)
        g.box(0, 0, 320, 224)
        g.text(16, 13, "LINK", S3, F_B)
        rows = self.rows()
        g.right(304, 18, "B: take one back" if self.typed is not None else "B: stop waiting" if self.id is not None else
                HINTS.get(rows[self.sel][0], "A: in or out") + "   B: close", S2, F_S)
        for i, (a, b) in enumerate(rows):
            y = 36 + i * 17 + (5 if i else 0) + (5 if i > len(self.a.w.party) else 0)
            if i == self.sel and self.id is None:
                g.cursor(16, y)
            g.text(30, y, a, S3, F_M)
            g.right(304, y, b, S3, F_M)
        g.textbox(self.note, more=False)

    def key(self, k):
        rows = self.rows()
        what, i = rows[self.sel][0], self.sel - 1
        if self.typed is not None:
            if k == "a" and self.typed and not address(self.typed):
                self.note = ("That is no address.", "10.0.0.7 would be one.")
            elif k == "a" or k == "b" and not self.typed:       # that's it, or never mind
                if self.typed:
                    self.home, self.found, self.at, self.misses, self.todo = self.typed, None, 1, 0, []
                    self.keep()
                self.typed, self.wait = None, 0
                self.note = ("Looking for a server...",)
            elif k == "b":
                self.type(self.typed[:-1])
        elif self.id is not None:               # waiting for the other player
            if k == "b":
                self.leave()
                self.tell("Looking for a server...")
        elif k == "b":
            return self.close()
        elif k in ("up", "down"):
            self.sel = (self.sel + (1 if k == "down" else -1)) % len(rows)
        elif k in ("left", "right") and what == "NAME" and self.found:
            n = self.found["names"]
            self.name = n[(n.index(self.name) + (1 if k == "right" else -1)) % len(n)]
        elif k == "a" and what == "SERVER":
            self.hang()
            self.type("")
        elif k == "a" and 0 <= i < len(self.a.w.party):
            if i in self.picks:
                self.picks.remove(i)
            elif self.found and not self.may(i):
                self.say(self.w.party[i].species + " is too strong", "for a fair match.")
            elif len(self.picks) < 3:
                self.picks.append(i)
            else:
                self.say("Three critters at the", "most. Drop one first.")
        elif k == "a" and what in ("FIGHT", "PRACTICE"):
            if not self.found:
                self.a.snd.sfx("bump")
            elif not self.picks:
                self.say("Pick a critter first.")
            else:
                self.join(int(what == "PRACTICE"))
        self.a.redraw()

    def type(self, text):
        self.typed = text
        self.note = ("Type its address and", "press Enter.")

    def digit(self):
        b = self.a.vm.button
        c = "." if b == BUTTON_PERIOD else ":" if b == BUTTON_COLON else \
            chr(48 + b - BUTTON_0) if BUTTON_0 <= b <= BUTTON_9 else ""
        if c and len(self.typed) < 21:
            self.type(self.typed + c)
            self.a.redraw()
