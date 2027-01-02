# dbound/talk.py - dialogue trees, conditions and effects (pure Python, host-testable).
#
# Trees live in talk.txt and the ending in ending.txt (see book.py), and the full writer's guide
# is docs/WRITING.md. A block is a set of nodes; the first node is where a conversation starts.
#
#   =node                     a node
#   Doc: Some text.           a line of text (wrapped to the text box; two lines a page)
#   [cond] text               any line can start with a condition: skipped when it's false
#   ! effect effect           effects (karma+1, +flag, give.Stim, fight, ...)
#   -> node                   go to another node (with [cond]: only when it holds)
#   > Label -> node           a choice; the choices end a node and are shown together
#   > [cond] Label -> node    a choice shown only when cond holds
#   > {check} Label -> a | b  a check: always shown, goes to a when the check holds, else to b
#
# A node that runs out of lines without a goto or a choice ends the conversation.
#
# Conditions are words that must all hold; "a|b" holds when either does and "!a" when a doesn't:
#   flag                      a flag is set (any name without a ".": met_pip, beat:sal, ...)
#   has.Stim                  a number word with no comparison: "more than 0"
#   name>=3 (or > < <= = !=)  a number: karma, caps, ng, lead (lead critter's level), party, dex
#                             (critters caught), notes (notes found), rep.<faction>, has.<item>,
#                             n.<counter> (battles, wins, lose, lost:<trainer>, ...), past.<key>
#                             (the last run's karma, lose, win, caught, dex, notes, t),
#                             kit (go-bag items carried), sky (0 clear, 1 a warning, 2 a storm)
# Effects change the world, or ask the screen to do something:
#   +flag -flag  karma+2  rep.town-1  caps+50  give.Stim  take.Stim  count.<counter>
#                             (an item name's spaces are written as _: give.Super_Stim, has.Super_Stim)
#   echo.<name>               shorthand for +echo:<name>: remembered into New Game+ as past:<name>
#   job.<id> done.<id> fail.<id>   a job of the @jobs list is taken, finished or failed: sets the
#                             flags job:<id>, done:<id>, fail:<id>, and the screen says so once
#   pass.<trainer>            that trainer or boss is settled without a fight: beaten, with the
#                             tier their lost fights gave them, and the flag passed:<trainer>
#   sick hurt                 the lead critter is poisoned; every critter with you loses 1/4 of its HP
#   go.<Map>:<x>:<y>:<face>   the conversation ends and the courier is there (go.Peebles:7:9:up)
#   wake.<Map>:<x>:<y>:<face> a blackout wakes the courier there from now on, as if healed there
#   join.<Species>:<level>    a critter joins the courier, as many levels up as the road is in New Game+.
#                             join.kin:<level> is one of the kind that led the last run's party
#   fight heal shop starter ending legacy  note.<id>  title.Some_Text  sfx.<name>  jingle.<name>
#   commune.<id>              the conversation ends on that commune's page (commune.py, commune.txt)
#   bank                      ... on the page of your box at the Courier Office: caps a blackout can't touch
#   contract                  ... on the contract that the Courier Office has for you (drifter.py)
#   games.<caps>              ... on the gambling tables' page, with bets up to that many caps (gamble.py)
from dbound import data

OPS = (">=", "<=", "!=", "=", ">", "<")
UI_FX = ("fight", "heal", "shop", "starter", "ending", "legacy", "end", "bank", "contract")
UI_PRE = ("note.", "title.", "sfx.", "jingle.", "go.", "commune.", "games.")
MAX_JUMPS = 64                  # a goto loop ends the conversation instead of hanging the game


def parse(lines):
    """Block lines -> (nodes {name: [op]}, first node name). Ops:
    ("t", cond, text) ("x", cond, [effects]) ("g", cond, node) ("c", cond, label, node, check, fail)
    Raises ValueError on a malformed line (tools/talk_check.py reports where)."""
    nodes, first, cur = {}, None, None
    for ln in lines:
        cond = ""
        if ln[:1] == "[":
            j = ln.find("]")
            if j < 0:
                raise ValueError("unclosed [ in: " + ln)
            cond, ln = ln[1:j].strip(), ln[j + 1:].strip()
        if ln[:1] == "=":
            cur = ln[1:].strip()
            if not cur or cur in nodes:
                raise ValueError("empty or repeated node name: =" + cur)
            nodes[cur] = []
            if first is None:
                first = cur
            continue
        if cur is None:
            cur = first = "start"
            nodes[cur] = []
        ops = nodes[cur]
        if ln[:1] == "!":
            ops.append(("x", cond, ln[1:].split()))
        elif ln[:2] == "->":
            ops.append(("g", cond, ln[2:].strip()))
        elif ln[:1] == ">":
            body = ln[1:].strip()
            if body[:1] == "[":                     # "> [cond] Label": the choice's own condition
                j = body.find("]")
                if j < 0:
                    raise ValueError("unclosed [ in: " + ln)
                cond, body = (cond + " " + body[1:j]).strip(), body[j + 1:].strip()
            check = ""
            if body[:1] == "{":
                j = body.find("}")
                if j < 0:
                    raise ValueError("unclosed { in: " + ln)
                check, body = body[1:j].strip(), body[j + 1:].strip()
            if "->" not in body:
                raise ValueError("choice without -> target: " + ln)
            label, tgt = body.rsplit("->", 1)
            fail = ""
            if "|" in tgt:
                tgt, fail = tgt.split("|", 1)
            if check and not fail.strip():
                raise ValueError("a {check} choice needs '-> pass | fail': " + ln)
            ops.append(("c", cond, label.strip(), tgt.strip(), check, fail.strip()))
        else:
            ops.append(("t", cond, ln))
    return nodes, first


# ---------------------------------------------------------------- conditions
def value(w, name):
    """A number the conditions can compare. Unknown names are 0 (talk_check.py flags them)."""
    if name == "karma":
        return w.karma
    if name == "caps":
        return w.caps
    if name == "ng":
        return w.ng
    if name == "lead":
        return w.party[0].level if w.party else 0
    if name == "party":
        return len(w.party)
    if name == "dex":
        return w.flags.tally("own:")
    if name == "notes":
        return w.flags.tally("note:")
    if name == "hour":
        return w.hour()
    if name == "sky":
        return w.sky()
    if name == "kit":
        return w.kit()
    kind, _, key = name.partition(".")
    if kind == "rep":
        return w.rep.get(key, 0)
    if kind == "has":
        return w.bag.get(key.replace("_", " "), 0)
    if kind == "n":
        return w.stats.get(key, 0)
    if kind == "past":
        return w.past.get(key, 0)
    if kind == "tier":              # tier.vex: the tries Vex took (1-3), 0 while he stands
        return w.tier(key)
    return 0


def _word(w, t):
    if t[:1] == "!":
        return not _word(w, t[1:])
    if "|" in t:
        return any(_word(w, a) for a in t.split("|"))
    for op in OPS:
        i = t.find(op)
        if i > 0:
            a, b = value(w, t[:i]), int(t[i + len(op):])
            return (a >= b if op == ">=" else a <= b if op == "<=" else a != b if op == "!="
                    else a == b if op == "=" else a > b if op == ">" else a < b)
    if "." in t:                    # has.Antidote, n.lost:vex: "more than zero"
        return value(w, t) > 0
    return t in w.flags


def test(w, cond):
    """Does every word of cond hold? An empty condition always does."""
    for t in cond.split():
        if not _word(w, t):
            return False
    return True


# ---------------------------------------------------------------- effects
def _num(t, at):
    return int(t[at:])          # "+3" / "-2"


def apply(w, fx):
    """Apply the world effects in fx (a list of words) and return the screen's ones, in order."""
    ui = []
    for t in fx:
        if t == "legacy":                       # the run is finished: NEW GAME+ unlocks
            w.seal_legacy()
        if t in UI_FX or t.startswith(UI_PRE):
            ui.append(t)
        elif t[:1] == "+":
            w.flags.add(t[1:])
        elif t[:1] == "-":
            w.flags.discard(t[1:])
        elif t[:6] == "karma+" or t[:6] == "karma-":
            w.karma += _num(t, 5)
        elif t[:4] == "rep.":
            i = max(t.rfind("+"), t.rfind("-"))
            f = t[4:i]
            w.rep[f] = w.rep.get(f, 0) + _num(t, i)
        elif t[:5] == "caps+" or t[:5] == "caps-":
            w.caps = max(0, w.caps + _num(t, 4))
        elif t[:5] == "give.":
            it = t[5:].replace("_", " ")            # give.Super_Stim
            w.bag[it] = w.bag.get(it, 0) + 1
        elif t[:5] == "take.":
            it = t[5:].replace("_", " ")
            if w.bag.get(it, 0) > 0:
                w.bag[it] -= 1
        elif t[:5] == "pass.":
            w.pass_by(t[5:])
        elif t[:5] == "join.":
            k, _, lv = t[5:].partition(":")
            w.join(k.replace("_", " "), int(lv))
        elif t[:5] == "wake.":
            k, x, y, f = t[5:].replace("_", " ").split(":")
            w.heal = (k, int(x), int(y), f)
        elif t == "sick":
            if w.party and not w.party[0].fainted:
                w.party[0].status = "poison"
        elif t == "hurt":
            w.hurt()
        elif t[:6] == "count.":
            w.count(t[6:])
        elif t[:5] == "echo.":
            w.flags.add("echo:" + t[5:])
        elif t[:4] == "job." or t[:5] in ("done.", "fail."):
            k, _, j = t.partition(".")          # a job is taken, finished or failed once: the
            if job_state(w, j) < (1 if k == "job" else 2):      # screen is told only that time
                w.flags.add("job:" + j)
                if k != "job":
                    w.flags.add(k + ":" + j)
                ui.append(t)
    return ui


def job_state(w, j):
    """Job j (a line of the @jobs list): 0 not taken, 1 open, 2 done, 3 failed."""
    f = w.flags
    return 2 if "done:" + j in f else 3 if "fail:" + j in f else 1 if "job:" + j in f else 0


# ---------------------------------------------------------------- a conversation
class Talk:
    """Steps through one tree. step() -> ("say", [lines]) | ("fx", word) | ("choose", [labels])
    | ("end",). After "choose", call pick(i) with the index of a shown label, then step again."""
    def __init__(self, nodes, start, w):
        self.nodes, self.w = nodes, w
        self.node, self.i = start, 0
        self.fx = []                # screen effects waiting to be handed out
        self.shown = []             # choices on screen: ("c", ...) ops
        self.jumps = 0
        self.fought = False

    def go(self, node):
        self.jumps += 1
        if node not in self.nodes or self.jumps > MAX_JUMPS:
            self.node, self.i = None, 0
        else:
            self.node, self.i = node, 0

    def step(self):
        if self.fx:
            return ("fx", self.fx.pop(0))
        w = self.w
        while self.node is not None:
            ops = self.nodes[self.node]
            if self.i >= len(ops):
                break
            op = ops[self.i]
            if not test(w, op[1]):
                self.i += 1
                continue
            k = op[0]
            if k == "t":
                out = []
                while self.i < len(ops) and ops[self.i][0] == "t":
                    if test(w, ops[self.i][1]):
                        out.append(ops[self.i][2])
                    self.i += 1
                return ("say", out)
            if k == "x":
                self.i += 1
                self.fx = apply(w, op[2])
                if self.fx:
                    if "fight" in self.fx:
                        self.fought = True
                    return ("fx", self.fx.pop(0))
                continue
            if k == "g":
                self.go(op[2])
                continue
            self.shown = [c for c in ops[self.i:] if c[0] == "c" and test(w, c[1])]
            if not self.shown:
                break
            return ("choose", [c[2] for c in self.shown])
        self.node = None
        return ("end",)

    def pick(self, i):
        c = self.shown[i]
        self.shown = []
        self.jumps = 0              # (only a loop with no choice in it can hang the game)
        self.go(c[3] if not c[4] or test(self.w, c[4]) else c[5])


# ---------------------------------------------------------------- what a choice could lead to
CHECKS = {"notes": "Field Notes", "lead": "Lead level", "caps": "Caps", "karma": "Karma", "kit": "Go-bag items",
          "dex": "Critters caught", "party": "Party"}


def _faction(k):
    for a, b in data.FACTIONS:
        if a == k:
            return b
    return k


def _hint(t):
    """One effect word -> (what the player is told, 1 good / 0 neither / -1 bad), or None for an
    effect that shows nowhere."""
    k, _, v = t.partition(".")
    if t[:6] in ("karma+", "karma-"):
        return ("Karma " + t[5], 1 if t[5] == "+" else -1)
    if k == "rep":
        up = "+" in v
        return (_faction(v[:max(v.rfind("+"), v.rfind("-"))]) + (" +" if up else " -"), 1 if up else -1)
    if t[:5] in ("caps+", "caps-"):
        return (t[4:] + " caps", 1 if t[4] == "+" else -1)
    if k in ("give", "take"):
        return (("+" if k == "give" else "-") + v.replace("_", " "), 1 if k == "give" else -1)
    if k == "pass" or t[:6] == "+beat:":
        return ("No fight", 1)
    if k == "echo":
        return ("Remembered", 0)
    return {"fight": ("Fight", -1), "job": ("New job", 0), "done": ("Job done", 1), "fail": ("Job lost", -1),
            "note": ("Field Note", 1), "heal": ("Healing", 1), "sick": ("Poison", -1), "hurt": ("Injury", -1),
            "go": ("Travel", 0), "shop": ("Trade", 0), "games": ("Gambling", 0), "join": ("A critter", 1), "bank": ("Your box", 0), "contract": ("A contract", 0), "ending": ("The ending", 0), "starter": ("A critter", 1)}.get(k)


def _ahead(nodes, w, node, stop, out):
    """Collect the hints of everything that would happen from `node` on, as the world stands now,
    until the next choice, the end, or back at the node `stop`."""
    new, seen = [], []
    try:
        while node in nodes and node != stop and node not in seen:
            seen.append(node)
            ops, node = nodes[node], None
            for op in ops:
                if op[0] == "c":
                    break
                if not test(w, op[1]):
                    continue
                if op[0] == "g":
                    node = op[2]
                    break
                if op[0] == "x":
                    for t in op[2]:
                        h = _hint(t)
                        if h and h not in out:
                            out.append(h)
                        if t[:1] == "+" and t[1:] not in w.flags:   # (a later line may ask for it)
                            w.flags.add(t[1:])
                            new.append(t[1:])
    finally:
        for f in new:
            w.flags.discard(f)
    return out


def hints(nodes, w, c, here):
    """What choice c (a "c" op) of node `here` could lead to -> [(words, tone)]: read off the
    tree's own effects, so it is never wrong about what the next step does. A {check} says how the
    courier stands against it, and then what that leads to."""
    out, to = [], c[3]
    if c[4]:
        ok = test(w, c[4])
        to = to if ok else c[5]
        t = c[4].split()[0].split("|")[0]
        for op in OPS:
            i = t.find(op)
            if i > 0:
                k = t[:i]
                what = CHECKS.get(k) or (_faction(k[4:]) if k[:4] == "rep." else k[4:].replace("_", " "))
                out.append(("%s %d/%s" % (what, value(w, k), t[i + len(op):]), 1 if ok else -1))
                break
        else:
            out.append(("You can" if ok else "You can't yet", 1 if ok else -1))
    _ahead(nodes, w, to, here, out)
    out.sort(key=lambda h: h[1] == 0)           # (what the row has no room for is the small print)
    return out or [("Just talk", 0)]


# ---------------------------------------------------------------- lists (the dex, the terminals)
def index(lines, w):
    """A list block (the dex's @inbox, a terminal's own list) -> [(tree, who, about what, look)]
    for the lines whose condition holds. A line: [condition] tree | Who | About what | look
    (the look, a person's picture from art.LOOKS, can be left out)."""
    out = []
    for ln in lines:
        cond = ""
        if ln[:1] == "[":
            j = ln.find("]")
            cond, ln = ln[1:j], ln[j + 1:]
        a = ln.split("|")
        if len(a) in (3, 4) and test(w, cond):
            out.append((a[0].strip(), a[1].strip(), a[2].strip(), a[3].strip() if len(a) > 3 else ""))
    return out


def load(book, storage, tid, w):
    """A Talk for tree tid, or None if it can't be read (the card misread, or no such tree)."""
    ls = book.block(storage, tid)
    if not ls:
        return None
    try:
        nodes, first = parse(ls)
    except ValueError:
        return None
    return Talk(nodes, first, w)
