"""Geometry, hole patterns, tap drills and change-gear calculations."""

import math
from lathecalc import constants as C


def _calc_taper(s, _pi):
    s.tp_angle = 0.0
    valid = s.tp_L > 0 and s.tp_D >= s.tp_d > 0
    if valid:
        _rads = math.atan(abs(s.tp_D - s.tp_d) / (2.0 * s.tp_L))
        s.tp_angle = round(_rads * (180.0 / _pi), 2)
    _u = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    s.ui_rows = [
        "LARGE DIAM (D):  {} {}".format(round(s.tp_D, 3), _u),
        "SMALL DIAM (d):  {} {}".format(round(s.tp_d, 3), _u),
        "TAPER LEN  (L):  {} {}".format(round(s.tp_L, 3), _u),
        "< RETURN TO TOOLBOX",
    ]
    s.ui_res = ("{} DEGREES".format(s.tp_angle) if valid
                else "ERROR: Need D >= d > 0, L > 0")



def parse_gears(text):
    """Keep physical duplicates, reject zero/invalid teeth and bound search size."""
    parts = text.split(",")
    if not 1 <= len(parts) <= 64:
        raise ValueError("Use 1 to 64 gears")
    gears = []
    for part in parts:
        part = part.strip()
        if not part.isdigit() or not 1 <= int(part) <= 10000:
            raise ValueError("Gear teeth must be 1..10000")
        gears.append(int(part))
    return gears


def _gear_result(s, train, ratio):
    metric = s.val_unit == C.UNIT_METRIC
    achieved = s.gr_pitch_ls * ratio if metric else s.gr_pitch_ls / ratio
    # Show lead error, also in imperial mode where the input is reciprocal TPI.
    error_pct = ((achieved / s.gr_pitch_cut if metric else s.gr_pitch_cut / achieved) - 1) * 100.0
    return "{} = {:.7g} {} / lead err {:+.5f}%".format(
        train, achieved, "mm" if metric else "TPI", error_pct)


def _calc_gears(s):
    s.gr_results = []
    metric = s.val_unit == C.UNIT_METRIC
    unit = "mm" if metric else "TPI"
    s.ui_rows = [
        "PITCH TO CUT: {} {}".format(s.gr_pitch_cut, unit),
        "LEADSCREW   : {} {}".format(s.gr_pitch_ls, unit),
        "AVAIL GEARS : {}...".format(s.gr_gears[:20]),
        "< RETURN TO TOOLBOX",
    ]
    try:
        gears = parse_gears(s.gr_gears)
    except ValueError as error:
        s.gr_results = [str(error)]
        return
    if s.gr_pitch_cut <= 0 or s.gr_pitch_ls <= 0:
        s.gr_results = ["Pitches must be > 0"]
        return
    target = s.gr_pitch_cut / s.gr_pitch_ls if metric else s.gr_pitch_ls / s.gr_pitch_cut
    counts = {}
    for gear in gears:
        counts[gear] = counts.get(gear, 0) + 1
    pairs = []
    teeth = sorted(counts)
    for a in teeth:
        for b in teeth:
            if a == b and counts[a] < 2:
                continue
            ratio = a / b
            pairs.append((ratio, a, b))
            if abs(ratio - target) < 0.0001:
                s.gr_results.append(_gear_result(s, "{} / {}".format(a, b), ratio))
                if len(s.gr_results) == 10:
                    return
    pairs.sort()
    # Binary search the complementary ratio instead of scanning every pair.
    # Keep every tooth-pair representation so physically valid solutions survive.
    for ratio, a, b in pairs:
        wanted = target / ratio
        window = 0.0001 / ratio  # Tolerance applies to the complete train ratio.
        low, high = 0, len(pairs)
        while low < high:
            middle = (low + high) // 2
            if pairs[middle][0] < wanted - window:
                low = middle + 1
            else:
                high = middle
        while low < len(pairs) and pairs[low][0] < wanted + window:
            r2, c, d = pairs[low]
            low += 1
            if abs(ratio * r2 - target) >= 0.0001:
                continue
            used = (a, b, c, d)
            if all(used.count(gear) <= counts[gear] for gear in used):
                s.gr_results.append(_gear_result(s, "({}/{}) * ({}/{})".format(a, b, c, d), ratio * r2))
                if len(s.gr_results) == 10:
                    return


def _calc_bolt_circle(s, _pi):
    s.bc_results = []
    if s.bc_holes > 1:
        radius, angle_step = s.bc_diam / 2.0, 360.0 / s.bc_holes
        for i in range(s.bc_holes):
            angle_rad = (i * angle_step) * (_pi / 180.0)
            s.bc_results.append(
                (
                    round(radius * math.sin(angle_rad), 4),
                    round(radius * math.cos(angle_rad), 4),
                )
            )
    s.bc_rows = []
    for j, (rx, ry) in enumerate(s.bc_results):
        s.bc_rows.append("{}: ({}, {})".format(j + 1, rx, ry))
    _u = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    s.ui_rows = [
        "CIRCLE DIAM: {} {}".format(s.bc_diam, _u),
        "NUM HOLES  : {}".format(s.bc_holes),
        "< RETURN TO TOOLBOX",
    ]



def _calc_triangle(s):
    s.tr_A = s.tr_B = s.tr_C = s.tr_ang_a = s.tr_ang_b = 0.0
    s.tr_error = ""
    m, v1, v2 = s.tr_mode, s.tr_v1, s.tr_v2
    rad, deg = math.pi / 180.0, 180.0 / math.pi
    if not (math.isfinite(v1) and math.isfinite(v2)) or v1 <= 0 or v2 <= 0:
        s.tr_error = "ERROR: Need positive finite inputs"
    elif m in (1, 2) and v2 <= v1:
        s.tr_error = "ERROR: C must exceed the other side"
    elif m >= 3 and v2 >= 90:
        s.tr_error = "ERROR: Angle must be between 0 and 90"
    else:
        if m == 0:
            s.tr_A, s.tr_B = v1, v2
            s.tr_C = math.sqrt(v1 * v1 + v2 * v2)
            s.tr_ang_a = math.atan2(v1, v2) * deg
        elif m == 1:
            s.tr_A, s.tr_C = v1, v2
            s.tr_B = math.sqrt((v2 - v1) * (v2 + v1))
            s.tr_ang_a = math.asin(v1 / v2) * deg
        elif m == 2:
            s.tr_B, s.tr_C = v1, v2
            s.tr_A = math.sqrt((v2 - v1) * (v2 + v1))
            s.tr_ang_a = math.acos(v1 / v2) * deg
        elif m == 3:
            s.tr_A, s.tr_ang_a = v1, v2
            s.tr_B, s.tr_C = v1 / math.tan(v2 * rad), v1 / math.sin(v2 * rad)
        elif m == 4:
            s.tr_B, s.tr_ang_a = v1, v2
            s.tr_A, s.tr_C = v1 * math.tan(v2 * rad), v1 / math.cos(v2 * rad)
        elif m == 5:
            s.tr_C, s.tr_ang_a = v1, v2
            s.tr_A, s.tr_B = v1 * math.sin(v2 * rad), v1 * math.cos(v2 * rad)
        s.tr_ang_b = 90.0 - s.tr_ang_a
    _modes = ("A & B", "A & C", "B & C", "A & Ang(a)", "B & Ang(a)", "C & Ang(a)")
    _v1_lbls = ("SIDE A", "SIDE A", "SIDE B", "SIDE A", "SIDE B", "SIDE C")
    _v2_lbls = ("SIDE B", "SIDE C", "SIDE C", "ANGLE a", "ANGLE a", "ANGLE a")
    s.ui_rows = [
        "GIVEN: < {} >".format(_modes[s.tr_mode]),
        "{}: {}".format(_v1_lbls[s.tr_mode], round(s.tr_v1, 4)),
        "{}: {}".format(_v2_lbls[s.tr_mode], round(s.tr_v2, 4)),
        "< RETURN TO TOOLBOX",
    ]



def _calc_arc(s):
    s.ar_arc_len = s.ar_chord = 0.0
    valid = s.ar_radius > 0 and 0 <= s.ar_angle <= 360
    if valid:
        _rad = s.ar_angle * (math.pi / 180.0)
        s.ar_arc_len, s.ar_chord = s.ar_radius * _rad, 2.0 * s.ar_radius * math.sin(
            _rad / 2.0
        )
    _u = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    s.ui_rows = [
        "ARC RADIUS   :  {} {}".format(s.ar_radius, _u),
        "INCL. ANGLE  :  {} DEG".format(s.ar_angle),
        "< RETURN TO TOOLBOX",
    ]
    s.ui_res = ("LEN: {:.3f} | CHORD: {:.3f}".format(s.ar_arc_len, s.ar_chord)
                if valid else "ERROR: Need R > 0, angle 0..360")



def _calc_drill_pt(s):
    valid = s.dp_diam > 0 and 0 < s.dp_angle < 180
    if valid:
        s.dp_result = s.dp_diam / 2.0 / math.tan((s.dp_angle / 2.0) * (math.pi / 180.0))
    else:
        s.dp_result = 0.0
    _u = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    s.ui_rows = [
        "DRILL DIAM   :  {} {}".format(s.dp_diam, _u),
        "POINT ANGLE  :  {} DEG".format(s.dp_angle),
        "< RETURN TO TOOLBOX",
    ]
    s.ui_res = ("TIP DEPTH: {:.3f} {}".format(s.dp_result, _u) if valid
                else "ERROR: Need D > 0, angle 0..180")



def _calc_tap_hole(s):
    pitch = s.td_pitch if s.val_unit == C.UNIT_METRIC else (1.0 / s.td_pitch if s.td_pitch > 0 else 0)
    valid = s.td_diam > pitch > 0
    s.td_result = s.td_diam - pitch if valid else 0.0
    _u = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    s.ui_rows = [
        "THREAD DIAM  :  {} {}".format(s.td_diam, _u),
        "PITCH/TPI    :  {}".format(s.td_pitch),
        "< RETURN TO TOOLBOX",
    ]
    s.ui_res = ("EST DRILL: {:.3f} {}".format(s.td_result, _u) if valid
                else "ERROR: Need diameter > pitch > 0")
