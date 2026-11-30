# picoware/apps/Dustbound.py - Game Boy-style critter-catching RPG (thin entry point).
# Helper modules live in picoware/apps/dbound/ (named differently: the SD card is FAT and
# case-insensitive, so "dustbound/" would collide with this file's module name).
# Errors are written to picoware/dustbound/log.txt (dbound/blackbox.py) before Picoware
# shows them, so a crash on the PicoCalc leaves a trace on the card.
_app = None


def _log(where, e):
    try:
        if _app is not None:
            _app.free_memory()
        from dbound import blackbox
        blackbox.error(where, e)
    except Exception:
        pass


def start(view_manager) -> bool:
    global _app
    try:
        from dbound import blackbox
        blackbox.begin(view_manager.storage)
    except Exception:
        pass
    try:
        from dbound.app import App
        _app = App(view_manager)
        _app.redraw()
        return True
    except Exception as e:
        print("[Dustbound] start failed:", type(e).__name__, e)
        _app = None
        _log("start", e)
        return False


def run(view_manager) -> None:
    if _app is None:
        view_manager.back()
        return
    try:
        _app.tick()
    except Exception as e:
        _log("run, screen " + _app.mode, e)
        raise


def stop(view_manager) -> None:
    global _app
    from gc import collect
    if _app is not None:
        try:
            _app.stop()
            from dbound import blackbox
            blackbox.line("exit")
        except Exception:
            pass
    _app = None
    collect()
