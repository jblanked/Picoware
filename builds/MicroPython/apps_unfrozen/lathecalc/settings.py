"""Validated setup loading and recoverable SD-card saves."""

import json
from time import ticks_ms, ticks_add, ticks_diff
from lathecalc import model
from lathecalc.settings_schema import FIELDS, decode

_SETTINGS_FILE = "picoware/settings/lathecalc_settings.json"
_BACKUP_FILE = _SETTINGS_FILE + ".bak"
_TEMP_FILE = _SETTINGS_FILE + ".tmp"
storage = None
dirty_save = False
save_due = 0
save_error = False
load_notice = ""
_last_saved_json = ""


def queue_save():
    """Save after 600 ms without a settings edit."""
    global dirty_save, save_due
    dirty_save = True
    save_due = ticks_add(ticks_ms(), 600)


def save_ready():
    return ticks_diff(ticks_ms(), save_due) >= 0


def _read_valid(path):
    return decode(json.loads(storage.read(path, "r")))


def _replace_file(json_str):
    # Never open the only good settings file for writing. Read-back also catches
    # short writes reported as success by a storage implementation.
    if not storage.write(_TEMP_FILE, json_str, "w"):
        raise OSError("Settings write failed")
    if storage.read(_TEMP_FILE, "r") != json_str:
        raise OSError("Settings verification failed")
    if storage.exists(_SETTINGS_FILE):
        try:
            _read_valid(_SETTINGS_FILE)
            valid_primary = True
        except ValueError:
            valid_primary = False
        if valid_primary:
            if storage.exists(_BACKUP_FILE) and not storage.remove(_BACKUP_FILE):
                raise OSError("Backup removal failed")
            if not storage.rename(_SETTINGS_FILE, _BACKUP_FILE):
                raise OSError("Backup rename failed")
        elif not storage.remove(_SETTINGS_FILE):
            # Keep any valid backup when replacing an unreadable primary file.
            raise OSError("Invalid settings removal failed")
    if not storage.rename(_TEMP_FILE, _SETTINGS_FILE):
        raise OSError("Settings commit failed")


def save_settings(view_manager=None, force=False):
    global dirty_save, _last_saved_json, save_due, save_error
    s = model.state
    if s is None or (not dirty_save and not force):
        return
    try:
        if storage is None:
            raise OSError("Storage unavailable")
        json_str = json.dumps({key: getattr(s, key) for key in FIELDS})
        if json_str != _last_saved_json:
            _replace_file(json_str)
            _last_saved_json = json_str
        dirty_save = False
        save_error = False
        return True
    except Exception:
        # A failed operation invalidates the cache, even when the user later
        # reverts to the last saved value. A retry must touch the actual file.
        _last_saved_json = ""
        dirty_save = True
        save_error = True
        save_due = ticks_add(ticks_ms(), 2000)
        return False


def load_settings():
    """Commit validated persisted fields only; fall back to the last good save."""
    global _last_saved_json, load_notice
    _last_saved_json = ""
    load_notice = ""
    if storage is None or model.state is None:
        return False
    for path in (_SETTINGS_FILE, _BACKUP_FILE):
        try:
            if not storage.exists(path):
                continue
            raw = storage.read(path, "r")
            loaded = json.loads(raw)
            candidate = decode(loaded)
            for key in FIELDS:
                setattr(model.state, key, getattr(candidate, key))
            if path == _BACKUP_FILE:
                load_notice = "SETTINGS RECOVERED"
                queue_save()
            else:
                # Unchanged current-format files need no rewrite. Legacy data
                # differs from the canonical serialization and will be migrated.
                _last_saved_json = raw
                if "material_version" not in loaded:
                    load_notice = "REVIEW MATERIAL / library updated"
                    queue_save()
            return True
        except Exception:
            load_notice = "SETTINGS RESET"
    return False
