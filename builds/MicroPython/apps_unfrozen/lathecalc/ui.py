"""Industrial dashboard, forms, references and responsive layout."""

from picoware.system.vector import Vector
from lathecalc import constants as C, model, settings
from lathecalc.calculations import _calculate, _preset_vc
from math import pi
from lathecalc.materials import MATERIALS

def _rgb565(r, g, b):
    return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3)


# Same powder-coated shell, LCD and amber focus as Eggtimer / SimpleRPN.
COLOR_BG = _rgb565(15, 18, 19)
COLOR_EDGE = _rgb565(91, 101, 100)
COLOR_LCD = _rgb565(177, 193, 160)
COLOR_INK = _rgb565(25, 38, 28)
COLOR_KEY = _rgb565(54, 61, 62)
COLOR_AMBER = _rgb565(245, 166, 57)
COLOR_MUTED = _rgb565(161, 168, 164)
COLOR_ERROR = _rgb565(244, 102, 83)


# Immutable screen metadata survives cached-module stop/start cycles.
_FORMS = {
    C.SCREEN_TAPER: ("TAPER ANGLE", "sel_tp"),
    C.SCREEN_THREAD: ("THREADING / 60 DEG", "sel_th"),
    C.SCREEN_CONVERT: ("UNIT CONVERTER", "sel_cv"),
    C.SCREEN_OPTIONS: ("MACHINE OPTIONS", "sel_opt"),
    C.SCREEN_TOOL_MGR: ("TOOL MANAGER", "sel_tm"),
    C.SCREEN_WIRE: ("3-WIRE CHECK", "sel_wr"),
    C.SCREEN_WEIGHT: ("STOCK WEIGHT", "sel_wt"),
    C.SCREEN_SPEED: ("SPEEDS & FEEDS", "sel_sp"),
    C.SCREEN_GEARS: ("CHANGE GEARS", "sel_gr"),
    C.SCREEN_BOLT_CIRCLE: ("BOLT CIRCLE", "sel_bc"),
    C.SCREEN_TRIANGLE: ("RIGHT TRIANGLE", "sel_tr"),
    C.SCREEN_ARC: ("ARC & CHORD", "sel_ar"),
    C.SCREEN_DRILL_PT: ("DRILL POINT", "sel_dp"),
    C.SCREEN_TAP_HOLE: ("TAP DRILL", "sel_td"),
}
_REFERENCE_TITLES = {
    C.SCREEN_CHART: "CUTTING SPEED GUIDE", C.SCREEN_TAP: "TAP SIZES",
    C.SCREEN_DRILL: "DRILL SIZES", C.SCREEN_CENTER: "CENTER DRILLS",
    C.SCREEN_MORSE: "MORSE TAPERS", C.SCREEN_CLEAR: "SHCS CLEARANCES",
    C.SCREEN_SURFACE: "SURFACE FINISH", C.SCREEN_FITS: "ISO FITS / H7",
    C.SCREEN_MATERIAL: "MATERIAL DETAILS",
    C.SCREEN_HELP: "HELP", C.SCREEN_KNURL: "KNURLING", C.SCREEN_HARDNESS: "HARDNESS",
}


def _area(vm):
    w, h = int(vm.draw.size.x), int(vm.draw.size.y)
    from picoware.system.boards import BOARD_ID, BOARD_WAVESHARE_1_28_RP2350, BOARD_WAVESHARE_1_43_RP2350
    if BOARD_ID in (BOARD_WAVESHARE_1_28_RP2350, BOARD_WAVESHARE_1_43_RP2350):
        side = min(w, h) * 70 // 100
        return (w - side) // 2, (h - side) // 2, side, side
    cw, ch = min(w, 640), min(h, 600)
    return (w - cw) // 2, (h - ch) // 2, cw, ch


def _color(color):
    from picoware.system.boards import BOARD_ID, BOARD_FLIPPER_ZERO
    if BOARD_ID == BOARD_FLIPPER_ZERO:
        return 0 if color in (COLOR_BG, COLOR_INK, COLOR_KEY) else 65535
    return color


def _rect(d, x, y, w, h, color):
    if w > 0 and h > 0:
        d.fill_rectangle(Vector(x, y), Vector(w, h), _color(color))


def _text(d, x, y, value, color, width, font=0):
    value = str(value)
    while font and d.len(value, font) > width:
        font -= 1
    if d.len(value, font) > width:
        while value and d.len(value + "~", font) > width:
            value = value[:-1]
        value += "~"
    d.text(Vector(x, y), value, _color(color), font)


def _wrap(d, value, width, font=0):
    """Keep every character accessible on narrow displays, including tables."""
    lines = []
    for line in str(value).split("\n"):
        while d.len(line, font) > width:
            cut = len(line)
            while cut > 1 and d.len(line[:cut], font) > width:
                cut -= 1
            lines.append(line[:cut])
            line = line[cut:]
        lines.append(line)
    return lines


def _shell(vm, title, hint):
    d = vm.draw
    x, y, w, h = _area(vm)
    d.clear(color=_color(COLOR_BG))
    header = 24 if h >= 200 else 16
    _rect(d, x + 3, y + 3, 3, header - 6, COLOR_AMBER)
    _text(d, x + 11, y + 5, title, COLOR_LCD, w - 18, 1 if h >= 200 else 0)
    _rect(d, x + 4, y + header, w - 8, 1, COLOR_EDGE)
    _rect(d, x + 4, y + h - 15, w - 8, 1, COLOR_EDGE)
    if w < 260:
        if "Results" in hint:
            hint = "L/R Page OK Back" if w < 150 else "Return: L/R Page OK Back"
        elif "Scroll" in hint:
            hint = "UP/DN Scroll BACK"
        elif "Open" in hint:
            hint = "UP/DN OK BACK"
        elif "Help:" in hint:
            hint = "Help:L/R Info OK" if w < 150 else "UP/DN OK | Help:L/R Info"
        elif "Edit" in hint:
            hint = "UP/DN L/R OK"
        else:
            hint = "BACK Toolbox"
    s_error = model.state.input_error
    if s_error:
        hint = s_error
    elif settings.save_error:
        hint = "SAVE FAILED / retrying" if w >= 150 else "SAVE FAILED"
    elif settings.load_notice:
        hint = settings.load_notice
    _text(d, x + 6, y + h - 11, hint, COLOR_ERROR if settings.save_error or s_error else COLOR_MUTED, w - 12)
    return d, x + 5, y + header + 5, w - 10, h - header - 24


def _row(d, x, y, w, h, label, selected):
    _rect(d, x, y, w, h - 2, COLOR_KEY)
    _rect(d, x, y, 3, h - 2, COLOR_AMBER if selected else COLOR_EDGE)
    lines = _wrap(d, " ".join(label.split()), w - 13)
    # Two lines preserve labels and values on narrow screens.
    for i, line in enumerate(lines[:max(1, (h - 3) // 8)]):
        _text(d, x + 7, y + 2 + i * 8, line,
              COLOR_AMBER if selected else COLOR_LCD, w - 13)


def _rows(d, x, y, w, h, rows, selected):
    rh = 24 if h >= 24 else 13
    count = max(1, h // rh)
    start = min(max(0, selected - count + 1), max(0, len(rows) - count))
    for i in range(start, min(len(rows), start + count)):
        _row(d, x, y + (i - start) * rh, w - 4, rh, rows[i], i == selected)
    if len(rows) > count:
        thumb = max(3, h * count // len(rows))
        ty = y + (h - thumb) * start // max(1, len(rows) - count)
        _rect(d, x + w - 2, ty, 2, thumb, COLOR_AMBER)


def _lcd(d, x, y, w, h, title, value):
    _rect(d, x, y, w, h, COLOR_EDGE)
    _rect(d, x + 1, y + 1, w - 2, h - 2, COLOR_LCD)
    _text(d, x + 6, y + 5, title, COLOR_INK, w - 12)
    _text(d, x + 6, y + 18, value, COLOR_INK, w - 12, 3 if h >= 38 else 0)


def _main(vm):
    s = model.state
    d, x, y, w, h = _shell(vm, "LATHECALC / 3.0", "UP/DN Select  L/R Change  OK Open")
    # Full dashboard at PicoCalc size; selected inputs scroll on compact boards.
    full = w >= 300 and h >= 240
    meter_h = 40 if full else (34 if h >= 90 else 0)
    if meter_h:
        gap = 6
        half = (w - gap) // 2
        _lcd(d, x, y, half, meter_h, "SPINDLE / RPM" if w >= 260 else "RPM", s.ui_rpm)
        _lcd(d, x + half + gap, y, half, meter_h,
             ("FEED / " if w >= 260 else "") + ("mm/min" if s.val_unit == C.UNIT_METRIC else "in/min"), s.ui_feed_m)
        y += meter_h + 6
        h -= meter_h + 6
    warnings = []
    if s.val_vc == 0:
        warnings.append("ENTER Vc FROM TOOL DATA")
    if s.warn_rpm_cap:
        warnings.append(s.ui_rpm_warn)
    if s.warn_carbide_spd:
        warnings.append("! BELOW REQUESTED CUTTING SPEED")
    if s.warn_high_feed:
        warnings.append("! LINEAR FEED EXCEEDED")
    if s.warn_poor_finish:
        warnings.append("! EST Ra ABOVE TARGET")
    if s.warn_power_cap:
        warnings.append("! MOTOR POWER EXCEEDED")
    if s.warn_coolant:
        warnings.append("COOLANT RECOMMENDED")
    if s.warn_rpm_cap:
        actual = s.actual_vc if s.val_unit == C.UNIT_METRIC else s.actual_vc / 0.3048
        warnings.append("ACTUAL SPEED: {:.4g} {}".format(actual, "m/min" if s.val_unit == C.UNIT_METRIC else "SFM"))
    if full:
        half = (w - 6) // 2
        for i, label in enumerate(s.ui_left):
            _row(d, x, y + i * 19, half, 19, label, s.sel_main == i)
        for i, label in enumerate(s.ui_right):
            _row(d, x + half + 6, y + i * 19, half, 19, label, s.sel_main == i + 8)
        y += 156
        for i, value in enumerate((s.ui_pwr, s.ui_time, s.ui_ra, s.ui_max_doc)):
            _text(d, x + (i % 2) * (half + 6), y + (i // 2) * 12, value, COLOR_MUTED, half)
        y += 27
        capacity = max(1, (_area(vm)[1] + _area(vm)[3] - 16 - y) // 10)
        pages = max(1, (len(warnings) + capacity - 1) // capacity)
        for line in warnings[(s.result_page % pages) * capacity:((s.result_page % pages) + 1) * capacity]:
            _text(d, x, y, line, COLOR_AMBER, w)
            y += 10
    else:
        rows = s.ui_left + s.ui_right
        details = ["RPM: " + s.ui_rpm, "FEED: " + s.ui_feed_m, s.ui_pwr, s.ui_time, s.ui_ra, s.ui_max_doc] + warnings
        # Compact screens reserve one status line; Left/Right on Help pages details.
        tiny = h < 40
        if not tiny or s.sel_main != C.FIELD_MAIN_HELP:
            _rows(d, x, y, w, h if tiny else h - 13, rows, s.sel_main)
        lines = []
        for detail in details:
            lines.extend(_wrap(d, detail, w))
        if not tiny or s.sel_main == C.FIELD_MAIN_HELP:
            _text(d, x, y + h - 10, lines[s.result_page % len(lines)], COLOR_AMBER, w)


def _toolbox(vm):
    s = model.state
    category = C.TOOLBOX_MENU[s.sel_tb_cat][0] if s.sel_tb_cat < len(C.TOOLBOX_MENU) else "RETURN"
    d, x, y, w, h = _shell(vm, "TOOLBOX" if s.sel_tb_col == 0 else category.upper(), "UP/DN Select  OK Open  BACK Return")
    if s.sel_tb_col == 0:
        rows = [cat[0] for cat in C.TOOLBOX_MENU] + ["< Return to calculator"]
        selected = s.sel_tb_cat
    else:
        rows = [item[0] for item in C.TOOLBOX_MENU[s.sel_tb_cat][1]]
        selected = s.sel_tb_item
    _rows(d, x, y, w, h, rows, selected)


def _results(s):
    cur = s.current_screen
    if cur in (C.SCREEN_OPTIONS, C.SCREEN_TOOL_MGR):
        return []
    if cur == C.SCREEN_BOLT_CIRCLE:
        return ["HOLES / X, Y"] + s.bc_rows
    if cur == C.SCREEN_GEARS:
        return ["Single-start; ratio error < 0.0001"] + (s.gr_results or ["No solutions found."])
    if cur == C.SCREEN_TRIANGLE:
        if s.tr_error:
            return [s.tr_error]
        return ["A: {:.4f}  B: {:.4f}".format(s.tr_A, s.tr_B),
                "C: {:.4f}".format(s.tr_C),
                "a: {:.3f}  b: {:.3f} deg".format(s.tr_ang_a, s.tr_ang_b)]
    lines = s.ui_res.split(" | ")
    if cur == C.SCREEN_THREAD:
        lines += ["External 60 deg reference",
                  "Minor/depth: ISO rounded-root model",
                  "Compound: 29.5 deg from radial",
                  "No fit allowance or tolerance",
                  "Use tool data for cutting passes"]
    elif cur == C.SCREEN_CONVERT:
        lines.append("FRAC: " + s.cv_frac)
    elif cur == C.SCREEN_TAPER:
        lines.append("Angle from centerline")
    elif cur == C.SCREEN_WIRE:
        lines += ["External 60 deg basic geometry",
                  "No fit allowance or tolerance",
                  "No helix/force corrections"]
    elif cur == C.SCREEN_TAP_HOLE:
        lines += ["Cutting taps only: D - pitch",
                  "Approximate; check tap maker data"]
    elif cur == C.SCREEN_WEIGHT:
        lines.append("Solid cylinder; generic density")
    return lines


def _result_lines(d, width, font):
    s = model.state
    key = ("result", s.calc_key, width, font)
    if s.wrap_key != key:
        lines = []
        for line in _results(s):
            lines.extend(_wrap(d, line, width, font))
        s.wrap_key, s.wrap_lines = key, lines
    return s.wrap_lines


def _form(vm):
    s = model.state
    title, field = _FORMS[s.current_screen]
    result = _results(s)
    d, x, y, w, h = _shell(vm, title, "UP/DN Select L/R Adjust OK Edit" if not result else "Return row: L/R Results  OK Back")
    if result and h < 60:
        if getattr(s, field) == len(s.ui_rows) - 1:
            lines = _result_lines(d, w - 12, 0)
            count = max(1, (h - 4) // 9)
            pages = max(1, (len(lines) + count - 1) // count)
            s.result_page %= pages
            _rect(d, x, y, w, h, COLOR_LCD)
            for i, line in enumerate(lines[s.result_page * count:(s.result_page + 1) * count]):
                _text(d, x + 5, y + 2 + i * 9, line, COLOR_INK, w - 10)
        else:
            _rows(d, x, y, w, h, s.ui_rows, getattr(s, field))
        return
    rh = min(h // 2, 100) if result else 0
    _rows(d, x, y, w, h - rh - (4 if result else 0), s.ui_rows, getattr(s, field))
    if result:
        y += h - rh
        _rect(d, x, y, w, rh, COLOR_LCD)
        font = 1 if w >= 300 and rh >= 70 else 0
        line_h = 16 if font else 11
        title_h = 16 if rh >= 50 else 0
        lines = _result_lines(d, w - 12, font)
        count = max(1, (rh - title_h - 6) // line_h)
        pages = max(1, (len(lines) + count - 1) // count)
        s.result_page %= pages
        if title_h:
            _text(d, x + 6, y + 4, "RESULT / {} OF {}".format(s.result_page + 1, pages), COLOR_INK, w - 12)
        for i, line in enumerate(lines[s.result_page * count:(s.result_page + 1) * count]):
            _text(d, x + 6, y + title_h + 3 + i * line_h, line, COLOR_INK, w - 12, font)


def _reference_count(vm):
    h = _area(vm)[3]
    return max(1, (h - (24 if h >= 200 else 16) - 24) // 11)


def _reference_lines(vm):
    s = model.state
    width = _area(vm)[2] - 18
    key = ("reference", s.last_mode, id(s.text_lines), width)
    if s.wrap_key != key:
        lines = []
        for line in s.text_lines:
            lines.extend(_wrap(vm.draw, line, width))
        s.wrap_key, s.wrap_lines = key, lines
    return s.wrap_lines


def _reference(vm):
    d, x, y, w, h = _shell(vm, _REFERENCE_TITLES[model.state.current_screen], "UP/DN Scroll   BACK Return")
    lines = _reference_lines(vm)
    count = _reference_count(vm)
    model.state.scroll_pos = min(model.state.scroll_pos, max(0, len(lines) - count))
    for i, line in enumerate(lines[model.state.scroll_pos:model.state.scroll_pos + count]):
        _text(d, x + 2, y + i * 11, line, COLOR_LCD, w - 8)
    if len(lines) > count:
        thumb = max(3, h * count // len(lines))
        ty = y + (h - thumb) * model.state.scroll_pos // max(1, len(lines) - count)
        _rect(d, x + w - 2, ty, 2, thumb, COLOR_AMBER)


def _graph(vm):
    s = model.state
    d, x, y, w, h = _shell(vm, "RPM / " + C.WORK_NAMES[s.val_work], "BACK Return to toolbox")
    cap = s.max_rpm_hobby if s.val_type == C.TYPE_HOBBY else s.max_rpm_indust
    diameter = s.val_diam * (25.4 if s.val_unit == C.UNIT_IMP else 1.0)
    rpms = [min(_preset_vc(s, s.val_work, i) * 1000 / (pi * diameter), cap)
            if diameter > 0 else 0 for i in range(5)]
    scale = max(1, max(rpms) * 1.15)
    chart_h = max(10, h - 44)
    step = w // 5
    for i, rpm in enumerate(rpms):
        color = COLOR_AMBER if i == s.val_grade else COLOR_LCD
        bh = max(1, int(rpm / scale * chart_h))
        if rpm:
            _rect(d, x + i * step + 1, y + 12 + chart_h - bh, max(1, step - 3), bh, color)
        else:
            _text(d, x + i * step, y + chart_h, "N/A", color, step - 1)
        _text(d, x + i * step, y + 16 + chart_h, MATERIALS[s.val_work][i][0], color, step - 1)
    value = str(int(rpms[s.val_grade])) if rpms[s.val_grade] else "N/A"
    _text(d, x, y, "{}: {} RPM".format(MATERIALS[s.val_work][s.val_grade][0], value), COLOR_AMBER, w)
    _text(d, x, y + h - 10, "Presets only; N/A = manual Vc", COLOR_MUTED, w)


def _main_selection(vm, area):
    """Repaint only the old/new selection on the full dashboard."""
    s = model.state
    previous = s.main_frame
    if previous is None or previous[0] != area or previous[2:] != (s.result_page, s.calc_key):
        return False
    x, y, width, height = area
    if width - 10 < 300 or height - 48 < 240:
        return False
    x, y, width = x + 5, y + 75, width - 10
    half = (width - 6) // 2
    for index in (previous[1], s.sel_main):
        column = 0 if index < 8 else 1
        row = index if index < 8 else index - 8
        label = s.ui_right[row] if column else s.ui_left[row]
        _row(vm.draw, x + column * (half + 6), y + row * 19,
             half, 19, label, index == s.sel_main)
    return True


def _draw_ui(view_manager):
    s = model.state
    if s.render_screen != s.current_screen:
        s.result_page = 0
        s.render_screen = s.current_screen
        s.main_frame = None
        s.wrap_key = s.wrap_lines = None
    _calculate()
    area = _area(view_manager)
    if s.current_screen == C.SCREEN_CALC:
        if not _main_selection(view_manager, area):
            _main(view_manager)
        s.main_frame = (area, s.sel_main, s.result_page, s.calc_key)
    elif s.current_screen == C.SCREEN_TOOLBOX:
        _toolbox(view_manager)
    elif s.current_screen == C.SCREEN_GRAPH:
        _graph(view_manager)
    elif s.current_screen in _FORMS:
        _form(view_manager)
    else:
        _reference(view_manager)
    view_manager.draw.swap()
