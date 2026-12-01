"""Screen identifiers, field indices and toolbox categories."""

from micropython import const

N_GRADES = (0.025, 0.05, 0.1, 0.2, 0.4, 0.8, 1.6, 3.2, 6.3, 12.5, 25.0, 50.0)
SCREEN_CALC = const(0)
SCREEN_TOOLBOX = const(1)
SCREEN_TAPER = const(2)
SCREEN_CHART = const(3)
SCREEN_TAP = const(4)
SCREEN_HELP = const(5)
SCREEN_THREAD = const(6)
SCREEN_CONVERT = const(7)
SCREEN_OPTIONS = const(8)
SCREEN_KNURL = const(9)
SCREEN_DRILL = const(10)
SCREEN_CENTER = const(11)
SCREEN_MORSE = const(12)
SCREEN_CLEAR = const(13)
SCREEN_SURFACE = const(14)
SCREEN_FITS = const(15)
SCREEN_TOOL_MGR = const(16)
SCREEN_WIRE = const(17)
SCREEN_WEIGHT = const(18)
SCREEN_HARDNESS = const(19)
SCREEN_SPEED = const(20)
SCREEN_GEARS = const(22)
SCREEN_BOLT_CIRCLE = const(23)
SCREEN_TRIANGLE = const(24)
SCREEN_ARC = const(25)
SCREEN_DRILL_PT = const(26)
SCREEN_GRAPH = const(27)
SCREEN_TAP_HOLE = const(28)
SCREEN_MATERIAL = const(29)
FIELD_UNIT = const(0)
FIELD_TYPE = const(1)
FIELD_WORK = const(2)
FIELD_GRADE = const(3)
FIELD_CUTTER = const(4)
FIELD_PROC = const(5)
FIELD_PASS = const(6)
FIELD_APPLY_DOC = const(7)
FIELD_DIAM = const(8)
FIELD_LEN = const(9)
FIELD_VC = const(10)
FIELD_FEED = const(11)
FIELD_DOC = const(12)
FIELD_MAIN_TOOLBOX = const(13)
FIELD_MAIN_HELP = const(14)
PROC_NAMES = ("TURN", "FACE", "PART", "CHAMF", "BORE", "DRILL")
WORK_NAMES = (
    "ALUM",
    "BRASS",
    "MILD ST",
    "STAINLS",
    "CST IRN",
    "PLASTIC",
    "TITAN",
    "COPPER",
    "MED/HI-C",
    "TOOL ST",
    "SUPERAL",
    "BRONZE",
)
TOOLBOX_MENU = [
    (
        "Charts & Refs",
        [
            ("Cutting Speed Guide", SCREEN_CHART),
            ("Tap Sizes", SCREEN_TAP),
            ("Drill Sizes", SCREEN_DRILL),
            ("Center Drills", SCREEN_CENTER),
            ("Morse Tapers", SCREEN_MORSE),
            ("SHCS Clearances", SCREEN_CLEAR),
            ("Surface Finishes", SCREEN_SURFACE),
            ("ISO Fits", SCREEN_FITS),
            ("Knurling Guide", SCREEN_KNURL),
            ("Hardness Chart", SCREEN_HARDNESS),
            ("Preset RPM Chart", SCREEN_GRAPH),
        ],
    ),
    (
        "Calculators",
        [
            ("Taper Angle", SCREEN_TAPER),
            ("Threading Assist", SCREEN_THREAD),
            ("Unit Converter", SCREEN_CONVERT),
            ("3-Wire Thread", SCREEN_WIRE),
            ("Stock Weight", SCREEN_WEIGHT),
            ("Speeds & Feeds", SCREEN_SPEED),
            ("Change Gears", SCREEN_GEARS),
            ("Bolt Circle", SCREEN_BOLT_CIRCLE),
            ("Drill Pt Depth", SCREEN_DRILL_PT),
            ("Tap Drill Calc", SCREEN_TAP_HOLE),
            ("Right Triangle", SCREEN_TRIANGLE),
            ("Arc & Chord", SCREEN_ARC),
        ],
    ),
    (
        "Management",
        [("Machine Options", SCREEN_OPTIONS), ("Tool Manager", SCREEN_TOOL_MGR)],
    ),
]
TP_D = const(0)
TP_d = 1
TP_L = const(2)
TP_BACK = const(3)
TH_TYPE = const(0)
TH_DIAM = const(1)
TH_PITCH = const(2)
TH_BACK = const(3)
CV_UNIT = const(0)
CV_VAL = const(1)
CV_BACK = const(2)
WR_TYPE = const(0)
WR_DIAM = const(1)
WR_PITCH = const(2)
WR_WIRE = const(3)
WR_BACK = const(4)
WT_MATL = const(0)
WT_GRADE = const(1)
WT_DIAM = const(2)
WT_LEN = const(3)
WT_BACK = const(4)
SP_DIAM = const(0)
SP_VC = const(1)
SP_FEED = const(2)
SP_BACK = const(3)
OPT_FEED_CAP = const(0)
OPT_RPM_CAP = const(1)
OPT_RA_DISP = const(2)
OPT_MOTOR_PWR = const(3)
OPT_MOTOR_EFF = const(4)
OPT_AUTO_DOC = const(5)
OPT_BACK = const(6)
TM_BACK = const(0)
TM_NEW = const(1)
TM_DEL = const(2)
TM_SELECT = const(3)
TM_RENAME = const(4)
TM_TYPE = const(5)
TM_RAD = const(6)
GR_PITCH_CUT = const(0)
GR_PITCH_LS = const(1)
GR_GEARS = const(2)
GR_BACK = const(3)
BC_DIAM = const(0)
BC_HOLES = const(1)
BC_BACK = const(2)
TR_MODE = const(0)
TR_V1 = const(1)
TR_V2 = const(2)
TR_BACK = const(3)
AR_RADIUS = const(0)
AR_ANGLE = const(1)
AR_BACK = const(2)
DP_DIAM = const(0)
DP_ANGLE = const(1)
DP_BACK = const(2)
TD_DIAM = const(0)
TD_PITCH = const(1)
TD_BACK = const(2)
UNIT_METRIC = const(0)
UNIT_IMP = const(1)
CUT_HSS = const(0)
CUT_CARB = const(1)
WORK_ALU = const(0)
WORK_BRASS = const(1)
WORK_MILD = const(2)
WORK_STAIN = const(3)
WORK_CAST = const(4)
WORK_PLAST = const(5)
WORK_TITAN = const(6)
WORK_COPPER = const(7)
WORK_MED_C = const(8)
WORK_TOOL_ST = const(9)
WORK_SUPER = const(10)
WORK_CUSN12 = const(11)
TYPE_HOBBY = const(0)
TYPE_INDUST = const(1)
PROC_TURN = const(0)
PROC_FACE = const(1)
PROC_PART = const(2)
PROC_CHAMFER = const(3)
PROC_BORE = const(4)
PROC_DRILL = const(5)
PASS_ROUGH = const(0)
PASS_FINISH = const(1)
TH_METRIC = const(0)
TH_UNIFIED = const(1)
MAX_LATHE_RPM_HOBBY = 2500.0
MAX_LATHE_RPM_INDUST = 6000.0
