"""Persisted setup fields, validation and shared option limits."""

from math import isfinite
from lathecalc import constants as C, model
from lathecalc.units import sync_tool_radius, sync_feed_limit
from lathecalc.limits import EDIT_FIELDS, bounds, radius_bounds, valid

RPM_MIN, RPM_MAX = 100.0, 50000.0


def feed_bounds(unit):
    factor = 1.0 if unit == C.UNIT_METRIC else 1.0 / 25.4
    return 0.1 * factor, 10000.0 * factor


_ENUMS = {"val_unit": 2, "val_work": len(C.WORK_NAMES), "val_type": 2, "val_proc": 6,
          "val_pass": 2, "th_type": 2, "cv_unit": 2, "wr_type": 2,
          "wt_matl": len(C.WORK_NAMES), "val_grade": 5, "wt_grade": 5, "material_version": 2, "tr_mode": 6}
_NUMBERS = (
    "val_diam", "val_len", "val_vc", "val_feed", "val_doc",
    "max_feed_m", "max_feed_i", "max_rpm_hobby", "max_rpm_indust",
    "motor_kw_hobby", "motor_kw_indust", "motor_eff", "tp_D", "tp_d", "tp_L",
    "th_diam", "th_pitch", "cv_val", "wr_diam", "wr_pitch", "wr_wire",
    "wt_diam", "wt_len", "sp_diam", "sp_vc", "sp_feed", "gr_pitch_cut", "gr_pitch_ls",
    "bc_diam", "tr_v1", "tr_v2", "ar_radius", "ar_angle", "dp_diam",
    "dp_angle", "td_diam", "td_pitch",
)
FIELDS = tuple(_ENUMS) + _NUMBERS + (
    "ra_as_ngrade", "auto_rec_doc", "gr_gears", "bc_holes",
    "tool_profiles", "active_tool_idx",
)


def _number(value, low=0.0, high=1e9):
    if type(value) not in (int, float) or not isfinite(value) or not low <= value <= high:
        raise ValueError("Invalid setting number")
    return value


def _index(value, count):
    _number(value, 0, count - 1)
    if int(value) != value:
        raise ValueError("Invalid setting index")
    return int(value)


def decode(loaded):
    """Validate into a fresh state; never mutate live state on a failed load.

    Unknown keys (including transient UI state) are ignored. Old independent
    radii/feed limits use the saved active unit as their authoritative value.
    The unused legacy tool angle is intentionally not imported.
    """
    if not isinstance(loaded, dict):
        raise ValueError("Settings must be an object")
    s = model.AppState()
    if "material_version" not in loaded:
        # Old stock-weight ordering differs from main material categories.
        loaded = dict(loaded)
        if "wt_matl" in loaded:
            old = _index(loaded["wt_matl"], 9)
            loaded["wt_matl"] = (2, 0, 1, 3, 4, 6, 7, 5, 11)[old]
        loaded["val_grade"] = loaded["wt_grade"] = 0
        loaded["material_version"] = 1
    elif loaded["material_version"] != 1:
        raise ValueError("Unsupported material library")
    for key, count in _ENUMS.items():
        if key in loaded:
            setattr(s, key, _index(loaded[key], count))
    for key in _NUMBERS:
        if key in loaded:
            setattr(s, key, _number(loaded[key]))
    for key in ("ra_as_ngrade", "auto_rec_doc"):
        if key in loaded:
            if type(loaded[key]) is not bool:
                raise ValueError("Invalid setting boolean")
            setattr(s, key, loaded[key])
    if "bc_holes" in loaded:
        s.bc_holes = _index(loaded["bc_holes"], 201)
        if s.bc_holes < 2:
            raise ValueError("Invalid hole count")
    if "gr_gears" in loaded:
        from lathecalc.geometry import parse_gears
        if not isinstance(loaded["gr_gears"], str):
            raise ValueError("Invalid gear list")
        parse_gears(loaded["gr_gears"])
        s.gr_gears = loaded["gr_gears"]
    profiles = loaded.get("tool_profiles")
    if profiles is None and "val_cutter" in loaded:
        profiles = [{"name": "Legacy Tool", "type": loaded["val_cutter"],
                     "rad_m": loaded.get("nose_radius_m", 0.4),
                     "rad_i": loaded.get("nose_radius_i", 0.4 / 25.4)}]
    if profiles is not None:
        if not isinstance(profiles, list) or not profiles:
            raise ValueError("No valid tools")
        s.tool_profiles = []
        for item in profiles:
            if not isinstance(item, dict) or not isinstance(item.get("name"), str) or not item["name"].strip():
                raise ValueError("Invalid tool")
            tool = {"name": item["name"][:12], "type": _index(item.get("type"), 2)}
            primary = "rad_m" if s.val_unit == C.UNIT_METRIC else "rad_i"
            other = "rad_i" if primary == "rad_m" else "rad_m"
            if primary in item:
                tool[primary] = _number(item[primary])
            else:
                value = _number(item.get(other))
                tool[primary] = value * (25.4 if primary == "rad_m" else 1.0 / 25.4)
            if not valid(tool[primary], *radius_bounds(s.val_unit)):
                raise ValueError("Invalid tool radius")
            sync_tool_radius(tool, s.val_unit)
            s.tool_profiles.append(tool)
    elif "tool_profiles" in loaded:
        raise ValueError("Invalid tools")
    s.active_tool_idx = _index(loaded.get("active_tool_idx", 0), len(s.tool_profiles))
    # Validate the authoritative feed limit; reconstruct the other unit.
    limit = s.max_feed_m if s.val_unit == C.UNIT_METRIC else s.max_feed_i
    lo, hi = feed_bounds(s.val_unit)
    _number(limit, lo, hi)
    sync_feed_limit(s)
    for key in ("max_rpm_hobby", "max_rpm_indust"):
        _number(getattr(s, key), RPM_MIN, RPM_MAX)
    for key in ("motor_kw_hobby", "motor_kw_indust"):
        _number(getattr(s, key), 0.01, 1000.0)
    _number(s.motor_eff, 0.1, 1.0)
    for key in EDIT_FIELDS:
        if not valid(getattr(s, key), *bounds(s, key)):
            raise ValueError("Invalid setting: " + key)
    return s
