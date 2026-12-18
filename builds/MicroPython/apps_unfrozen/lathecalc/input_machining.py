"""Input handling for machining screens."""

from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER,
)
from lathecalc.limits import clamp
from lathecalc.references import open_material
from lathecalc import constants as C
from lathecalc.settings import queue_save
from lathecalc.units import toggle_thread_units
from lathecalc.ui import _draw_ui

def handle_taper(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_tp = (s.sel_tp + 1) % 4
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_tp = (s.sel_tp - 1) % 4
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _st = 1.0 if s.val_unit == C.UNIT_METRIC else 0.1
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_tp == C.TP_D:
            s.tp_D = clamp(s, 'tp_D', round(s.tp_D + _dir * _st, _rnd))
        elif s.sel_tp == C.TP_d:
            s.tp_d = clamp(s, 'tp_d', round(s.tp_d + _dir * _st, _rnd))
        elif s.sel_tp == C.TP_L:
            s.tp_L = clamp(s, 'tp_L', round(s.tp_L + _dir * _st, _rnd))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_tp == C.TP_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        else:
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_tp == C.TP_D:
                kb.title = "LARGE DIAMETER"
                kb.response = str(s.tp_D)
            elif s.sel_tp == C.TP_d:
                kb.title = "SMALL DIAMETER"
                kb.response = str(s.tp_d)
            elif s.sel_tp == C.TP_L:
                kb.title = "TAPER LENGTH"
                kb.response = str(s.tp_L)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_thread(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_th = (s.sel_th + 1) % 4
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_th = (s.sel_th - 1) % 4
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.th_type == C.TH_METRIC else 4
        if s.sel_th == C.TH_TYPE:
            toggle_thread_units(s, "th")
        elif s.sel_th == C.TH_DIAM:
            s.th_diam = clamp(s, 'th_diam', round(s.th_diam + _dir * (1.0 if s.th_type == C.TH_METRIC else 0.01), _rnd))
        elif s.sel_th == C.TH_PITCH:
            s.th_pitch = clamp(s, 'th_pitch', round(s.th_pitch + _dir * (0.05 if s.th_type == C.TH_METRIC else 1.0), _rnd))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_th == C.TH_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_th in (C.TH_DIAM, C.TH_PITCH):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_th == C.TH_DIAM:
                kb.title = "MAJOR DIAMETER"
                kb.response = str(s.th_diam)
            elif s.sel_th == C.TH_PITCH:
                kb.title = "PITCH / TPI"
                kb.response = str(s.th_pitch)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_convert(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_cv = (s.sel_cv + 1) % 3
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_cv = (s.sel_cv - 1) % 3
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        if s.sel_cv == C.CV_UNIT:
            s.cv_val *= 1.0 / 25.4 if s.cv_unit == C.UNIT_METRIC else 25.4
            s.cv_unit = C.UNIT_IMP if s.cv_unit == C.UNIT_METRIC else C.UNIT_METRIC
        elif s.sel_cv == C.CV_VAL:
            _step = 1.0 if s.cv_unit == C.UNIT_METRIC else 0.1
            _rnd = 3 if s.cv_unit == C.UNIT_METRIC else 4
            s.cv_val = clamp(s, 'cv_val', round(s.cv_val + (1.0 if _btn == BUTTON_RIGHT else -1.0) * _step, _rnd))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_cv == C.CV_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_cv == C.CV_VAL:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = "CONVERT VALUE"
            kb.response = str(s.cv_val)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_wire(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_wr = (s.sel_wr + 1) % 5
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_wr = (s.sel_wr - 1) % 5
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.wr_type == C.TH_METRIC else 4
        if s.sel_wr == C.WR_TYPE:
            toggle_thread_units(s, "wr")
        elif s.sel_wr == C.WR_DIAM:
            s.wr_diam = clamp(s, 'wr_diam', round(s.wr_diam + _dir * (1.0 if s.wr_type == C.TH_METRIC else 0.01), _rnd))
        elif s.sel_wr == C.WR_PITCH:
            s.wr_pitch = clamp(s, 'wr_pitch', round(s.wr_pitch + _dir * (0.05 if s.wr_type == C.TH_METRIC else 1.0), _rnd))
        elif s.sel_wr == C.WR_WIRE:
            s.wr_wire = clamp(s, 'wr_wire', round(s.wr_wire + _dir * (0.1 if s.wr_type == C.TH_METRIC else 0.005), _rnd + 1))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_wr == C.WR_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_wr in (C.WR_DIAM, C.WR_PITCH, C.WR_WIRE):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_wr == C.WR_DIAM:
                kb.title = "MAJOR DIAMETER"
                kb.response = str(s.wr_diam)
            elif s.sel_wr == C.WR_PITCH:
                kb.title = "PITCH / TPI"
                kb.response = str(s.wr_pitch)
            elif s.sel_wr == C.WR_WIRE:
                kb.title = "WIRE DIAMETER"
                kb.response = str(s.wr_wire)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_weight(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_wt = (s.sel_wt + 1) % 5
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_wt = (s.sel_wt - 1) % 5
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_wt == C.WT_MATL:
            s.wt_matl = int((s.wt_matl + _dir) % len(C.WORK_NAMES))
            s.wt_grade = 0
        elif s.sel_wt == C.WT_GRADE:
            s.wt_grade = (s.wt_grade + int(_dir)) % 5
        elif s.sel_wt == C.WT_DIAM:
            s.wt_diam = clamp(s, 'wt_diam', round(s.wt_diam + _dir * (1.0 if s.val_unit == C.UNIT_METRIC else 0.1), _rnd))
        elif s.sel_wt == C.WT_LEN:
            s.wt_len = clamp(s, 'wt_len', round(s.wt_len + _dir * (5.0 if s.val_unit == C.UNIT_METRIC else 0.5), _rnd))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_wt in (C.WT_MATL, C.WT_GRADE):
            open_material(s.wt_matl, s.wt_grade, C.SCREEN_WEIGHT)
            _needs_redraw = True
        elif s.sel_wt == C.WT_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_wt in (C.WT_DIAM, C.WT_LEN):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_wt == C.WT_DIAM:
                kb.title = "STOCK DIAMETER"
                kb.response = str(s.wt_diam)
            elif s.sel_wt == C.WT_LEN:
                kb.title = "STOCK LENGTH"
                kb.response = str(s.wt_len)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_speed(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_sp = (s.sel_sp + 1) % 4
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_sp = (s.sel_sp - 1) % 4
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
        if s.sel_sp == C.SP_DIAM:
            s.sp_diam = clamp(s, 'sp_diam', round(s.sp_diam + _dir * (1.0 if s.val_unit == C.UNIT_METRIC else 0.1), _rnd))
        elif s.sel_sp == C.SP_VC:
            s.sp_vc = clamp(s, 'sp_vc', round(s.sp_vc + _dir * (5.0 if s.val_unit == C.UNIT_METRIC else 10.0), 2))
        elif s.sel_sp == C.SP_FEED:
            s.sp_feed = clamp(s, 'sp_feed', round(s.sp_feed + _dir * (0.01 if s.val_unit == C.UNIT_METRIC else 0.001), 6))
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_sp == C.SP_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_sp in (C.SP_DIAM, C.SP_VC, C.SP_FEED):
            kb = view_manager.keyboard
            kb.reset()
            if s.sel_sp == C.SP_DIAM:
                kb.title = "DIAMETER"
                kb.response = str(s.sp_diam)
            elif s.sel_sp == C.SP_VC:
                kb.title = "CUTTING SPEED"
                kb.response = str(s.sp_vc)
            elif s.sel_sp == C.SP_FEED:
                kb.title = "FEED (mm/rev)" if s.val_unit == C.UNIT_METRIC else "FEED (in/rev)"
                kb.response = str(s.sp_feed)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)
