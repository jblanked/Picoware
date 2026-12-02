"""Keyboard completion, Back handling and screen input dispatch."""

import gc
from lathecalc.limits import clamp, radius_bounds
from lathecalc import constants as C, model, settings
from math import isfinite
from lathecalc.units import sync_tool_radius, sync_feed_limit, KW_PER_HP
from lathecalc.settings import save_settings, queue_save
from lathecalc.settings_schema import feed_bounds, RPM_MIN, RPM_MAX
from lathecalc.calculations import _apply_safe_defaults, apply_doc_preset
from lathecalc.geometry import parse_gears
from lathecalc.ui import _draw_ui, _reference_lines, _reference_count, _FORMS, _results
from lathecalc.input_main import handle_calc
from lathecalc.input_setup import handle_toolbox, handle_options, handle_tool_mgr
from lathecalc.input_geometry import handle_gears, handle_bolt_circle, handle_triangle, handle_arc, handle_drill_pt, handle_tap_hole
from lathecalc.input_machining import handle_taper, handle_thread, handle_convert, handle_wire, handle_weight, handle_speed

_HANDLERS = {
    C.SCREEN_CALC: handle_calc,
    C.SCREEN_TOOLBOX: handle_toolbox,
    C.SCREEN_OPTIONS: handle_options,
    C.SCREEN_TOOL_MGR: handle_tool_mgr,
    C.SCREEN_GEARS: handle_gears,
    C.SCREEN_BOLT_CIRCLE: handle_bolt_circle,
    C.SCREEN_TRIANGLE: handle_triangle,
    C.SCREEN_ARC: handle_arc,
    C.SCREEN_DRILL_PT: handle_drill_pt,
    C.SCREEN_TAP_HOLE: handle_tap_hole,
    C.SCREEN_TAPER: handle_taper,
    C.SCREEN_THREAD: handle_thread,
    C.SCREEN_CONVERT: handle_convert,
    C.SCREEN_WIRE: handle_wire,
    C.SCREEN_WEIGHT: handle_weight,
    C.SCREEN_SPEED: handle_speed,
}


def run(view_manager):
    s = model.state
    from picoware.system.buttons import (
        BUTTON_BACK,
        BUTTON_UP,
        BUTTON_DOWN,
        BUTTON_LEFT,
        BUTTON_RIGHT,
        BUTTON_CENTER,
    )

    _btn = view_manager.button
    if _btn != -1 and s.input_error:
        s.input_error = ""
        s.main_frame = None
    _needs_redraw = False
    if settings.dirty_save and _btn == -1 and settings.save_ready():
        previous_error = settings.save_error
        save_settings(view_manager)
        if settings.save_error != previous_error:
            s.main_frame = None
            _draw_ui(view_manager)
    if s.current_screen in (
        C.SCREEN_MATERIAL,
        C.SCREEN_CHART,
        C.SCREEN_TAP,
        C.SCREEN_DRILL,
        C.SCREEN_CENTER,
        C.SCREEN_MORSE,
        C.SCREEN_CLEAR,
        C.SCREEN_SURFACE,
        C.SCREEN_FITS,
        C.SCREEN_HELP,
        C.SCREEN_KNURL,
        C.SCREEN_HARDNESS,
    ):
        if _btn == BUTTON_BACK:
            s.current_screen = (
                s.material_return if s.current_screen == C.SCREEN_MATERIAL else
                C.SCREEN_TOOLBOX if s.current_screen != C.SCREEN_HELP else C.SCREEN_CALC
            )
            s.text_lines = []
            gc.collect()
            _draw_ui(view_manager)
        elif _btn == BUTTON_UP:
            s.scroll_pos = (s.scroll_pos - 1) % max(1, len(_reference_lines(view_manager)) - _reference_count(view_manager) + 1)
            _needs_redraw = True
        elif _btn == BUTTON_DOWN:
            s.scroll_pos = (s.scroll_pos + 1) % max(1, len(_reference_lines(view_manager)) - _reference_count(view_manager) + 1)
            _needs_redraw = True
        if _needs_redraw:
            _draw_ui(view_manager)
        return
    if s.is_typing:
        s.main_frame = None
        kb = view_manager.keyboard
        if not kb.is_finished:
            if kb.run(True, s.kb_force) is False:
                s.is_typing = False
                s.kb_force = False
                kb.reset()
                view_manager.input_manager.reset()
                _draw_ui(view_manager)
            s.kb_force = False
        else:
            try:
                if s.current_screen == C.SCREEN_TOOL_MGR and s.sel_tm in (
                    C.TM_RENAME,
                    C.TM_NEW,
                ):
                    _str_val = kb.response.strip()
                    if not _str_val:
                        raise ValueError("Enter a tool name")
                    if _str_val:
                        if s.sel_tm == C.TM_RENAME:
                            s.tool_profiles[s.active_tool_idx]["name"] = _str_val[:12]
                        else:
                            s.tool_profiles.append(
                                {
                                    "name": _str_val[:12],
                                    "type": C.CUT_HSS,
                                    "rad_m": 0.4,
                                    "rad_i": 0.4 / 25.4,
                                }
                            )
                            s.active_tool_idx = len(s.tool_profiles) - 1
                            _apply_safe_defaults()
                elif s.current_screen == C.SCREEN_GEARS and s.sel_gr == C.GR_GEARS:
                    s.gr_gears = ",".join(str(g) for g in parse_gears(kb.response))
                else:
                    new_val = float(kb.response)
                    if not isfinite(new_val):
                        raise ValueError("Enter a finite number")
                    if s.current_screen == C.SCREEN_CALC:
                        if s.sel_main == C.FIELD_DIAM:
                            s.val_diam = clamp(s, 'val_diam', new_val)
                        elif s.sel_main == C.FIELD_LEN:
                            s.val_len = clamp(s, 'val_len', new_val)
                        elif s.sel_main == C.FIELD_VC:
                            s.val_vc = clamp(s, 'val_vc', new_val)
                        elif s.sel_main == C.FIELD_FEED:
                            s.val_feed = clamp(s, 'val_feed', new_val)
                        elif s.sel_main == C.FIELD_DOC:
                            s.val_doc = clamp(s, 'val_doc', new_val)
                    elif s.current_screen == C.SCREEN_TAPER:
                        if s.sel_tp == C.TP_D:
                            s.tp_D = clamp(s, 'tp_D', new_val)
                        elif s.sel_tp == C.TP_d:
                            s.tp_d = clamp(s, 'tp_d', new_val)
                        elif s.sel_tp == C.TP_L:
                            s.tp_L = clamp(s, 'tp_L', new_val)
                    elif s.current_screen == C.SCREEN_THREAD:
                        if s.sel_th == C.TH_DIAM:
                            s.th_diam = clamp(s, 'th_diam', new_val)
                        elif s.sel_th == C.TH_PITCH:
                            s.th_pitch = clamp(s, 'th_pitch', new_val)
                    elif s.current_screen == C.SCREEN_CONVERT:
                        if s.sel_cv == C.CV_VAL:
                            s.cv_val = clamp(s, 'cv_val', new_val)
                    elif s.current_screen == C.SCREEN_WIRE:
                        if s.sel_wr == C.WR_DIAM:
                            s.wr_diam = clamp(s, 'wr_diam', new_val)
                        elif s.sel_wr == C.WR_PITCH:
                            s.wr_pitch = clamp(s, 'wr_pitch', new_val)
                        elif s.sel_wr == C.WR_WIRE:
                            s.wr_wire = clamp(s, 'wr_wire', new_val)
                    elif s.current_screen == C.SCREEN_WEIGHT:
                        if s.sel_wt == C.WT_DIAM:
                            s.wt_diam = clamp(s, 'wt_diam', new_val)
                        elif s.sel_wt == C.WT_LEN:
                            s.wt_len = clamp(s, 'wt_len', new_val)
                    elif s.current_screen == C.SCREEN_SPEED:
                        if s.sel_sp == C.SP_DIAM:
                            s.sp_diam = clamp(s, 'sp_diam', new_val)
                        elif s.sel_sp == C.SP_VC:
                            s.sp_vc = clamp(s, 'sp_vc', new_val)
                        elif s.sel_sp == C.SP_FEED:
                            s.sp_feed = clamp(s, 'sp_feed', new_val)
                    elif s.current_screen == C.SCREEN_BOLT_CIRCLE:
                        if s.sel_bc == C.BC_DIAM:
                            s.bc_diam = clamp(s, 'bc_diam', new_val)
                        elif s.sel_bc == C.BC_HOLES:
                            s.bc_holes = clamp(s, 'bc_holes', int(new_val))
                    elif s.current_screen == C.SCREEN_GEARS:
                        if s.sel_gr == C.GR_PITCH_CUT:
                            s.gr_pitch_cut = clamp(s, 'gr_pitch_cut', new_val)
                        elif s.sel_gr == C.GR_PITCH_LS:
                            s.gr_pitch_ls = clamp(s, 'gr_pitch_ls', new_val)
                        elif s.sel_gr == C.GR_GEARS:
                            s.gr_gears = kb.response.strip()
                    elif s.current_screen == C.SCREEN_TRIANGLE:
                        if s.sel_tr == C.TR_V1:
                            s.tr_v1 = clamp(s, 'tr_v1', new_val)
                        elif s.sel_tr == C.TR_V2:
                            s.tr_v2 = clamp(s, 'tr_v2', new_val)
                    elif s.current_screen == C.SCREEN_ARC:
                        if s.sel_ar == C.AR_RADIUS:
                            s.ar_radius = clamp(s, 'ar_radius', new_val)
                        elif s.sel_ar == C.AR_ANGLE:
                            s.ar_angle = clamp(s, 'ar_angle', new_val)
                    elif s.current_screen == C.SCREEN_DRILL_PT:
                        if s.sel_dp == C.DP_DIAM:
                            s.dp_diam = clamp(s, 'dp_diam', new_val)
                        elif s.sel_dp == C.DP_ANGLE:
                            s.dp_angle = clamp(s, 'dp_angle', new_val)
                    elif s.current_screen == C.SCREEN_TAP_HOLE:
                        if s.sel_td == C.TD_DIAM:
                            s.td_diam = clamp(s, 'td_diam', new_val)
                        elif s.sel_td == C.TD_PITCH:
                            s.td_pitch = clamp(s, 'td_pitch', new_val)
                    elif s.current_screen == C.SCREEN_OPTIONS:
                        if s.sel_opt == C.OPT_FEED_CAP:
                            low, high = feed_bounds(s.val_unit)
                            if s.val_unit == C.UNIT_METRIC:
                                s.max_feed_m = max(low, min(high, new_val))
                            else:
                                s.max_feed_i = max(low, min(high, new_val))
                            sync_feed_limit(s)
                        elif s.sel_opt == C.OPT_RPM_CAP:
                            if s.val_type == C.TYPE_HOBBY:
                                s.max_rpm_hobby = max(RPM_MIN, min(RPM_MAX, new_val))
                            else:
                                s.max_rpm_indust = max(RPM_MIN, min(RPM_MAX, new_val))
                        elif s.sel_opt == C.OPT_MOTOR_PWR:
                            old_kw = (s.motor_kw_hobby if s.val_type == C.TYPE_HOBBY
                                      else s.motor_kw_indust)
                            displayed = old_kw / KW_PER_HP if s.val_unit == C.UNIT_IMP else old_kw
                            _new_kw = (
                                new_val * KW_PER_HP if s.val_unit == C.UNIT_IMP else new_val
                            )
                            if kb.response.strip() == str(displayed):
                                _new_kw = old_kw  # Accepting an unchanged field is exact.
                            if s.val_type == C.TYPE_HOBBY:
                                s.motor_kw_hobby = max(0.01, min(1000.0, _new_kw))
                            else:
                                s.motor_kw_indust = max(0.01, min(1000.0, _new_kw))
                        elif s.sel_opt == C.OPT_MOTOR_EFF:
                            s.motor_eff = max(0.1, min(1.0, new_val / 100.0))
                    elif s.current_screen == C.SCREEN_TOOL_MGR:
                        if s.sel_tm == C.TM_RAD:
                            low, high = radius_bounds(s.val_unit)
                            if s.val_unit == C.UNIT_METRIC:
                                s.tool_profiles[s.active_tool_idx]["rad_m"] = max(
                                    low, min(high, new_val)
                                )
                            else:
                                s.tool_profiles[s.active_tool_idx]["rad_i"] = max(
                                    low, min(high, new_val)
                                )
                            sync_tool_radius(s.tool_profiles[s.active_tool_idx], s.val_unit)
                            apply_doc_preset(s, s.auto_rec_doc)
                queue_save()
                s.input_error = ""
            except (ValueError, OverflowError) as error:
                s.input_error = (str(error) if s.current_screen == C.SCREEN_GEARS
                                 else "Invalid input; check value")
            s.is_typing = False
            s.kb_force = False
            kb.reset()
            _draw_ui(view_manager)
        return
    if _btn == BUTTON_BACK:
        if s.current_screen == C.SCREEN_CALC:
            view_manager.back()
        else:
            s.current_screen = (
                C.SCREEN_TOOLBOX
                if s.current_screen
                in (
                    C.SCREEN_TAPER,
                    C.SCREEN_THREAD,
                    C.SCREEN_CONVERT,
                    C.SCREEN_OPTIONS,
                    C.SCREEN_TOOL_MGR,
                    C.SCREEN_WIRE,
                    C.SCREEN_WEIGHT,
                    C.SCREEN_SPEED,
                    C.SCREEN_GEARS,
                    C.SCREEN_BOLT_CIRCLE,
                    C.SCREEN_TRIANGLE,
                    C.SCREEN_ARC,
                    C.SCREEN_DRILL_PT,
                    C.SCREEN_GRAPH,
                    C.SCREEN_TAP_HOLE,
                )
                else C.SCREEN_CALC
            )
            _draw_ui(view_manager)
        return
    spec = _FORMS.get(s.current_screen)
    if (
        spec
        and _btn in (BUTTON_LEFT, BUTTON_RIGHT)
        and getattr(s, spec[1]) == len(s.ui_rows) - 1
        and _results(s)
    ):
        s.result_page += 1 if _btn == BUTTON_RIGHT else -1
        _draw_ui(view_manager)
        return
    handler = _HANDLERS.get(s.current_screen)
    if handler:
        handler(view_manager, s, _btn)
