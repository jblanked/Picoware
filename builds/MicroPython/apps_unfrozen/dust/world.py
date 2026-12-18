# dust/world.py - pure game logic (no Picoware imports -> unit-testable on the host).
# Turn-based: every player action that uses time (step / punch / wait / stim) is one world tick.
# Movement is 8-way on the grid: a diagonal grid step is a straight line on the iso screen.
from dust import data

FOG = 6     # reveal radius (tiles) for the wrist map


def cheb(ax, ay, bx, by):
    dx, dy = abs(ax - bx), abs(ay - by)
    return dx if dx > dy else dy


class Ent:
    def __init__(self, kind, x, y):
        info = data.ENEMIES[kind]
        self.kind = kind
        self.name = info[0]
        self.x = x
        self.y = y
        self.hp = self.maxhp = info[1]
        self.crip = 0
        self.alive = True


class World:
    def __init__(self, seed=12345):
        self.seed = seed & 0x7FFFFFFF
        rows = data.LEVEL
        self.h = len(rows)
        self.w = len(rows[0])
        self.ter = []
        self.ents = []
        self.items = {}
        self.exit = None
        px = py = 1
        for y, row in enumerate(rows):
            out = []
            for x, ch in enumerate(row):
                if ch in data.OVERLAY:
                    out.append(".")
                    if ch == "P":
                        px, py = x, y
                    elif ch in data.ENEMIES:
                        self.ents.append(Ent(ch, x, y))
                    else:
                        self.items[(x, y)] = ch
                else:
                    out.append(ch)
                    if ch == "X":
                        self.exit = (x, y)
            self.ter.append("".join(out))
        sp = data.ATTR
        self.px, self.py = px, py
        self.maxhp = self.hp = 50 + sp["END"] * 10
        self.maxap = self.ap = 65 + sp["AGI"] * 3
        self.caps = 0
        self.stims = 1
        self.kills = 0
        self.turns = 0
        self.state = "play"      # play | dead | won
        self.msg = "Find the gate."
        # weapons: owned set, the one in hand, and the two arrow-key favorites
        self.owned = {"pistol"}
        self.equipped = "pistol"
        self.fav = {"L": "pistol", "R": None}
        self.seen = set()
        self.reveal()

    # ---- helpers
    def rnd(self, n):
        self.seed = (self.seed * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.seed >> 8) % n

    def tile(self, x, y):
        if x < 0 or y < 0 or x >= self.w or y >= self.h:
            return "#"
        return self.ter[y][x]

    def height(self, x, y):
        return data.TILES[self.tile(x, y)][1]

    def walkable(self, x, y):
        return data.TILES[self.tile(x, y)][2]

    def ent_at(self, x, y):
        for e in self.ents:
            if e.alive and e.x == x and e.y == y:
                return e
        return None

    def free(self, x, y):
        return self.walkable(x, y) and self.ent_at(x, y) is None and not (x == self.px and y == self.py)

    def reveal(self):
        for y in range(max(0, self.py - FOG), min(self.h, self.py + FOG + 1)):
            for x in range(max(0, self.px - FOG), min(self.w, self.px + FOG + 1)):
                self.seen.add((x, y))

    def can_move(self, x, y, dx, dy):
        """Terrain rules for stepping (x,y)->(x+dx,y+dy): walkable, <=1 height step,
        and no squeezing diagonally between two blocked tiles."""
        nx, ny = x + dx, y + dy
        if not self.walkable(nx, ny) or abs(self.height(nx, ny) - self.height(x, y)) > 1:
            return False
        if dx and dy and not self.walkable(x + dx, y) and not self.walkable(x, y + dy):
            return False
        return True

    def los(self, x0, y0, x1, y1):
        """Bresenham line; tiles >= 2 high block the shot (endpoints excluded)."""
        dx, dy = abs(x1 - x0), abs(y1 - y0)
        sx = 1 if x1 > x0 else -1
        sy = 1 if y1 > y0 else -1
        err = dx - dy
        x, y = x0, y0
        while True:
            if (x, y) != (x0, y0) and (x, y) != (x1, y1) and self.height(x, y) >= 2:
                return False
            if x == x1 and y == y1:
                return True
            e2 = 2 * err
            if e2 > -dy:
                err -= dy
                x += sx
            if e2 < dx:
                err += dx
                y += sy

    # ---- weapons
    def wpn(self):
        return data.WEAPONS[self.equipped]

    def equip(self, key):
        if key not in self.owned:
            return False
        self.equipped = key
        self.msg = "Equipped " + data.WEAPONS[key][0]
        return True

    def quick(self, slot):
        """Arrow-key favorite slot ('L' / 'R'): equip it. Free action."""
        key = self.fav.get(slot)
        if not key:
            self.msg = "No favorite set."
        elif key == self.equipped:
            self.msg = "Already holding " + data.WEAPONS[key][0]
        else:
            self.equip(key)

    def set_fav(self, slot, key):
        if key in self.owned:
            for s in self.fav:                    # one slot per weapon
                if self.fav[s] == key:
                    self.fav[s] = None
            self.fav[slot] = key
            self.msg = "%s -> %s slot" % (data.WEAPONS[key][0], "Left" if slot == "L" else "Right")

    # ---- player actions
    def step(self, dx, dy):
        if self.state != "play":
            return
        nx, ny = self.px + dx, self.py + dy
        foe = self.ent_at(nx, ny)
        if foe:
            self.punch(foe)
        elif not self.walkable(nx, ny):
            self.msg = "Blocked: " + data.TILES[self.tile(nx, ny)][0]
            return
        elif not self.can_move(self.px, self.py, dx, dy):
            self.msg = "Can't go that way."
            return
        else:
            self.px, self.py = nx, ny
            self.msg = ""
            self.reveal()
            self.pickup()
            if (nx, ny) == self.exit:
                self.state = "won"
                self.msg = "You made the gate!"
                return
        self.tick()

    def pickup(self):
        it = self.items.pop((self.px, self.py), None)
        if it == "c":
            n = 5 + self.rnd(11)
            self.caps += n
            self.msg = "+%d caps" % n
        elif it == "s":
            self.stims += 1
            self.msg = "Stim!"
        elif it == "w":
            self.owned.add("rifle")
            if not self.fav["R"]:
                self.fav["R"] = "rifle"
            self.msg = "Hunting Rifle! (Right arrow)"
        elif it:
            self.items[(self.px, self.py)] = it

    def punch(self, foe):
        sk = data.SKILL_UNARMED + data.ATTR["STR"] * 2
        if self.rnd(100) < 70 + sk // 10:
            dmg = 4 + data.ATTR["STR"]
            self.damage_enemy(foe, dmg)
            self.msg = "Punch %s -%d" % (foe.name, dmg)
        else:
            self.msg = "You miss."

    def wait(self):
        if self.state == "play":
            self.msg = ""
            self.tick()

    def use_stim(self):
        if self.state != "play":
            return
        if self.stims <= 0:
            self.msg = "No stims."
        elif self.hp >= self.maxhp:
            self.msg = "Already healthy."
        else:
            self.stims -= 1
            self.hp = min(self.maxhp, self.hp + data.STIM_HEAL)
            self.msg = "Stim +%d HP" % data.STIM_HEAL
            self.tick()

    # ---- Aimed shots (world is frozen until the player leaves aim mode)
    def aim_targets(self):
        rng = self.wpn()[3]
        out = []
        for e in self.ents:
            if not e.alive:
                continue
            d = cheb(e.x, e.y, self.px, self.py)
            if d <= rng and self.los(self.px, self.py, e.x, e.y):
                out.append((d, e))
        out.sort(key=lambda t: t[0])
        return [e for _, e in out]

    def hit_chance(self, e, part):
        d = cheb(e.x, e.y, self.px, self.py)
        c = (60 + data.ATTR["PER"] * 3 + data.SKILL_SMALL_GUNS // 5 - d * 5
             + data.PARTS[part][1] + self.wpn()[4])
        return max(5, min(95, c))

    def fire(self, e, part):
        if self.state != "play":
            return False
        name, wdmg, wap = self.wpn()[:3]
        if self.ap < wap:
            self.msg = "Not enough AP."
            return False
        self.ap -= wap
        label, _, mult, cripples = data.PARTS[part]
        if self.rnd(100) < self.hit_chance(e, part):
            crit = self.rnd(100) < data.ATTR["LCK"]
            dmg = wdmg * mult // 10 * (2 if crit else 1)
            self.damage_enemy(e, dmg)
            if e.alive and cripples:
                e.crip = 2
            self.msg = "%s%s -%d" % ("CRIT! " if crit else "", label, dmg)
        else:
            self.msg = "Missed %s." % e.name
        return True

    def damage_enemy(self, e, dmg):
        e.hp -= dmg
        if e.hp <= 0 and e.alive:
            e.alive = False
            self.kills += 1
            lo, hi = data.ENEMIES[e.kind][5], data.ENEMIES[e.kind][6]
            n = lo + self.rnd(hi - lo + 1)
            self.caps += n
            self.msg += " %s down +%dc" % (e.name, n)

    def end_aim(self):
        """Leaving aim mode lets the world move once."""
        if self.state == "play":
            self.tick()

    # ---- world tick
    def tick(self):
        self.turns += 1
        self.ap = min(self.maxap, self.ap + data.AP_REGEN)
        for e in self.ents:
            if e.alive and self.state == "play":
                self.enemy_act(e)
        if self.hp <= 0:
            self.hp = 0
            self.state = "dead"
            self.msg = "You died."

    def enemy_act(self, e):
        if e.crip > 0:
            e.crip -= 1
            return
        info = data.ENEMIES[e.kind]
        d = cheb(e.x, e.y, self.px, self.py)
        if d > data.AGGRO:
            return
        rng = info[4]
        if d == 1 and info[2]:
            if self.rnd(100) < 70:
                self.hurt(info[2], e.name + " hits")
            else:
                self.msg = e.name + " misses."
            return
        if rng and d <= rng and self.los(e.x, e.y, self.px, self.py):
            if self.rnd(100) < 62 - d * 7:
                self.hurt(info[3], e.name + " shoots")
            else:
                self.msg = e.name + " misses."
            return
        self.chase(e)

    def hurt(self, dmg, what):
        self.hp -= dmg
        self.msg = "%s -%d" % (what, dmg)

    def chase(self, e):
        dx, dy = self.px - e.x, self.py - e.y
        sx = (dx > 0) - (dx < 0)
        sy = (dy > 0) - (dy < 0)
        tries = [(sx, sy)]
        if abs(dx) >= abs(dy):
            tries += [(sx, 0), (0, sy)]
        else:
            tries += [(0, sy), (sx, 0)]
        for mx, my in tries:
            if (mx or my) and self.free(e.x + mx, e.y + my) and self.can_move(e.x, e.y, mx, my):
                e.x += mx
                e.y += my
                return
