"""Workshop references: build only the selected screen's text."""

from lathecalc import model


def _load_text(mode):
    s = model.state
    if s.last_mode != mode or not s.text_lines:
        if mode == "HELP":
            from lathecalc.reference_help import help_text
            text = help_text()
        elif mode in ("CHART", "KNURL", "FITS"):
            from lathecalc.reference_guides import guide_text
            text = guide_text(mode)
        else:
            from lathecalc.reference_tables import table_text
            text = table_text(mode)
        s.text_lines = text.split("\n")
        s.last_mode = mode
    s.scroll_pos = 0


def open_material(category, grade, return_screen):
    from lathecalc import constants as C
    from lathecalc.material_info import material_text
    s = model.state
    s.material_return = return_screen
    s.text_lines = material_text(category, grade).split("\n")
    s.last_mode = None
    s.scroll_pos = 0
    s.current_screen = C.SCREEN_MATERIAL
