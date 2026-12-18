"""Physical unit conversions. Do not round stored values when changing display units."""

from lathecalc import constants as C

MM_PER_INCH = 25.4  # Exact international inch (NIST).
KW_PER_HP = 0.7456998715822702  # Mechanical horsepower, not metric PS.


def sync_tool_radius(tool, unit):
    if unit == C.UNIT_METRIC:
        tool["rad_i"] = tool["rad_m"] / MM_PER_INCH
    else:
        tool["rad_m"] = tool["rad_i"] * MM_PER_INCH


def sync_feed_limit(s):
    if s.val_unit == C.UNIT_METRIC:
        s.max_feed_i = s.max_feed_m / MM_PER_INCH
    else:
        s.max_feed_m = s.max_feed_i * MM_PER_INCH


def toggle_units(s):
    metric = s.val_unit == C.UNIT_METRIC
    factor = 1.0 / MM_PER_INCH if metric else MM_PER_INCH
    for name in ("val_diam", "val_len", "val_doc", "val_feed", "tp_D", "tp_d",
                 "tp_L", "wt_diam", "wt_len", "sp_diam", "bc_diam", "ar_radius",
                 "dp_diam", "td_diam", "tr_v1", "sp_feed"):
        setattr(s, name, getattr(s, name) * factor)
    if s.tr_mode < 3:  # In the other modes v2 is an angle, not a length.
        s.tr_v2 *= factor
    for name in ("val_vc", "sp_vc"):
        setattr(s, name, getattr(s, name) * (1.0 / 0.3048 if metric else 0.3048))
    for name in ("gr_pitch_cut", "gr_pitch_ls", "td_pitch"):
        value = getattr(s, name)
        setattr(s, name, MM_PER_INCH / value if value > 0 else 0.0)
    s.val_unit = C.UNIT_IMP if metric else C.UNIT_METRIC


def toggle_thread_units(s, prefix):
    metric = getattr(s, prefix + "_type") == C.TH_METRIC
    factor = 1.0 / MM_PER_INCH if metric else MM_PER_INCH
    setattr(s, prefix + "_diam", getattr(s, prefix + "_diam") * factor)
    pitch = getattr(s, prefix + "_pitch")
    setattr(s, prefix + "_pitch", MM_PER_INCH / pitch if pitch > 0 else 0.0)
    if prefix == "wr":
        s.wr_wire *= factor
    setattr(s, prefix + "_type", C.TH_UNIFIED if metric else C.TH_METRIC)
