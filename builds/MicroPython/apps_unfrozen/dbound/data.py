# dbound/data.py - all game data: types, moves, creatures, items, maps, trainers, encounters.
# Pure data, no Picoware imports. Every creature, move, map and number here is original;
# only the *rules* (Gen-1 style battle formulas) were learned from the pokered disassembly.

VERSION = "v1.1.1"

# ---------------------------------------------------------------- types
FERAL, VENOM, SCALE, GRIT, RAD, TECH = "FERAL", "VENOM", "SCALE", "GRIT", "RAD", "TECH"
TYPES = (FERAL, VENOM, SCALE, GRIT, RAD, TECH)
# Physical types hit with STR vs END; special types hit with INT vs INT (Gen-1 split by type).
PHYSICAL = (FERAL, SCALE, GRIT)

# attacker -> {defender: multiplier x10}; anything missing is x1 (10)
CHART = {
    FERAL: {VENOM: 20, SCALE: 5, TECH: 5},
    VENOM: {SCALE: 20, GRIT: 5, VENOM: 5, TECH: 0},
    SCALE: {GRIT: 20, SCALE: 5, TECH: 5},
    GRIT: {FERAL: 20, RAD: 20, SCALE: 5},
    RAD: {FERAL: 20, TECH: 20, GRIT: 5, RAD: 5},
    TECH: {SCALE: 20, GRIT: 20, RAD: 5, TECH: 5},
}

# ---------------------------------------------------------------- moves
# name -> (type, power, accuracy %, pp, effect, effect_chance %)
# effects: None, "poison", "stun", "sleep", "atk_down", "acc_down", "def_up", "atk_up",
#          "spd_up2", "heal_half", "high_crit"
MOVES = {
    "Claw": (FERAL, 40, 100, 35, None, 0),
    "Lunge": (FERAL, 60, 95, 20, None, 0),
    "Snarl": (FERAL, 0, 100, 30, "atk_down", 100),
    "Rend": (FERAL, 85, 90, 10, "high_crit", 100),
    "Barb": (VENOM, 35, 100, 35, "poison", 30),
    "Spit": (VENOM, 60, 100, 20, "poison", 20),
    "Venom Fang": (VENOM, 80, 90, 10, "poison", 30),
    "Neurotoxin": (VENOM, 0, 75, 20, "stun", 100),
    "Tailsweep": (SCALE, 45, 100, 35, None, 0),
    "Hide Up": (SCALE, 0, 100, 30, "def_up", 100),
    "Jawlock": (SCALE, 75, 95, 15, None, 0),
    "Sandkick": (GRIT, 40, 100, 35, "acc_down", 30),
    "Dust Cloud": (GRIT, 0, 100, 20, "acc_down", 100),
    "Rockfall": (GRIT, 70, 90, 15, None, 0),
    "Irradiate": (RAD, 50, 100, 25, "poison", 20),
    "Rad Haze": (RAD, 0, 60, 15, "sleep", 100),
    "Gamma Burst": (RAD, 90, 85, 10, None, 0),
    "Zap": (TECH, 40, 100, 30, "stun", 10),
    "Overclock": (TECH, 0, 100, 20, "spd_up2", 100),
    "Laser": (TECH, 70, 95, 15, None, 0),
    "Self-Repair": (TECH, 0, 100, 10, "heal_half", 100),
}

# ---------------------------------------------------------------- creatures
# name -> (types, base (HP, STR, END, AGI, INT), catch_rate, base_exp, learnset [(level, move)], dex text)
SPECIES = {
    "Gilla": ((SCALE,), (45, 52, 62, 40, 45), 45, 64,
              [(1, "Tailsweep"), (1, "Hide Up"), (7, "Barb"), (12, "Jawlock")],
              "Beaded desert lizard. Bites and won't let go."),
    "Burrowl": ((FERAL,), (40, 56, 40, 66, 45), 45, 64,
                [(1, "Claw"), (1, "Snarl"), (8, "Dust Cloud"), (12, "Lunge")],
                "Digs a burrow and watches the road all night."),
    "Tinker": ((TECH,), (45, 45, 50, 45, 62), 45, 64,
               [(1, "Zap"), (1, "Overclock"), (9, "Laser"), (13, "Self-Repair")],
               "A scrap-built helper bot. Nobody knows who wound it."),
    "Scorpling": ((VENOM,), (35, 55, 50, 45, 30), 190, 55,
                  [(1, "Barb"), (5, "Claw"), (10, "Neurotoxin"), (15, "Spit")],
                  "Hides under warm rocks. Its tail tick-ticks."),
    "Glowrat": ((RAD,), (30, 45, 35, 60, 45), 255, 50,
                [(1, "Claw"), (3, "Irradiate"), (9, "Rad Haze")],
                "A hairless digger that glows faintly at night."),
    "Flyblow": ((VENOM,), (40, 35, 30, 55, 52), 200, 52,
                [(1, "Barb"), (4, "Spit"), (11, "Neurotoxin")],
                "Swollen drifting fly. Hums like a bad radio."),
    "Hornback": ((GRIT,), (55, 60, 58, 35, 30), 120, 70,
                 [(1, "Sandkick"), (6, "Dust Cloud"), (12, "Rockfall")],
                 "Curled horns hard as river stone."),
    "Yipper": ((FERAL,), (40, 55, 35, 66, 35), 190, 56,
               [(1, "Claw"), (4, "Snarl"), (10, "Lunge")],
               "Travels in packs. Laughs at the moon."),
    "Rattler": ((VENOM,), (40, 58, 40, 56, 40), 150, 62,
                [(1, "Barb"), (7, "Spit"), (13, "Venom Fang")],
                "Shakes its tail as a warning. Once."),
    "Clawmaw": ((SCALE, FERAL), (75, 95, 70, 70, 50), 25, 150,
                [(1, "Rend"), (1, "Jawlock"), (1, "Snarl"), (1, "Lunge")],
                "Apex of the flats. Raiders keep one on a chain."),
}
STARTERS = ("Gilla", "Burrowl", "Tinker")
# Dex order. (MicroPython dicts are not insertion-ordered, so never rely on SPECIES order.)
DEX = ("Gilla", "Burrowl", "Tinker", "Scorpling", "Glowrat", "Flyblow", "Hornback", "Yipper",
       "Rattler", "Clawmaw")

# ---------------------------------------------------------------- items
# name -> (price, kind, value, description)
ITEMS = {
    "Snare": (100, "catch", 12, "Throw to catch a wild critter."),
    "Stim": (150, "heal", 20, "Restores 20 HP."),
    "Super Stim": (300, "heal", 50, "Restores 50 HP."),
    "Antidote": (80, "cure", "poison", "Cures poison."),
}
SHOP = ("Snare", "Stim", "Super Stim", "Antidote")
SELL_RATE = 2                   # items sell for price // 2 (Gen-1)
WILD_CAPS = 3                   # a won wild fight drops 3 caps per level of the critter

# ---------------------------------------------------------------- maps
# Tile legend: (name, walkable)
TILES = {
    ".": ("sand", True), ",": ("scrub", True), "=": ("path", True), "T": ("cactus", False),
    "o": ("rock", False), "~": ("water", False), "W": ("wall", False), "R": ("roof", False),
    "D": ("door", True), "F": ("fence", False), "S": ("sign", False), "_": ("floor", True),
    "C": ("counter", False), "#": ("inwall", False), "B": ("shelf", False), "m": ("mat", True),
    "P": ("terminal", False),       # storage terminal: A opens the box
}

# Each map: rows, encounter rate (/256 per scrub step), encounter table [(weight%, species, level)],
# warps {(x, y): (map, x, y, facing)}, npcs, signs {(x, y): text}, items {(x, y): item}
# A trainer's team entry is (species, level) or (species, level, [moves]) to set its moves;
# "heals": (item, count) lets it heal a critter below a quarter HP (battle.py's trainer AI).
MAPS = {
    "Dry Wells": {
        "rows": (
            "TTTTTTT==TTTTTTT",
            "T......==......T",
            "T.RRRR.==.RRRR.T",
            "T.RRRR.==.RRRR.T",
            "T.WWDW.==.WDWW.T",
            "T...=..==..=...T",
            "T...========...T",
            "T.....S==......T",
            "T.oo...==...,,,T",
            "T......==...,,,T",
            "T~~~...==......T",
            "T~~~...==..T...T",
            "T......==......T",
            "TTTTTTTTTTTTTTTT",
        ),
        "rate": 0,
        "wild": [],
        "warps": {(4, 4): ("Clinic", 4, 5, "up"), (11, 4): ("Trading Post", 4, 5, "up"),
                  (7, 0): ("Route 1", 6, 22, "up"), (8, 0): ("Route 1", 7, 22, "up")},
        "npcs": [
            {"id": "oldtimer", "name": "Old-timer", "x": 3, "y": 9, "face": "right", "look": "elder",
             "talk": ["Dry Wells ain't much,", "but the Doc's clinic", "patches critters free.",
                      "Heat's what kills folks", "out here. Listen close."], "note": "heat"},
        ],
        "signs": {(6, 7): ["DRY WELLS", "Clinic west, Post east.", "Route 1 to the north."]},
        "items": {},
        "border": "T", "music": "town",
    },
    "Clinic": {
        "rows": (
            "##########",
            "#B______P#",
            "#__CCCC__#",
            "#________#",
            "#________#",
            "#________#",
            "#___mm___#",
            "##########",
        ),
        "rate": 0, "wild": [],
        "warps": {(4, 6): ("Dry Wells", 4, 5, "down"), (5, 6): ("Dry Wells", 4, 5, "down")},
        "npcs": [{"id": "doc", "name": "Doc", "x": 4, "y": 1, "face": "down", "look": "doc", "role": "doc"}],
        "signs": {}, "items": {}, "indoor": True, "music": "town",
    },
    "Trading Post": {
        "rows": (
            "##########",
            "#B______B#",
            "#__CCCC__#",
            "#________#",
            "#________#",
            "#________#",
            "#___mm___#",
            "##########",
        ),
        "rate": 0, "wild": [],
        "warps": {(4, 6): ("Dry Wells", 11, 5, "down"), (5, 6): ("Dry Wells", 11, 5, "down")},
        "npcs": [{"id": "clerk", "name": "Clerk", "x": 4, "y": 1, "face": "down", "look": "clerk", "role": "shop"}],
        "signs": {}, "items": {}, "indoor": True, "music": "town",
    },
    "Route 1": {
        "rows": (
            "ooooo==ooooo",
            "o,,,,==,,,,o",
            "o,,,,==,,,,o",
            "o....==....o",
            "o.T..==..T.o",
            "o....=====.o",
            "o,,,.....=.o",
            "o,,,..T..=.o",
            "o,,,.....=.o",
            "o..======..o",
            "o..=..,,,,,o",
            "o..=..,,,,,o",
            "oT.=..,,,,,o",
            "o..=.......o",
            "o..====....o",
            "o~~~..=....o",
            "o~~~..=.T..o",
            "o,,,,,=,,,,o",
            "o,,,,,=,,,,o",
            "o.....==...o",
            "o.T...==...o",
            "o.....==S..o",
            "o.....==...o",
            "oooooo==oooo",
        ),
        "rate": 26,
        "wild": [(40, "Glowrat", 3), (25, "Yipper", 3), (20, "Scorpling", 4), (10, "Flyblow", 4), (5, "Rattler", 5)],
        "warps": {(6, 23): ("Dry Wells", 7, 1, "down"), (7, 23): ("Dry Wells", 8, 1, "down"),
                  (5, 0): ("Cactus Flats", 5, 8, "up"), (6, 0): ("Cactus Flats", 6, 8, "up")},
        "npcs": [
            {"id": "sal", "name": "Drifter Sal", "x": 8, "y": 13, "face": "left", "look": "drifter",
             "sight": 3, "team": [("Yipper", 5)], "reward": 30,
             "before": ["Hey! You look like", "you got a critter."], "after": ["Road's all yours."]},
            {"id": "moe", "name": "Prospector Moe", "x": 10, "y": 3, "face": "left", "look": "prospector",
             "sight": 4, "team": [("Hornback", 6), ("Glowrat", 5)], "reward": 35,
             "before": ["My claim! My rocks!", "Get offa my claim!"],
             "after": ["Fine, fine. Pass.", "My shack's full of rat", "mess. Here's what I do."],
             "note": "droppings"},
        ],
        "signs": {(8, 21): ["ROUTE 1", "Dry Wells <> Cactus Flats", "Read before you go:"],
                  (8, 16): ["A scrap of paper is", "caught on the spines."]},
        "notes": {(8, 21): "water", (8, 16): "lost"},
        "items": {(1, 10): "Snare", (10, 20): "Stim", (10, 7): "Antidote"},
        "border": "o", "music": "route",
    },
    "Cactus Flats": {
        "rows": (
            "TTTTTTTTTTTT",
            "T..FFFFFF..T",
            "T..F....F..T",
            "T..F....F..T",
            "T..FF..FF..T",
            "T....==....T",
            "T.T..==..T.T",
            "T....==....T",
            "T,,,,==,,,,T",
            "TTTTT==TTTTT",
        ),
        "rate": 30,
        "wild": [(30, "Yipper", 6), (25, "Rattler", 7), (20, "Hornback", 7), (15, "Flyblow", 6), (10, "Glowrat", 7)],
        # after Boss Vex: his Clawmaw runs loose (1.5: every critter can be caught)
        "wild_post": [(27, "Yipper", 8), (23, "Rattler", 9), (18, "Hornback", 9), (14, "Flyblow", 8),
                      (8, "Glowrat", 9), (10, "Clawmaw", 12)],
        "warps": {(5, 9): ("Route 1", 5, 1, "down"), (6, 9): ("Route 1", 6, 1, "down")},
        "npcs": [
            {"id": "vex", "name": "Boss Vex", "x": 5, "y": 2, "face": "down", "look": "boss",
             "sight": 3, "team": [("Rattler", 9, ["Venom Fang", "Spit", "Neurotoxin"]),
                                  ("Hornback", 10, ["Rockfall", "Sandkick", "Dust Cloud"]),
                                  ("Clawmaw", 11)],
             "heals": ("Super Stim", 1), "reward": 25, "boss": True,
             "before": ["So you're the courier", "beating my crew.", "Meet my pet."],
             "after": ["...Take the road.", "Flats are yours.", "My Clawmaw slipped its",
                       "chain, too. It's loose", "out in the scrub now."]},
        ],
        "signs": {},
        "items": {(10, 2): "Super Stim", (1, 3): "note:boil"},
        "border": "T", "music": "route",
    },
}
# ---------------------------------------------------------------- field notes (track S.1)
# Real survival lessons, each checked against a public source (docs/SURVIVAL.md). The text is in
# notes.txt (read from the card a note at a time); the source keys map to links in
# tools/note_sources.py. (id, title, source key, where it's found). The found flag is "note:<id>".
NOTES = (
    ("heat", "Heatstroke", "cdc_heat", "the old-timer, Dry Wells"),
    ("exhaustion", "Heat exhaustion", "cdc_heat", "Doc, first visit"),
    ("water", "Desert water", "nps_water", "the Route 1 sign"),
    ("lost", "Lost", "usfs_lost", "a cactus on Route 1"),
    ("snakebite", "Snakebite", "cdc_snakes", "Doc, after you meet a Rattler"),
    ("droppings", "Rat droppings", "cdc_rodents", "Prospector Moe, once beaten"),
    ("boil", "Safe water", "cdc_boil", "a page in Cactus Flats"),
    ("bleeding", "Bleeding", "ready_bleeding", "Doc, a later visit"),
)
DOC_NOTES = ("exhaustion", "bleeding")      # Doc hands these out one per visit, in this order
# (and "snakebite" first, once you've met a Rattler)

START = ("Dry Wells", 7, 9, "up")
START_CAPS = 500
TRAINER_BASE_EXP_BONUS = 15     # x10 -> 1.5x exp from trainer critters (Gen-1)
