# dust/data.py - static tables: tile legend, level map, enemy/weapon stats. Pure data, no Picoware imports.

VERSION = "v1.0.0-alpha.1"

# Terrain chars -> (name, height in levels, walkable)
TILES = {
    ".": ("sand", 0, True),
    ":": ("gravel", 0, True),
    "=": ("road", 0, True),
    "+": ("mesa", 1, True),       # raised walkable plateau (2.5D height)
    "~": ("water", 0, False),
    "#": ("rock", 2, False),
    "b": ("wall", 2, False),
    "h": ("crate", 1, False),
    "T": ("cactus", 0, False),
    "X": ("gate", 0, True),
}
# Entity/item chars sit on plain sand
OVERLAY = "Prgscw"

LEVEL = (
    "####################",
    "#P..:...~~~~...:...#",
    "#...:..c~~~~....s..#",
    "#.==.....~~...T....#",
    "#.=...hh....w:::...#",
    "#.=..r.h..+++......#",
    "#.====.....+++.g...#",
    "#....=..T..+++.....#",
    "#..c.=:::.......bbb#",
    "#....=:::.....s.bbb#",
    "#....===========..X#",
    "#....=....g.....bbb#",
    "#....=.~~.T....s...#",
    "#....=.~~..........#",
    "#.ccc..+++.....r...#",
    "#.....:+++:........#",
    "#..T.......hh...T..#",
    "#...:::.....g......#",
    "#...:::............#",
    "####################",
)

# Survivor attributes (shown in this order on the title and STAT screens)
ATTR_ORDER = ("STR", "END", "AGI", "PER", "INT", "CHA", "LCK")
ATTR = {"STR": 5, "END": 5, "AGI": 6, "PER": 6, "INT": 6, "CHA": 4, "LCK": 5}
SKILL_SMALL_GUNS = 45
SKILL_UNARMED = 30

# kind -> (name, hp, melee_dmg, ranged_dmg, ranged_range, caps_drop_lo, caps_drop_hi)
ENEMIES = {
    "r": ("Radscorpion", 30, 9, 0, 0, 4, 9),
    "g": ("Raider", 36, 5, 7, 4, 8, 16),
}

# Aimed body parts: (label, hit modifier %, damage multiplier x10, cripples)
PARTS = (
    ("Head", -25, 20, False),
    ("Torso", 0, 10, False),
    ("Legs", -10, 10, True),
)

# key -> (name, damage, AP cost, range, accuracy bonus %)
WEAPONS = {
    "pistol": ("10mm Pistol", 14, 20, 7, 0),
    "rifle": ("Hunting Rifle", 24, 32, 9, 8),
}
WEAPON_ORDER = ("pistol", "rifle")
AP_REGEN = 8
STIM_HEAL = 40
STIM_AP = 12
AGGRO = 8
