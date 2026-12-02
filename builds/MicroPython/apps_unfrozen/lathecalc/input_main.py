"""Input handling for main screens."""

from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER,
)
from lathecalc.limits import clamp
from lathecalc import constants as C
from lathecalc.calculations import _apply_safe_defaults, _suggested_doc
from lathecalc.units import toggle_units
from lathecalc.settings import queue_save
from lathecalc.references import _load_text, open_material
from lathecalc.ui import _draw_ui

def handle_calc(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_main = (s.sel_main + 1) % 15
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_main = (s.sel_main - 1) % 15
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1.0 if _btn == BUTTON_RIGHT else -1.0
        if s.sel_main == C.FIELD_MAIN_HELP:
            s.result_page += int(_dir)
        elif s.sel_main == C.FIELD_UNIT:
            toggle_units(s)
        elif s.sel_main == C.FIELD_CUTTER:
            s.active_tool_idx = (s.active_tool_idx + int(_dir)) % len(
                s.tool_profiles
            )
        elif s.sel_main == C.FIELD_WORK:
            s.val_work = (s.val_work + int(_dir)) % len(C.WORK_NAMES)
            s.val_grade = 0
        elif s.sel_main == C.FIELD_GRADE:
            s.val_grade = (s.val_grade + int(_dir)) % 5
        elif s.sel_main == C.FIELD_TYPE:
            s.val_type = C.TYPE_INDUST if s.val_type == C.TYPE_HOBBY else C.TYPE_HOBBY
        elif s.sel_main == C.FIELD_PROC:
            s.val_proc = (s.val_proc + int(_dir)) % 6
        elif s.sel_main == C.FIELD_PASS:
            s.val_pass = C.PASS_FINISH if s.val_pass == C.PASS_ROUGH else C.PASS_ROUGH
        elif s.sel_main == C.FIELD_DIAM:
            _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
            s.val_diam = clamp(s, 'val_diam', round(s.val_diam + _dir * (1.0 if s.val_unit == C.UNIT_METRIC else 0.1), _rnd))
        elif s.sel_main == C.FIELD_LEN:
            _rnd = 3 if s.val_unit == C.UNIT_METRIC else 4
            s.val_len = clamp(s, 'val_len', round(s.val_len + _dir * (5.0 if s.val_unit == C.UNIT_METRIC else 0.5), _rnd))
        elif s.sel_main == C.FIELD_VC:
            s.val_vc = clamp(s, 'val_vc', round(s.val_vc + _dir * (5.0 if s.val_unit == C.UNIT_METRIC else 10.0), 2))
        elif s.sel_main == C.FIELD_FEED:
            s.val_feed = clamp(s, 'val_feed', s.val_feed + _dir * (0.01 if s.val_unit == C.UNIT_METRIC else 0.001))
            s.val_feed = clamp(s, 'val_feed', round(s.val_feed, 4))
        elif s.sel_main == C.FIELD_DOC:
            s.val_doc = clamp(s, 'val_doc', s.val_doc + _dir * (0.1 if s.val_unit == C.UNIT_METRIC else 0.01))
            s.val_doc = clamp(s, 'val_doc', round(s.val_doc, 3))
        if s.sel_main in (
            C.FIELD_CUTTER,
            C.FIELD_WORK,
            C.FIELD_GRADE,
            C.FIELD_TYPE,
            C.FIELD_PROC,
            C.FIELD_PASS,
        ):
            _apply_safe_defaults()
        queue_save()
        _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_main in (C.FIELD_WORK, C.FIELD_GRADE):
            open_material(s.val_work, s.val_grade, C.SCREEN_CALC)
            _needs_redraw = True
        elif s.sel_main == C.FIELD_MAIN_TOOLBOX:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_main == C.FIELD_MAIN_HELP:
            s.current_screen = C.SCREEN_HELP
            _load_text("HELP")
            _needs_redraw = True
        elif s.sel_main == C.FIELD_APPLY_DOC:
            suggested = _suggested_doc(s)
            if suggested is not None:
                s.val_doc = clamp(s, 'val_doc', suggested)
                queue_save()
                _needs_redraw = True
        elif s.sel_main in (C.FIELD_DIAM, C.FIELD_LEN, C.FIELD_VC, C.FIELD_FEED, C.FIELD_DOC):
            kb = view_manager.keyboard
            kb.reset()
            _u_d = "mm" if s.val_unit == C.UNIT_METRIC else "in"
            _u_v = "m/m" if s.val_unit == C.UNIT_METRIC else "SFM"
            _u_f = "mm/r" if s.val_unit == C.UNIT_METRIC else "in/r"
            if s.sel_main == C.FIELD_DIAM:
                _t_title = (
                    "DRILL DIAMETER" if s.val_proc == C.PROC_DRILL else "DIAMETER"
                )
                kb.title = _t_title + " (" + _u_d + ")"
                kb.response = str(s.val_diam)
            elif s.sel_main == C.FIELD_LEN:
                kb.title = "LENGTH (" + _u_d + ")"
                kb.response = str(s.val_len)
            elif s.sel_main == C.FIELD_VC:
                kb.title = "SPEED (" + _u_v + ")"
                kb.response = str(s.val_vc)
            elif s.sel_main == C.FIELD_FEED:
                kb.title = "FEED (" + _u_f + ")"
                kb.response = str(s.val_feed)
            elif s.sel_main == C.FIELD_DOC:
                kb.title = "DEPTH OF CUT (" + _u_d + ")"
                kb.response = str(s.val_doc)
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)
