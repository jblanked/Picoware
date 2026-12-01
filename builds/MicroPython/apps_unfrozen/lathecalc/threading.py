"""Basic external 60-degree thread geometry, without fit allowances/tolerances.

Pitch diameter and wire equations:
https://waldengage.com/tools/pitch-diameter-calculator/
Rounded-root depth model (ISO metric external reference):
https://doi.org/10.1038/s41598-026-53095-1
No helix-angle, wire-compression or calibration corrections are applied.
"""

import math
from lathecalc import constants as C


def _pitch(value, kind):
    return value if kind == C.TH_METRIC else (1.0 / value if value > 0 else 0.0)


def _calc_thread(s):
    pitch = _pitch(s.th_pitch, s.th_type)
    height = math.sqrt(3.0) * pitch / 2.0
    # Reference rounded-root external profile, not a universal finished depth.
    depth = 17.0 * height / 24.0
    s.th_minor = s.th_diam - 2.0 * depth
    s.th_infeed = depth / math.cos(29.5 * math.pi / 180.0)
    unit = "mm" if s.th_type == C.TH_METRIC else "in"
    s.ui_rows = [
        "THREAD: < {} >".format("METRIC" if s.th_type == C.TH_METRIC else "UNIFIED"),
        "NOMINAL DIAM :  {:.6g} {}".format(s.th_diam, unit),
        "PITCH/TPI    :  {:.6g}".format(s.th_pitch),
        "< RETURN TO TOOLBOX",
    ]
    if pitch <= 0 or s.th_minor <= 0:
        s.th_minor = s.th_infeed = 0.0
        s.ui_res = "ERROR: Invalid diameter/pitch"
    else:
        s.ui_res = "BASIC PD: {:.4f} {} | REF MINOR: {:.4f} | REF INFEED: {:.4f}".format(
            s.th_diam - 0.75 * height, unit, s.th_minor, s.th_infeed)


def _calc_wire(s):
    pitch = _pitch(s.wr_pitch, s.wr_type)
    height = math.sqrt(3.0) * pitch / 2.0
    pitch_diameter = s.wr_diam - 0.75 * height
    s.wr_best = pitch / math.sqrt(3.0)
    s.wr_result = pitch_diameter + 3.0 * s.wr_wire - height
    unit = "mm" if s.wr_type == C.TH_METRIC else "in"
    s.ui_rows = [
        "THREAD: < {} >".format("METRIC" if s.wr_type == C.TH_METRIC else "UNIFIED"),
        "NOMINAL DIAM :  {:.6g} {}".format(s.wr_diam, unit),
        "PITCH/TPI    :  {:.6g}".format(s.wr_pitch),
        "WIRE SIZE    :  {:.6g} {}".format(s.wr_wire, unit),
        "< RETURN TO TOOLBOX",
    ]
    # With a basic H/8 crest truncation: wire must project above the crest
    # (3W/2 >= 7H/8) while its contact stays below it (3W/4 <= 7H/8).
    if pitch <= 0 or s.wr_diam <= 17.0 * height / 12.0:
        s.wr_result = 0.0
        s.ui_res = "ERROR: Invalid diameter/pitch"
    elif not 7.0 * height / 12.0 <= s.wr_wire <= 7.0 * height / 6.0:
        s.wr_result = 0.0
        s.ui_res = "ERROR: Wire outside flank range | BEST: {:.4f} {}".format(s.wr_best, unit)
    else:
        s.ui_res = "BASIC M: {:.4f} {} | BEST WIRE: {:.4f} {}".format(
            s.wr_result, unit, s.wr_best, unit)
