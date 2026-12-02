"""Input handling for setup screens."""

from picoware.system.buttons import (
    BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER,
)
from lathecalc import constants as C
from lathecalc.settings import queue_save
from lathecalc.settings_schema import feed_bounds, RPM_MIN, RPM_MAX
from lathecalc.calculations import _apply_safe_defaults, apply_doc_preset
from lathecalc.units import sync_tool_radius, sync_feed_limit, KW_PER_HP
from lathecalc.limits import radius_bounds
from lathecalc.references import _load_text
from lathecalc.ui import _draw_ui

def handle_toolbox(view_manager, s, _btn):
    _needs_redraw = False
    num_cats = len(C.TOOLBOX_MENU)
    if _btn == BUTTON_DOWN:
        if s.sel_tb_col == 0:
            s.sel_tb_cat = (s.sel_tb_cat + 1) % (num_cats + 1)
            s.sel_tb_item = 0
        elif s.sel_tb_cat < num_cats:
            num_items = len(C.TOOLBOX_MENU[s.sel_tb_cat][1])
            if num_items > 0:
                s.sel_tb_item = (s.sel_tb_item + 1) % num_items
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        if s.sel_tb_col == 0:
            s.sel_tb_cat = (s.sel_tb_cat - 1) % (num_cats + 1)
            s.sel_tb_item = 0
        elif s.sel_tb_cat < num_cats:
            num_items = len(C.TOOLBOX_MENU[s.sel_tb_cat][1])
            if num_items > 0:
                s.sel_tb_item = (s.sel_tb_item - 1) % num_items
        _needs_redraw = True
    elif _btn == BUTTON_RIGHT:
        if s.sel_tb_col == 0 and s.sel_tb_cat < num_cats:
            s.sel_tb_col = 1
            _needs_redraw = True
    elif _btn == BUTTON_LEFT:
        if s.sel_tb_col == 1:
            s.sel_tb_col = 0
            _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_tb_col == 0:
            if s.sel_tb_cat == num_cats:
                s.current_screen = C.SCREEN_CALC
            else:
                s.sel_tb_col = 1
        elif s.sel_tb_cat < num_cats:
            num_items = len(C.TOOLBOX_MENU[s.sel_tb_cat][1])
            if num_items > 0:
                target_screen = C.TOOLBOX_MENU[s.sel_tb_cat][1][s.sel_tb_item][1]
            if target_screen in (
                C.SCREEN_CHART,
                C.SCREEN_TAP,
                C.SCREEN_DRILL,
                C.SCREEN_CENTER,
                C.SCREEN_MORSE,
                C.SCREEN_CLEAR,
                C.SCREEN_SURFACE,
                C.SCREEN_FITS,
                C.SCREEN_KNURL,
                C.SCREEN_HARDNESS,
            ):
                text_map = {
                    C.SCREEN_CHART: "CHART",
                    C.SCREEN_TAP: "TAP",
                    C.SCREEN_DRILL: "DRILL",
                    C.SCREEN_CENTER: "CENTER",
                    C.SCREEN_MORSE: "MORSE",
                    C.SCREEN_CLEAR: "CLEAR",
                    C.SCREEN_SURFACE: "SURFACE",
                    C.SCREEN_FITS: "FITS",
                    C.SCREEN_KNURL: "KNURL",
                    C.SCREEN_HARDNESS: "HARDNESS",
                }
                s.current_screen = target_screen
                _load_text(text_map[target_screen])
            else:
                s.current_screen = target_screen
        _needs_redraw = True
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_options(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_opt = (s.sel_opt + 1) % 7
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_opt = (s.sel_opt - 1) % 7
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        if s.sel_opt == C.OPT_FEED_CAP:
            low, high = feed_bounds(s.val_unit)
            if s.val_unit == C.UNIT_METRIC:
                s.max_feed_m = max(
                    low, min(high, s.max_feed_m + (10.0 if _btn == BUTTON_RIGHT else -10.0))
                )
            else:
                s.max_feed_i = max(
                    low, min(high, s.max_feed_i + (1.0 if _btn == BUTTON_RIGHT else -1.0))
                )
            sync_feed_limit(s)
            queue_save()
            _needs_redraw = True
        elif s.sel_opt == C.OPT_RPM_CAP:
            _adj = 100.0 if _btn == BUTTON_RIGHT else -100.0
            if s.val_type == C.TYPE_HOBBY:
                s.max_rpm_hobby = max(RPM_MIN, min(RPM_MAX, s.max_rpm_hobby + _adj))
            else:
                s.max_rpm_indust = max(RPM_MIN, min(RPM_MAX, s.max_rpm_indust + _adj))
            queue_save()
            _needs_redraw = True
        elif s.sel_opt == C.OPT_RA_DISP:
            s.ra_as_ngrade = not s.ra_as_ngrade
            queue_save()
            _needs_redraw = True
        elif s.sel_opt == C.OPT_MOTOR_EFF:
            s.motor_eff = max(
                0.1,
                min(1.0, round(s.motor_eff + (0.05 if _btn == BUTTON_RIGHT else -0.05), 10)),
            )
            queue_save()
            _needs_redraw = True
        elif s.sel_opt == C.OPT_AUTO_DOC:
            s.auto_rec_doc = not s.auto_rec_doc
            apply_doc_preset(s, s.auto_rec_doc)
            queue_save()
            _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_opt == C.OPT_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_opt == C.OPT_FEED_CAP:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = "MAX FEED LIMIT"
            kb.response = str(
                s.max_feed_m if s.val_unit == C.UNIT_METRIC else s.max_feed_i
            )
            s.is_typing = True
            s.kb_force = True
            return
        elif s.sel_opt == C.OPT_RPM_CAP:
            kb = view_manager.keyboard
            kb.reset()
            _sys_str = "HOBBY" if s.val_type == C.TYPE_HOBBY else "INDUST"
            kb.title = "MAX RPM (" + _sys_str + ")"
            kb.response = str(
                s.max_rpm_hobby
                if s.val_type == C.TYPE_HOBBY
                else s.max_rpm_indust
            )
            s.is_typing = True
            s.kb_force = True
            return
        elif s.sel_opt == C.OPT_MOTOR_PWR:
            kb = view_manager.keyboard
            kb.reset()
            _sys_str = "HOBBY" if s.val_type == C.TYPE_HOBBY else "INDUST"
            _pwr_u = "HP" if s.val_unit == C.UNIT_IMP else "kW"
            _pwr_kw = (
                s.motor_kw_hobby if s.val_type == C.TYPE_HOBBY else s.motor_kw_indust
            )
            _pwr_disp = (
                _pwr_kw / KW_PER_HP
                if s.val_unit == C.UNIT_IMP
                else _pwr_kw
            )
            kb.title = "MOTOR POWER (" + _sys_str + " " + _pwr_u + ")"
            kb.response = str(_pwr_disp)
            s.is_typing = True
            s.kb_force = True
            return
        elif s.sel_opt == C.OPT_MOTOR_EFF:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = "MOTOR EFFICIENCY (%)"
            kb.response = str(round(s.motor_eff * 100, 8))
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)

def handle_tool_mgr(view_manager, s, _btn):
    _needs_redraw = False
    if _btn == BUTTON_DOWN:
        s.sel_tm = (s.sel_tm + 1) % 7
        _needs_redraw = True
    elif _btn == BUTTON_UP:
        s.sel_tm = (s.sel_tm - 1) % 7
        _needs_redraw = True
    elif _btn in (BUTTON_LEFT, BUTTON_RIGHT):
        _dir = 1 if _btn == BUTTON_RIGHT else -1
        if s.sel_tm == C.TM_SELECT:
            s.active_tool_idx = (s.active_tool_idx + _dir) % len(s.tool_profiles)
            _apply_safe_defaults()
            queue_save()
            _needs_redraw = True
        elif s.sel_tm == C.TM_TYPE:
            s.tool_profiles[s.active_tool_idx]["type"] = (
                C.CUT_CARB
                if s.tool_profiles[s.active_tool_idx]["type"] == C.CUT_HSS
                else C.CUT_HSS
            )
            _apply_safe_defaults()
            queue_save()
            _needs_redraw = True
        elif s.sel_tm == C.TM_RAD:
            low, high = radius_bounds(s.val_unit)
            if s.val_unit == C.UNIT_METRIC:
                new_rad = s.tool_profiles[s.active_tool_idx]["rad_m"] + 0.1 * _dir
                s.tool_profiles[s.active_tool_idx]["rad_m"] = max(low, min(high, round(new_rad, 6)))
            else:
                new_rad = s.tool_profiles[s.active_tool_idx]["rad_i"] + 0.005 * _dir
                s.tool_profiles[s.active_tool_idx]["rad_i"] = max(low, min(high, round(new_rad, 8)))
            sync_tool_radius(s.tool_profiles[s.active_tool_idx], s.val_unit)
            apply_doc_preset(s, s.auto_rec_doc)
            queue_save()
            _needs_redraw = True
    elif _btn == BUTTON_CENTER:
        if s.sel_tm == C.TM_BACK:
            s.current_screen = C.SCREEN_TOOLBOX
            _needs_redraw = True
        elif s.sel_tm == C.TM_NEW:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = "NEW TOOL NAME"
            kb.response = "Tool " + str(len(s.tool_profiles) + 1)
            s.is_typing = True
            s.kb_force = True
            return
        elif s.sel_tm == C.TM_RENAME:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = "RENAME TOOL"
            kb.response = s.tool_profiles[s.active_tool_idx]["name"]
            s.is_typing = True
            s.kb_force = True
            return
        elif s.sel_tm == C.TM_DEL:
            if len(s.tool_profiles) > 1:
                s.tool_profiles.pop(s.active_tool_idx)
                s.active_tool_idx = max(0, s.active_tool_idx - 1)
                _apply_safe_defaults()
                queue_save()
                _needs_redraw = True
        elif s.sel_tm == C.TM_RAD:
            kb = view_manager.keyboard
            kb.reset()
            kb.title = "NOSE RADIUS"
            kb.response = str(
                s.tool_profiles[s.active_tool_idx]["rad_m"]
                if s.val_unit == C.UNIT_METRIC
                else s.tool_profiles[s.active_tool_idx]["rad_i"]
            )
            s.is_typing = True
            s.kb_force = True
            return
    if _needs_redraw:
        _draw_ui(view_manager)
