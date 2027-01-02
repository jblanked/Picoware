# dbound/data.py - game data: types, moves, creatures, items and tiles. Maps, the people on them,
# trainer teams and encounters are in maps.txt on the card (world.py reads one map at a time).
# Pure data, no Picoware imports. Every creature, move, map and number here is original;
# only the *rules* (Gen-1 style battle formulas) were learned from the pokered disassembly.

VERSION = "v3.8.2"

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
#          "spd_up2", "heal_half", "high_crit", "def_down", "burn"
MOVES = {
    "Claw": (FERAL, 40, 100, 35, None, 0),
    "Lunge": (FERAL, 60, 95, 20, None, 0),
    "Snarl": (FERAL, 0, 100, 30, "atk_down", 100),
    "Rend": (FERAL, 85, 90, 10, "high_crit", 100),
    "Rake": (FERAL, 65, 100, 15, "high_crit", 100),     # Burrowl's, from Lv7 until Rend (Lv12)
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
    "Hackles": (FERAL, 0, 100, 30, "atk_up", 100),
    "Pinch": (SCALE, 55, 100, 25, None, 0),
    "Grind": (GRIT, 55, 95, 25, "def_down", 30),
    "Landslide": (GRIT, 95, 85, 10, None, 0),
    "Ion Beam": (RAD, 65, 100, 20, None, 0),
    "Arc Blast": (TECH, 100, 85, 5, None, 0),
    "Shellslam": (SCALE, 90, 85, 10, None, 0),
    "Thunderclap": (TECH, 80, 90, 10, "stun", 20),
    "Night Bite": (FERAL, 70, 100, 15, None, 0),
    "Acid Wash": (VENOM, 70, 95, 15, "def_down", 20),
    "Bonecrush": (FERAL, 95, 85, 10, None, 0),
    "Toxic Tide": (VENOM, 95, 85, 10, "poison", 20),
    "Undertow": (SCALE, 105, 80, 5, None, 0),
    "Fault Line": (GRIT, 110, 75, 5, None, 0),
    "Meltdown": (RAD, 110, 75, 5, None, 0),
    "Kindle": (RAD, 0, 85, 15, "burn", 100),            # v1.6: burns
    "Scorch": (RAD, 60, 100, 20, "burn", 30),
    "Firebrand": (FERAL, 80, 95, 10, "burn", 20),
    "Slag Shot": (TECH, 80, 95, 10, "burn", 20),
    "Cinder Rain": (RAD, 100, 80, 5, "burn", 30),
}

# ---------------------------------------------------------------- creatures
# name -> (types, base (HP, STR, END, AGI, INT), catch_rate, base_exp, 0 (what it learns is in learn.txt), dex text
#          and, for some, (level, next form): what it becomes after the battle that brings it there)
# Base AGI is also the crit stat: a high-crit move (Rend, Rake) crits AGI // 2 * 8 times in 256, so
# at base AGI 64 or more it always crits. Burrowl and Yipper are over that line, Clawmaw is kept
# under it (tests/test_battle.py pins each species). Stats, learnsets and Vex's team are tuned
# together for the 1.3 targets: after any change here, run tools/balance_sim.py --targets -n 2400.
# Burrowl's Rend came at Lv7 until v1.3.0-alpha.2. Rake holds its place until Lv12: with Lunge alone
# a Burrowl party beat Vex 33% of the time (the target is 60-75%).
SPECIES = {
    "Gilla": ((SCALE,), (45, 52, 62, 55, 45), 45, 64, 0, "", (22, "Beadback")),
    "Burrowl": ((FERAL,), (40, 56, 40, 66, 45), 45, 64, 0, "", (22, "Barrowl")),
    "Tinker": ((TECH,), (45, 45, 50, 45, 62), 45, 64, 0, "", (22, "Tinsmith")),
    "Scorpling": ((VENOM,), (35, 55, 50, 45, 30), 190, 55, 0, "", (20, "Scaldtail")),
    "Glowrat": ((RAD,), (30, 45, 35, 60, 45), 255, 50, 0, "", (19, "Halorat")),
    "Flyblow": ((VENOM,), (40, 35, 30, 55, 52), 200, 52, 0, "", (20, "Blightfly")),
    "Hornback": ((GRIT,), (55, 60, 58, 35, 30), 120, 70, 0, "", (21, "Cragback")),
    "Yipper": ((FERAL,), (40, 55, 35, 66, 35), 190, 56, 0, "", (19, "Yowler")),
    "Rattler": ((VENOM,), (40, 58, 40, 56, 40), 150, 62, 0, "", (20, "Rattlash")),
    "Clawmaw": ((FERAL,), (75, 95, 70, 48, 57), 25, 150, 0, ""),
    "Plodshell": ((SCALE, GRIT), (60, 50, 75, 20, 40), 90, 80, 0, ""),
    "Ramshack": ((GRIT,), (60, 70, 50, 50, 30), 100, 78, 0, ""),
    "Tincrab": ((TECH,), (45, 55, 70, 35, 50), 120, 72, 0, ""),
    "Glazard": ((RAD, GRIT), (45, 45, 50, 55, 65), 90, 78, 0, ""),
    "Sootwing": ((RAD, VENOM), (45, 30, 40, 62, 65), 150, 70, 0, ""),
    "Sparkjaw": ((FERAL, TECH), (70, 70, 65, 50, 70), 25, 160, 0, ""),
    "Mudhopper": ((GRIT, VENOM), (55, 50, 55, 48, 45), 140, 82, 0, ""),
    "Voltick": ((TECH, RAD), (40, 40, 46, 63, 62), 140, 84, 0, ""),
    "Murkbat": ((RAD, FERAL), (48, 55, 40, 63, 54), 120, 86, 0, ""),
    "Siltfang": ((VENOM, SCALE), (52, 62, 52, 58, 40), 90, 90, 0, ""),
    "Brineback": ((SCALE, RAD), (98, 75, 76, 25, 58), 45, 175, 0, ""),
    # ---- next forms (v1.5): what the first nine become, at the level in their last field
    "Beadback": ((SCALE, VENOM), (62, 70, 80, 60, 58), 45, 150, 0, ""),
    "Barrowl": ((FERAL,), (58, 76, 55, 76, 58), 45, 150, 0, ""),
    "Tinsmith": ((TECH,), (62, 55, 66, 55, 82), 45, 150, 0, ""),
    "Scaldtail": ((VENOM,), (55, 75, 68, 55, 45), 90, 135, 0, ""),
    "Halorat": ((RAD,), (50, 58, 50, 63, 66), 110, 130, 0, ""),
    "Blightfly": ((VENOM, RAD), (58, 45, 48, 60, 74), 100, 132, 0, ""),
    "Cragback": ((GRIT,), (76, 80, 78, 40, 40), 60, 150, 0, ""),
    "Yowler": ((FERAL,), (60, 75, 50, 72, 45), 90, 132, 0, ""),
    "Rattlash": ((VENOM,), (58, 78, 55, 62, 52), 75, 140, 0, ""),
    # ---- the pan and the mine (v1.5)
    "Dustjack": ((FERAL, GRIT), (58, 68, 50, 63, 45), 120, 118, 0, ""),
    "Pickmole": ((GRIT,), (66, 78, 66, 34, 40), 110, 124, 0, ""),
    "Borebot": ((TECH, GRIT), (60, 74, 74, 42, 55), 90, 130, 0, ""),
    "Slagworm": ((SCALE, TECH), (72, 70, 80, 38, 58), 75, 138, 0, ""),
    # ---- the burn and the scrapyard (v1.6)
    "Sootmutt": ((FERAL, RAD), (62, 72, 56, 63, 58), 100, 140, 0, ""),
    "Charbuck": ((GRIT, FERAL), (74, 78, 64, 56, 42), 80, 146, 0, ""),
    "Kilnbeak": ((RAD,), (56, 52, 52, 63, 80), 90, 142, 0, ""),
    "Wickmoth": ((TECH, VENOM), (54, 40, 50, 61, 78), 100, 138, 0, ""),
    "Magpicker": ((TECH, FERAL), (56, 70, 52, 63, 62), 100, 142, 0, ""),
    "Balebox": ((TECH,), (84, 76, 86, 24, 56), 60, 154, 0, ""),
    "Tirecoil": ((SCALE, FERAL), (70, 80, 62, 52, 40), 85, 146, 0, ""),
    # ---- the fort (v1.7)
    "Drumtusk": ((GRIT, FERAL), (82, 84, 74, 48, 40), 70, 160, 0, ""),
    "Flarehawk": ((RAD, FERAL), (68, 76, 58, 63, 73), 70, 160, 0, ""),
    # ---- the crater (v1.8)
    "Shardwyrm": ((RAD, SCALE), (95, 80, 82, 45, 80), 25, 200, 0, ""),
}
LEARN = bytearray()             # what each critter learns, in DEX order: how many moves, then a level and a move's
                                # place among the sorted MOVES for each (learn.txt; as tables they took 8 KB of heap)


def learn(lines):
    """Read learn.txt (its lines "<Species>: <level> <Move>, ...") into LEARN."""
    ids, rows = sorted(MOVES), {}
    for ln in lines:
        sp, _, v = ln.partition(":")
        rows[sp] = b = bytearray()
        for e in v.split(","):
            lv, _, mv = e.strip().partition(" ")
            b.append(int(lv))
            b.append(ids.index(mv))
    out = bytearray()
    for sp in DEX:
        out.append(len(rows[sp]))
        out.extend(rows[sp])
    LEARN[:] = out


def learnset(species):
    """What a species learns -> [(level, move)], in the order it learns it."""
    if not LEARN:                       # (nobody mounted a card: a tool or a test)
        with open(__file__[:-7] + "learn.txt") as f:
            learn([ln.strip() for ln in f if ":" in ln and ln[0] != "#"])
    i, ids = 0, sorted(MOVES)
    for _ in range(DEX.index(species)):
        i += 1 + LEARN[i]
    return [(LEARN[j], ids[LEARN[j + 1]]) for j in range(i + 1, i + 1 + LEARN[i], 2)]


STARTERS = ("Gilla", "Burrowl", "Tinker")
# Dex order. (MicroPython dicts are not insertion-ordered, so never rely on SPECIES order.)
DEX = ("Gilla", "Burrowl", "Tinker", "Scorpling", "Glowrat", "Flyblow", "Hornback", "Yipper",
       "Rattler", "Clawmaw", "Plodshell", "Ramshack", "Tincrab", "Glazard", "Sootwing", "Sparkjaw",
       "Mudhopper", "Voltick", "Murkbat", "Siltfang", "Brineback",
       "Beadback", "Barrowl", "Tinsmith", "Scaldtail", "Halorat", "Blightfly", "Cragback", "Yowler",
       "Rattlash", "Dustjack", "Pickmole", "Borebot", "Slagworm",
       "Sootmutt", "Charbuck", "Kilnbeak", "Wickmoth", "Magpicker", "Balebox", "Tirecoil",
       "Drumtusk", "Flarehawk", "Shardwyrm")

# ---------------------------------------------------------------- items
# name -> (price, kind, value, description). Kinds: "catch" (value: catch factor), "heal" (HP),
# "cure" (the status it cures), "revive" (a fainted critter comes back with value % of its max HP)
# "ap" (every move of one critter regains value uses; 99 = all of them) and "kit" (the go-bag:
# kept, never used up, sold or thrown; the game asks whether you carry it).
ITEMS = {
    "Snare": (100, "catch", 12, "Throw to catch a wild critter."),
    "Stim": (150, "heal", 20, "Restores 20 HP."),
    "Super Stim": (300, "heal", 50, "Restores 50 HP."),
    "Antidote": (80, "cure", "poison", "Cures poison."),
    "Pick-Me-Up": (500, "revive", 50, "Revives a downed critter to half HP."),
    "Trail Mix": (250, "ap", 10, "Every move gets 10 AP back."),
    "Wire Snare": (250, "catch", 8, "Holds better than a Snare."),
    "Wake-Up": (120, "cure", "sleep", "Wakes a sleeping critter."),
    "Cool Wrap": (120, "cure", "burn", "Cool, wet and clean. Soothes a burn."),
    "Field Kit": (700, "heal", 999, "Restores all of one critter's HP."),
    "Canteen": (0, "kit", 0, "Go-bag. A gallon a day, for each of you."),
    "Lamp": (0, "kit", 0, "Go-bag. Lights up dark floors."),
    "Whistle": (0, "kit", 0, "Go-bag. Three blasts call for help."),
    "Radio": (0, "kit", 0, "Go-bag. Warns you before a storm."),
    "Med Tin": (0, "kit", 0, "Go-bag. Bandages and clean gloves."),
}
SHOP = ("Snare", "Stim", "Super Stim", "Antidote")    # what a shop sells unless its npc has "stock"
BAG = ("Snare", "Wire Snare", "Stim", "Super Stim", "Field Kit", "Antidote", "Wake-Up", "Cool Wrap",
       "Pick-Me-Up", "Trail Mix", "Canteen", "Lamp", "Whistle", "Radio", "Med Tin")          # every item, in bag order
SELL_RATE = 2                   # items sell for price // 2 (Gen-1)
WILD_CAPS = 3                   # a won wild fight drops 3 caps per level of the critter

# ---------------------------------------------------------------- maps
# Tile legend: (name, walkable)
TILES = {
    ".": ("sand", True), ",": ("scrub", True), "=": ("path", True), "T": ("cedar", False),
    "o": ("rock", False), "~": ("water", False), "W": ("wall", False), "R": ("roof", False),
    "D": ("door", True), "F": ("fence", False), "S": ("sign", False), "_": ("floor", True),
    "C": ("counter", False), "#": ("inwall", False), "B": ("shelf", False), "m": ("mat", True),
    "P": ("terminal", False),       # storage terminal: A opens the box
    "^": ("cliff", False), "H": ("tower", False),
    "t": ("burnt tree", False), "k": ("wreck", False),
    "z": ("rest spot", False),      # face it and press A: the critters with you are healed
    "v": ("ledge", False), "<": ("ledge", False), ">": ("ledge", False),    # one-way: hopped south,
    "L": ("lock", False),           # west or east, onto the cell beyond (world.walk). A lock is
    ":": ("dark floor", True),      # shut until what its "lock" line needs holds, then open for
    "g": ("bad air", True),         # looks like floor; nobody gets in while the "gas" line holds
    "G": ("gate", False), "h": ("open gate", True), "I": ("lever", False), "i": ("ice", True),   # (puzzles)
    "w": ("low ground", True),      # good. Nobody walks onto a dark floor without the flag "lamp".
}                                   # Low ground is water while the map's "flood" condition holds

# The maps themselves are not in the program: each is a block of maps.txt on the card, read when
# you walk in (world.get_map). docs/AUTHORING.md lists what a block can hold.
# ---------------------------------------------------------------- field notes (track S.1)
# Real survival lessons, each checked against a public source (docs/SURVIVAL.md). The text is in
# notes.txt (read from the card a note at a time); the source keys map to links in
# tools/note_sources.py. (id, title, source key, where it's found). The found flag is "note:<id>".
NOTES = (
    ("heat", "Heatstroke", "cdc_heat", "the old-timer, Peebles"),
    ("exhaustion", "Heat exhaustion", "cdc_heat", "Doc, first visit"),
    ("water", "Trail water", "nps_water", "the Route 41 sign"),
    ("lost", "Lost", "usfs_lost", "a cedar on Route 41"),
    ("snakebite", "Snakebite", "cdc_snakes", "Doc, after you meet a Rattler"),
    ("droppings", "Rat droppings", "cdc_rodents", "Prospector Moe, once beaten"),
    ("boil", "Safe water", "cdc_boil", "a page in Brush Creek"),
    ("bleeding", "Bleeding", "ready_bleeding", "Doc, a later visit"),
    ("kit", "The go-bag", "ready_kit", "Clerk Nettie, Town Hall"),
    ("store", "Stored water", "ready_kit", "a page in the Cistern"),
    ("plan", "Family plan", "ready_plan", "Baker Bea, Peebles"),
    ("texts", "Texting", "ready_plan", "Assistant Pell, Hilltop Camp"),
    ("washes", "Fast water", "nws_flood", "the Spillway sign"),
    ("dust", "Tornadoes", "nws_tornado", "Driver Moss, Hilltop Camp"),
    ("lightning", "Lightning", "nws_lightning", "Operator Quill, once beaten"),
    ("sips", "Drinking in heat", "niosh_sips", "Drover Gorse, the Caravan Ring"),
    ("quake", "Earthquakes", "ready_quake", "Chief Marrow, Felicity"),
    ("after", "After a quake", "ready_quake", "Shift Boss Dell, once settled"),
    ("gasleak", "Gas leaks", "phmsa_gas", "Lampmaker Orla, Felicity"),
    ("neighbors", "Neighbors", "ready_heat", "Chief Marrow, for the doors"),
    ("trapped", "Trapped", "ready_quake", "Driller Ansel, Flooded Level"),
    ("badair", "Old mines", "blm_mines", "Linnet, Felicity"),
    ("goearly", "Wildfire", "usfa_wildfire", "Teacher Amity, Lastgreen"),
    ("embers", "Embers", "calfire_embers", "Orchardist Abel, Lastgreen"),
    ("smoke", "Smoke", "epa_smoke", "Teacher Amity, for the school"),
    ("burns", "Burns", "medline_burns", "Medic Rowan, Lastgreen"),
    ("wires", "Fallen wires", "esfi_wires", "Lineman Kit, Fire Road"),
    ("generator", "Generators", "cdc_generator", "Watchman Dov, Middletown"),
    ("food", "Food, no power", "fsis_power", "Cook Barnaby, Mess Hall"),
    ("bleach", "Bleach for water", "epa_bleach", "Medic Adair, the Stockade"),
    ("cleanup", "Cleaning up", "cdc_cleanup", "the ruin in Peebles"),
    ("stress", "After it's over", "cdc_stress", "Listener Noor, the Aid Tent"),
    ("fallout", "Radiation", "cdc_radiation", "Keeper Bess, the Blockhouse"),
    ("distance", "Wild animals", "nps_wildlife", "Fay, for a good picture"),
)
DOC_NOTES = ("exhaustion", "bleeding")      # Doc hands these out one per visit, in this order
# (and "snakebite" first, once you've met a Rattler)

# ---------------------------------------------------------------- karma and reputation
# Dialogue choices (talk.txt) and trainer wins and losses ("won" / "lost" effects above) move them;
# the ending (ending.txt) and later conversations read them. See docs/WRITING.md.
FACTIONS = (("town", "Peebles"), ("tinroof", "Hillsboro"), ("mesa", "Hilltop Camp"),
            ("glass", "Felicity"), ("green", "Lastgreen"), ("raiders", "Raiders"))
KARMA_TITLES = ((10, "Wellkeeper"), (4, "Good Hand"), (-3, "Drifter"), (-9, "Rattlesnake"),
                (-999, "Dust Devil"))
REP_WORDS = ((6, "Beloved"), (2, "Liked"), (-1, "Known"), (-5, "Disliked"), (-999, "Hated"))

# Renamed names: old -> new. tools/rename.py adds a line here for every species, move, item or
# map it renames, so saves written before the rename still load (world.alias).
ALIASES = {
    "Tinroof Clinic": "Hillsboro Clinic",
    "Juniper Ridge": "Cedar Ridge",
    "Tinroof Store": "Hillsboro Store",
    "Cactus Flats": "Brush Creek",
    "Glass Dunes": "Ash Ponds",
    "Mesa Clinic": "Hilltop Clinic",
    "Bone Flats": "Bone Lick",
    "Glasswater": "Felicity",
    "Mesa Store": "Hilltop Store",
    "Pan's Edge": "River's Edge",
    "Radio Mesa": "Radio Hill",
    "Shade Walk": "Towpath",
    "Dry Wells": "Peebles",
    "Mesa Camp": "Hilltop Camp",
    "Wash Road": "Bottom Road",
    "Long Pan": "Mudflat",
    "Route 1": "Route 41",
    "Route 2": "Route 73",
    "Tinroof": "Hillsboro",
    "Rustgate Keep": "Union Terminal",
    "Smelter Fork": "Mill Fork",
    "Cable Flats": "Mill Creek",
    "Crater Camp": "Fernald Camp",
    "Glass Store": "Felicity Store",
    "Storm Drain": "Subway Tube",
    "Barter Row": "Middletown",
    "Char Flats": "Char Hollow",
    "Glass Gate": "Plant Gate",
    "Gate Camp": "Queensgate",
    "Hot Sands": "Hot Fields",
}

START = ("Peebles", 7, 9, "up")
START_CAPS = 500
TRAINER_BASE_EXP_BONUS = 15     # x10 -> 1.5x exp from trainer critters (Gen-1)
