"""Input handling for geometry screens."""

from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER,
)
from lathecalc.limits import clamp
from lathecalc import constants as C
from lathecalc.settings import queue_save
from lathecalc.ui import _draw_ui

def handle_gears(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_gr = (s.sel_gr + 1) % 4
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_gr = (s.sel_gr - 1) % 4
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _step = 0.05 if s.val_unit == C.UNIT_METRIC else 1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_gr == C.GR_PITCH_CUT:
            s.gr_pitch_cut = clamp(s, 'gr_pitch_cut', round(s.gr_pitch_cut + _dir * _step, _rnd))
        elif s.sel_gr == C.GR_PITCH_LS:
            s.gr_pitch_ls = clamp(s, 'gr_pitch_ls', round(s.gr_pitch_ls + _dir * _step, _rnd))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_gr == C.GR_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        else:
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_gr == C.GR_PITCH_CUT:
                kb.title = "PITCH TO CUT"
                kb.response = str(s.gr_pitch_cut)
            elif s.sel_gr == C.GR_PITCH_LS:
                kb.title = "LEADSCREW PITCH"
                kb.response = str(s.gr_pitch_ls)
            elif s.sel_gr == C.GR_GEARS:
                kb.title = "AVAILABLE GEARS (CSV)"
                kb.response = s.gr_gears
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_bolt_circle(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_bc = (s.sel_bc + 1) % 3
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_bc = (s.sel_bc - 1) % 3
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_bc == C.BC_DIAM:
            s.bc_diam = clamp(s, 'bc_diam', round(s.bc_diam + _dir * (1.0 if s.val_unit == C.UNIT_METRIC else 0.1), _rnd))
        elif s.sel_bc == C.BC_HOLES:
            s.bc_holes = clamp(s, 'bc_holes', s.bc_holes + int(_dir))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_bc == C.BC_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_bc in (C.BC_DIAM, C.BC_HOLES):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_bc == C.BC_DIAM:
                kb.title = "CIRCLE DIAMETER"
                kb.response = str(s.bc_diam)
            else:
                kb.title = "NUMBER OF HOLES"
                kb.response = str(s.bc_holes)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_triangle(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_tr = (s.sel_tr + 1) % 4
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_tr = (s.sel_tr - 1) % 4
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        if s.sel_tr == C.TR_MODE:
            s.tr_mode = int((s.tr_mode + _dir) % 6)
            s.tr_v2 = clamp(s, "tr_v2", s.tr_v2)
        elif s.sel_tr == C.TR_V1:
            s.tr_v1 = clamp(s, 'tr_v1', s.tr_v1 + _dir * 1.0)
        elif s.sel_tr == C.TR_V2:
            s.tr_v2 = clamp(s, 'tr_v2', s.tr_v2 + _dir * 1.0)
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_tr == C.TR_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_tr in (C.TR_V1, C.TR_V2):
            kb = view_manager.keyboard
            kb.reset()
            _v1_lbls = ["SIDE A", "SIDE A", "SIDE B", "SIDE A", "SIDE B", "SIDE C"]
            _v2_lbls = [
                "SIDE B",
                "SIDE C",
                "SIDE C",
                "ANGLE a",
                "ANGLE a",
                "ANGLE a",
            ]
            if s.sel_tr == C.TR_V1:
                kb.title = _v1_lbls[s.tr_mode]
                kb.response = str(s.tr_v1)
            else:
                kb.title = _v2_lbls[s.tr_mode]
                kb.response = str(s.tr_v2)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_arc(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_ar = (s.sel_ar + 1) % 3
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_ar = (s.sel_ar - 1) % 3
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_ar == C.AR_RADIUS:
            s.ar_radius = clamp(s, 'ar_radius', round(s.ar_radius + _dir * 1.0, _rnd))
        elif s.sel_ar == C.AR_ANGLE:
            s.ar_angle = clamp(s, 'ar_angle', round(s.ar_angle + _dir * 1.0, 3))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_ar == C.AR_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_ar in (C.AR_RADIUS, C.AR_ANGLE):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_ar == C.AR_RADIUS:
                kb.title = "RADIUS"
                kb.response = str(s.ar_radius)
            else:
                kb.title = "ANGLE (DEG)"
                kb.response = str(s.ar_angle)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_drill_pt(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_dp = (s.sel_dp + 1) % 3
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_dp = (s.sel_dp - 1) % 3
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_dp == C.DP_DIAM:
            s.dp_diam = clamp(s, 'dp_diam', round(s.dp_diam + _dir * (1.0 if s.val_unit == C.UNIT_METRIC else 0.1), _rnd))
        elif s.sel_dp == C.DP_ANGLE:
            if s.dp_angle == 118.0 and _dir > 0:
                s.dp_angle = clamp(s, 'dp_angle', 135.0)
            elif s.dp_angle == 135.0 and _dir < 0:
                s.dp_angle = clamp(s, 'dp_angle', 118.0)
            else:
                s.dp_angle = clamp(s, 'dp_angle', round(s.dp_angle + _dir * 1.0, 1))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_dp == C.DP_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_dp in (C.DP_DIAM, C.DP_ANGLE):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_dp == C.DP_DIAM:
                kb.title = "DRILL DIAMETER"
                kb.response = str(s.dp_diam)
            else:
                kb.title = "POINT ANGLE (DEG)"
                kb.response = str(s.dp_angle)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_tap_hole(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_td = (s.sel_td + 1) % 3
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_td = (s.sel_td - 1) % 3
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_td == C.TD_DIAM:
            s.td_diam = clamp(s, 'td_diam', round(s.td_diam + _dir * (1.0 if s.val_unit == C.UNIT_METRIC else 0.1), _rnd))
        elif s.sel_td == C.TD_PITCH:
            s.td_pitch = clamp(s, 'td_pitch', round(s.td_pitch + _dir * (0.1 if s.val_unit == C.UNIT_METRIC else 1.0), _rnd))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_td == C.TD_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_td in (C.TD_DIAM, C.TD_PITCH):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_td == C.TD_DIAM:
                kb.title = "MAJOR DIAMETER"
                kb.response = str(s.td_diam)
            else:
                kb.title = "PITCH / TPI"
                kb.response = str(s.td_pitch)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)
