"""LatheCalc app entry point. Implementation lives in the lathecalc package."""

import gc
from lathecalc import model, settings
from lathecalc.calculations import _apply_safe_defaults
from lathecalc.ui import _draw_ui
from lathecalc.input import run


def start(view_manager):
    # A failed final write must not discard edits on a cached-module relaunch.
    pending = model.state is not None and settings.dirty_save
    settings.storage = view_manager.storage
    if not pending:
        model.state = model.AppState()
        if not settings.load_settings():
            _apply_safe_defaults()
    else:
        from lathecalc.constants import SCREEN_CALC
        model.state.current_screen = SCREEN_CALC
        model.state.main_frame = None
        model.state.is_typing = False
    _draw_ui(view_manager)
    return True


def stop(view_manager):
    saved = settings.save_settings(view_manager, force=True)
    if view_manager.keyboard:
        view_manager.keyboard.reset()
    if not saved and settings.dirty_save:
        # Also retain edits when the card is absent/unmounted. A cached-module
        # relaunch can retry after storage becomes available again.
        model.state.main_frame = None
        model.state.wrap_key = model.state.wrap_lines = None
        gc.collect()
        return
    model.state = None
    settings.storage = None
    settings.dirty_save = False
    settings.save_due = 0
    settings.save_error = False
    settings.load_notice = ""
    settings._last_saved_json = ""
    gc.collect()
