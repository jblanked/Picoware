"""Shared physical limits for keyboard, arrow controls and saved values."""

from math import isfinite
from lathecalc import constants as C

LENGTH_FIELDS = ('val_diam', 'val_len', 'tp_D', 'tp_d', 'tp_L', 'wt_diam',
                 'wt_len', 'sp_diam', 'bc_diam', 'ar_radius', 'dp_diam',
                 'td_diam', 'tr_v1', 'wr_wire', 'th_diam', 'wr_diam')
PITCH_FIELDS = ('th_pitch', 'wr_pitch', 'td_pitch', 'gr_pitch_cut', 'gr_pitch_ls')
EDIT_FIELDS = LENGTH_FIELDS + PITCH_FIELDS + (
    'val_vc', 'sp_vc', 'val_feed', 'sp_feed', 'val_doc', 'cv_val',
    'tr_v2', 'ar_angle', 'dp_angle', 'bc_holes')


def radius_bounds(unit):
    factor = 1.0 if unit == C.UNIT_METRIC else 1.0 / 25.4
    return 0.000001 * factor, 1e6 * factor


def bounds(s, name):
    unit = (s.th_type if name.startswith('th_') else
            s.wr_type if name.startswith('wr_') else
            s.cv_unit if name == 'cv_val' else s.val_unit)
    factor = 1.0 if unit == C.UNIT_METRIC else 1.0 / 25.4
    if name in PITCH_FIELDS:
        # Metric pitch and reciprocal TPI describe the same physical interval.
        return (0.001, 100.0) if unit == C.UNIT_METRIC else (0.254, 25400.0)
    if name in ('val_vc', 'sp_vc'):
        return 0.0, 5000.0 * (1.0 if unit == C.UNIT_METRIC else 1.0 / 0.3048)
    if name in ('val_feed', 'sp_feed'):
        return 0.0, 50.0 * factor
    if name == 'val_doc':
        return 0.0, 100.0 * factor
    if name == 'ar_angle':
        return 0.0, 360.0
    if name == 'dp_angle':
        return 1.0, 179.0
    if name == 'bc_holes':
        return 2, 200
    if name == 'tr_v2' and s.tr_mode >= 3:
        return 0.001, 10000.0  # Geometry validation explains impossible angles.
    if name == 'cv_val':
        return 0.0, 10000.0 * factor
    return 0.000001 * factor, 10000.0 * factor


def clamp(s, name, value):
    low, high = bounds(s, name)
    return max(low, min(high, value))


def valid(value, low, high):
    # Allow only rounding error at a converted boundary, not a wider domain.
    return (type(value) in (int, float) and isfinite(value)
            and low - max(abs(low), 1e-12) * 1e-10 <= value
            <= high + max(abs(high), 1e-12) * 1e-10)
