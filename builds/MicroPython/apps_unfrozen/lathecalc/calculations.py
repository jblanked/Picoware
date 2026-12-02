"""Machining calculations and formatted input/result values."""

from lathecalc.geometry import (
    _calc_taper, _calc_gears, _calc_bolt_circle, _calc_triangle, _calc_arc, _calc_drill_pt, _calc_tap_hole
)
import math
from lathecalc import constants as C, model
from lathecalc.units import KW_PER_HP
from lathecalc.threading import _calc_thread, _calc_wire
from lathecalc.limits import valid, clamp
from lathecalc.materials import MATERIALS

def _suggested_doc(s):
    """Generic starting preset, not a tooling or machine maximum (radial depth)."""
    tool = s.tool_profiles[s.active_tool_idx]
    if s.val_proc in (C.PROC_PART, C.PROC_CHAMFER, C.PROC_DRILL):
        return None
    if s.val_pass == C.PASS_FINISH:
        value = tool["rad_m"]
    elif s.val_type == C.TYPE_INDUST and tool["type"] == C.CUT_CARB:
        return None  # Use the insert manufacturer's cutting data.
    elif s.val_work in (C.WORK_SUPER, C.WORK_TOOL_ST):
        value = 0.5 if tool["type"] == C.CUT_HSS else 0.2
    else:
        value = 1.0 if tool["type"] == C.CUT_HSS else 0.5
    return value if s.val_unit == C.UNIT_METRIC else value / 25.4


def _preset_vc(s, work, grade=None):
    """Sourced m/min starting value; zero explicitly means manual Vc required."""
    if grade is None:
        grade = s.val_grade
    tool_type = s.tool_profiles[s.active_tool_idx]["type"]
    material = MATERIALS[work][grade]
    if material[6] == 5:
        if s.val_proc == C.PROC_DRILL:
            return 70.0 if tool_type == C.CUT_HSS else 100.0
        if s.val_proc == C.PROC_PART:
            return material[4 + tool_type] * (0.5 if tool_type == C.CUT_HSS else 0.6)
    # Turning data do not establish a drilling/parting/chamfering speed.
    if s.val_proc != C.PROC_TURN:
        return 0.0
    # Uddeholm HSS data are fine-turning recommendations, not roughing data.
    if material[6] in (2, 3, 4):
        if tool_type == C.CUT_HSS and s.val_pass == C.PASS_ROUGH:
            return 0.0
        if tool_type == C.CUT_CARB and s.val_pass == C.PASS_FINISH:
            # Lower bounds from the respective Uddeholm fine-turning rows.
            return (160.0, 150.0, 170.0)[material[6] - 2]
    return material[4 + tool_type]


def _apply_safe_defaults():
    s = model.state
    # A new setup must never retain a previous material's Vc silently.
    s.val_vc = _preset_vc(s, s.val_work)
    if s.val_unit == C.UNIT_IMP:
        s.val_vc /= 0.3048
    # Feed is a user input. An alloy name alone cannot determine a valid feed.
    apply_doc_preset(s, s.auto_rec_doc or s.val_doc <= 0)


def apply_doc_preset(s, enabled=True):
    """Apply only the DOC preset, leaving manual speed/feed untouched."""
    suggested = _suggested_doc(s)
    if enabled and suggested is not None:
        s.val_doc = clamp(s, "val_doc", suggested)

def _calc_main(s, _pi):
    _max_rpm = s.max_rpm_hobby if s.val_type == C.TYPE_HOBBY else s.max_rpm_indust
    _active_type = s.tool_profiles[s.active_tool_idx]["type"]
    _nose_radius_m = s.tool_profiles[s.active_tool_idx]["rad_m"]
    s.rpm_result = s.feed_m_result = s.actual_vc = 0.0
    s.time_seconds = s.cutting_kw = s.motor_power_kw = 0.0
    s.ra_result_str = s.pwr_result_str = "N/A"
    s.rec_doc = "SEE TOOL DATA"
    if s.val_diam > 0 and s.val_vc >= 0:
        theoretical_rpm = (
            s.val_vc * 1000.0 / (_pi * s.val_diam)
            if s.val_unit == C.UNIT_METRIC
            else s.val_vc * 12.0 / (_pi * s.val_diam)
        )
        s.rpm_result = theoretical_rpm
        if s.rpm_result > _max_rpm:
            s.rpm_result = _max_rpm
            s.warn_rpm_cap = True
            if _active_type == C.CUT_CARB:
                s.warn_carbide_spd = True
        if (
            _active_type == C.CUT_HSS
            or s.val_proc in (C.PROC_PART, C.PROC_CHAMFER, C.PROC_DRILL)
            or s.val_work in (C.WORK_STAIN, C.WORK_TITAN, C.WORK_SUPER)
        ):
            s.warn_coolant = True
        suggested = _suggested_doc(s)
        s.rec_doc = ("SEE TOOL DATA" if suggested is None else
                     "{:.4g}{}".format(suggested, "mm" if s.val_unit == C.UNIT_METRIC else "in"))
        _feed_limit = s.max_feed_m if s.val_unit == C.UNIT_METRIC else s.max_feed_i
        s.feed_m_result = s.rpm_result * s.val_feed
        if s.feed_m_result > _feed_limit:
            s.warn_high_feed = True
        if s.val_feed > 0 and s.rpm_result > 0 and s.val_len > 0:
            time_mins = s.val_len / (s.val_feed * s.rpm_result)
            s.time_seconds = time_mins * 60.0
            seconds = int(s.time_seconds + 0.5)
            _m, _s = seconds // 60, seconds % 60
            s.time_result = "{}m {}s".format(_m, _s)
        # Sandvik turning formulas: Pc = Vc * ap * fn * kc / 60000 (kW).
        # Use the operating speed after the RPM limit, not the requested Vc.
        diameter_mm = s.val_diam * (1.0 if s.val_unit == C.UNIT_METRIC else 25.4)
        s.actual_vc = _pi * diameter_mm * s.rpm_result / 1000.0  # m/min
        feed_mm = s.val_feed * (1.0 if s.val_unit == C.UNIT_METRIC else 25.4)
        doc_mm = s.val_doc * (1.0 if s.val_unit == C.UNIT_METRIC else 25.4)
        # This model assumes longitudinal turning/boring at constant diameter.
        # Other operations need process-specific force/geometry models.
        if s.val_proc in (C.PROC_TURN, C.PROC_BORE):
            kc = None
            if s.val_work == C.WORK_CUSN12 and s.val_grade == 0 and valid(feed_mm, 0.05, 0.3):
                # i.18 (2024), table 1: kc1.1=600, 1-mc=.65.
                # Assume 90-degree entering angle, hence h=f in mm.
                # Restrict to the source experiment's feed interval.
                kc = 600.0 * feed_mm ** -0.35
            if kc is not None:
                s.cutting_kw = s.actual_vc * doc_mm * feed_mm * kc / 60000.0
            if kc is not None and 0 < s.motor_eff <= 1:
                s.motor_power_kw = s.cutting_kw / s.motor_eff
                limit = s.motor_kw_hobby if s.val_type == C.TYPE_HOBBY else s.motor_kw_indust
                s.warn_power_cap = s.motor_power_kw > limit
                s.pwr_result_str = ("{:.2f} HP".format(s.motor_power_kw / KW_PER_HP)
                                    if s.val_unit == C.UNIT_IMP
                                    else "{:.2f} kW".format(s.motor_power_kw))
            # f^2/(32r) is a small-feed circular-nose approximation, not measured Ra.
            if 0 < feed_mm <= _nose_radius_m:
                ra_um = feed_mm * feed_mm / (32.0 * _nose_radius_m) * 1000.0
                s.warn_poor_finish = ra_um > (6.3 if s.val_pass == C.PASS_ROUGH else 1.6)
                if s.ra_as_ngrade:
                    idx = 0
                    while idx < 11 and ra_um > C.N_GRADES[idx]:
                        idx += 1
                    s.ra_result_str = ">N12" if ra_um > C.N_GRADES[-1] else "N{}".format(idx + 1)
                else:
                    s.ra_result_str = ("{:.1f} uin".format(ra_um / 0.0254)
                                       if s.val_unit == C.UNIT_IMP
                                       else "{:.2f} um".format(ra_um))

    # Pre-format UI strings
    _str_unit = "METRIC" if s.val_unit == C.UNIT_METRIC else "IMPERL"
    _active_tool_name = s.tool_profiles[s.active_tool_idx]["name"][:5]
    _r_val = (
        s.tool_profiles[s.active_tool_idx]["rad_m"]
        if s.val_unit == C.UNIT_METRIC
        else s.tool_profiles[s.active_tool_idx]["rad_i"]
    )
    _r_str = "{:.4g}".format(_r_val)
    _str_tool = "{}]R{}".format("[{}".format(_active_tool_name), _r_str)
    _str_type = "HOBBY" if s.val_type == C.TYPE_HOBBY else "INDUST"
    _str_proc = C.PROC_NAMES[s.val_proc]
    _str_pass = "ROUGH" if s.val_pass == C.PASS_ROUGH else "FINISH"
    _str_work = C.WORK_NAMES[s.val_work]
    _u_d = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    _u_v = "m/m" if s.val_unit == C.UNIT_METRIC else "SFM"
    _u_f = "mm/r" if s.val_unit == C.UNIT_METRIC else "in/r"
    _l_v = "Vc  :" if s.val_unit == C.UNIT_METRIC else "SFM :"
    _diam_label = "D-DIA:" if s.val_proc == C.PROC_DRILL else "DIAM: "

    s.ui_left = [
        "UNIT: [{}]".format(_str_unit),
        "SYS : [{}]".format(_str_type),
        "CATEGORY: [{}]".format(_str_work),
        "MATERIAL: {}".format(MATERIALS[s.val_work][s.val_grade][0]),
        "TOOL: {}".format(_str_tool),
        "PROC: [{}]".format(_str_proc),
        "PASS: [{}]".format(_str_pass),
        "[=] APPLY DOC PRESET",
    ]
    s.ui_right = [
        "{} {:.5g} {}".format(_diam_label, s.val_diam, _u_d),
        "LEN : {:.5g} {}".format(s.val_len, _u_d),
        "{} {:.5g} {}".format(_l_v, s.val_vc, _u_v),
        "FEED: {:.5g} {}".format(s.val_feed, _u_f),
        "DOC : {:.5g} {}".format(s.val_doc, _u_d),
        "[>] TOOLBOX",
        "[?] HELP",
    ]
    s.ui_rpm = str(int(s.rpm_result))
    s.ui_feed_m = str(round(s.feed_m_result, 1 if s.val_unit == C.UNIT_METRIC else 3))
    s.ui_pwr = "EST PWR: {}".format(s.pwr_result_str)
    s.ui_time = "CUT: {}".format(s.time_result)
    s.ui_ra = "EST Ra : {}".format(s.ra_result_str)
    s.ui_max_doc = "DOC REF: {}".format(s.rec_doc)
    s.ui_rpm_warn = "! RPM CAPPED (MAX {})".format(int(_max_rpm))


def _calc_convert(s):
    if s.cv_unit == C.UNIT_METRIC:
        s.cv_mm, s.cv_inch = s.cv_val, s.cv_val / 25.4
    else:
        s.cv_mm, s.cv_inch = s.cv_val * 25.4, s.cv_val
    _whole = int(s.cv_inch)
    _rem = s.cv_inch - _whole
    _num, _den = int(_rem * 64.0 + 0.5), 64
    if _num == 64:
        _whole += 1
        _num = 0
    while _num > 0 and _num % 2 == 0 and _den > 1:
        _num //= 2
        _den //= 2
    if _num == 0:
        s.cv_frac = '{} "'.format(_whole) if _whole > 0 else '0"'
    else:
        s.cv_frac = '{} {}/{}"'.format(
            str(_whole) + " " if _whole > 0 else "", _num, _den
        )
    s.ui_rows = [
        "FROM UNIT    :  {}".format(
            "METRIC (mm)" if s.cv_unit == C.UNIT_METRIC else "IMPERIAL (in)"
        ),
        "CONVERT VALUE:  {}".format(s.cv_val),
        "< RETURN TO TOOLBOX",
    ]
    s.ui_res = "{} mm | {:.4f} in".format(s.cv_mm, s.cv_inch)

def _calc_weight(s, _pi):
    material = MATERIALS[s.wt_matl][s.wt_grade]
    _d = material[3]
    factor = 1.0 if s.val_unit == C.UNIT_METRIC else 25.4
    diameter, length = s.wt_diam * factor, s.wt_len * factor
    mass_kg = _pi * diameter * diameter * length * _d / 4000000.0
    s.wt_result = mass_kg if s.val_unit == C.UNIT_METRIC else mass_kg / 0.45359237
    _u = "mm" if s.val_unit == C.UNIT_METRIC else "in"
    _mat = C.WORK_NAMES[s.wt_matl]
    s.ui_rows = [
        "CATEGORY     :  {}".format(_mat),
        "MATERIAL     :  {}".format(material[0]),
        "DIAMETER     :  {} {}".format(s.wt_diam, _u),
        "LENGTH       :  {} {}".format(s.wt_len, _u),
        "< RETURN TO TOOLBOX",
    ]
    s.ui_res = "EST MASS: {:.3f} {}".format(
        s.wt_result, "kg" if s.val_unit == C.UNIT_METRIC else "lb"
    )

def _calc_speed(s, _pi):
    if s.sp_diam > 0:
        s.sp_rpm = (
            s.sp_vc * 1000.0 / (_pi * s.sp_diam)
            if s.val_unit == C.UNIT_METRIC
            else s.sp_vc * 12.0 / (_pi * s.sp_diam)
        )
    else:
        s.sp_rpm = 0.0
    _u_d, _u_v = ("mm", "m/min") if s.val_unit == C.UNIT_METRIC else ("in", "SFM")
    _v_lbl = "Vc  :    " if s.val_unit == C.UNIT_METRIC else "SFM :    "
    s.ui_rows = [
        "DIAM:    {} {}".format(round(s.sp_diam, 3), _u_d),
        "{}{} {}".format(_v_lbl, round(s.sp_vc, 2), _u_v),
        "FEED: {:.6g} {}/rev".format(s.sp_feed, _u_d),
        "< RETURN TO TOOLBOX",
    ]
    # Sandvik turning formulas: linear feed vf = spindle n * feed/rev fn.
    s.ui_res = "{} RPM | FEED: {:.6g} {}/min | Uncapped theoretical values".format(
        int(s.sp_rpm), s.sp_rpm * s.sp_feed, _u_d)


def _calc_options(s):
    _u = "mm/m" if s.val_unit == C.UNIT_METRIC else "in/m"
    _limit_val = s.max_feed_m if s.val_unit == C.UNIT_METRIC else s.max_feed_i
    _rpm_cap = s.max_rpm_hobby if s.val_type == C.TYPE_HOBBY else s.max_rpm_indust
    _ra_disp = (
        "N-GRADE" if s.ra_as_ngrade else "um" if s.val_unit == C.UNIT_METRIC else "uin"
    )
    _pwr_kw = s.motor_kw_hobby if s.val_type == C.TYPE_HOBBY else s.motor_kw_indust
    _pwr_u = "HP" if s.val_unit == C.UNIT_IMP else "kW"
    _pwr_disp = (
        round(_pwr_kw / KW_PER_HP, 2) if s.val_unit == C.UNIT_IMP else round(_pwr_kw, 2)
    )
    _auto_doc_str = "ON" if s.auto_rec_doc else "OFF"
    s.ui_rows = [
        "MAX FEED:   {} {}".format(round(_limit_val, 3), _u),
        "MAX RPM :   {} RPM".format(int(_rpm_cap)),
        "Ra DISP : < {} >".format(_ra_disp),
        "MTR PWR :   {} {}".format(_pwr_disp, _pwr_u),
        "MTR EFF :   {:g} %".format(round(s.motor_eff * 100, 8)),
        "AUTO DOC: < {} >".format(_auto_doc_str),
        "< RETURN TO TOOLBOX",
    ]

def _calc_tool_mgr(s):
    active_tool = s.tool_profiles[s.active_tool_idx]
    _t_str = "HSS" if active_tool["type"] == C.CUT_HSS else "CARBIDE"
    _r_str = (
        "{} mm".format(round(active_tool["rad_m"], 3))
        if s.val_unit == C.UNIT_METRIC
        else "{} in".format(round(active_tool["rad_i"], 4))
    )
    s.ui_rows = [
        "< RETURN TO TOOLBOX",
        "+ CREATE NEW TOOL",
        "- DELETE CURR TOOL",
        "SELECT: < {} >".format(active_tool["name"]),
        "RENAME: [PRESS CENTER]",
        "TYPE  : < {} >".format(_t_str),
        "RADIUS: < {} >".format(_r_str),
    ]

_INPUTS = {
    C.SCREEN_CALC: ('val_unit', 'val_type', 'val_work', 'val_grade', 'val_proc', 'val_pass', 'val_diam', 'val_len', 'val_vc', 'val_feed', 'val_doc', 'max_feed_m', 'max_feed_i', 'max_rpm_hobby', 'max_rpm_indust', 'ra_as_ngrade', 'auto_rec_doc', 'motor_kw_hobby', 'motor_kw_indust', 'motor_eff', 'active_tool_idx'),
    C.SCREEN_TAPER: ('val_unit', 'tp_D', 'tp_d', 'tp_L'),
    C.SCREEN_THREAD: ('th_type', 'th_diam', 'th_pitch'),
    C.SCREEN_CONVERT: ('cv_unit', 'cv_val'),
    C.SCREEN_WIRE: ('wr_type', 'wr_diam', 'wr_pitch', 'wr_wire'),
    C.SCREEN_WEIGHT: ('val_unit', 'wt_matl', 'wt_grade', 'wt_diam', 'wt_len'),
    C.SCREEN_SPEED: ('val_unit', 'sp_diam', 'sp_vc', 'sp_feed'),
    C.SCREEN_GEARS: ('val_unit', 'gr_gears', 'gr_pitch_cut', 'gr_pitch_ls'),
    C.SCREEN_BOLT_CIRCLE: ('val_unit', 'bc_diam', 'bc_holes'),
    C.SCREEN_TRIANGLE: ('tr_mode', 'tr_v1', 'tr_v2'),
    C.SCREEN_ARC: ('val_unit', 'ar_radius', 'ar_angle'),
    C.SCREEN_DRILL_PT: ('val_unit', 'dp_diam', 'dp_angle'),
    C.SCREEN_TAP_HOLE: ('val_unit', 'td_diam', 'td_pitch'),
    C.SCREEN_OPTIONS: ('val_unit', 'val_type', 'max_feed_m', 'max_feed_i', 'max_rpm_hobby', 'max_rpm_indust', 'ra_as_ngrade', 'motor_kw_hobby', 'motor_kw_indust', 'motor_eff', 'auto_rec_doc'),
    C.SCREEN_TOOL_MGR: ('val_unit', 'active_tool_idx'),
}
_INPUTS[C.SCREEN_GRAPH] = _INPUTS[C.SCREEN_CALC]


def _calculate():
    """Return True only when the current screen's inputs changed."""
    s = model.state
    key = (s.current_screen,) + tuple(getattr(s, name) for name in _INPUTS.get(s.current_screen, ()))
    if s.current_screen in (C.SCREEN_CALC, C.SCREEN_GRAPH, C.SCREEN_TOOL_MGR):
        tool = s.tool_profiles[s.active_tool_idx]
        key += tuple(tool.get(name) for name in ("name", "type", "rad_m", "rad_i"))
    if key == s.calc_key:
        return False
    _pi = math.pi
    s.warn_coolant = s.warn_rpm_cap = s.warn_carbide_spd = s.warn_high_feed = False
    s.warn_poor_finish = s.warn_power_cap = False
    s.time_result = "0m 0s"

    cur = s.current_screen
    if cur == C.SCREEN_CALC or cur == C.SCREEN_GRAPH:
        _calc_main(s, _pi)
    elif cur == C.SCREEN_TAPER:
        _calc_taper(s, _pi)
    elif cur == C.SCREEN_THREAD:
        _calc_thread(s)
    elif cur == C.SCREEN_CONVERT:
        _calc_convert(s)
    elif cur == C.SCREEN_WIRE:
        _calc_wire(s)
    elif cur == C.SCREEN_WEIGHT:
        _calc_weight(s, _pi)
    elif cur == C.SCREEN_SPEED:
        _calc_speed(s, _pi)
    elif cur == C.SCREEN_GEARS:
        _calc_gears(s)
    elif cur == C.SCREEN_BOLT_CIRCLE:
        _calc_bolt_circle(s, _pi)
    elif cur == C.SCREEN_TRIANGLE:
        _calc_triangle(s)
    elif cur == C.SCREEN_ARC:
        _calc_arc(s)
    elif cur == C.SCREEN_DRILL_PT:
        _calc_drill_pt(s)
    elif cur == C.SCREEN_TAP_HOLE:
        _calc_tap_hole(s)
    elif cur == C.SCREEN_OPTIONS:
        _calc_options(s)
    elif cur == C.SCREEN_TOOL_MGR:
        _calc_tool_mgr(s)

    s.calc_key = key
    return True
