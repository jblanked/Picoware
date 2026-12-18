# picoware/apps/games/Dustbound.py - Game Boy-style critter-catching RPG (thin entry point).
# Helper modules live in picoware/apps/games/dbound/ (named differently: the SD card is FAT and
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


def _unload():
    # Drop art's picture caches and forget every dbound module, so the next start imports fresh
    # ones. Picoware's own cleanup runs later (when another app opens) and only removes modules
    # that have a __file__; a stale dbound package would hand its old submodules to a relaunch.
    try:
        from sys import modules
        try:
            for art in (modules.get("dbound.art"), getattr(modules.get("dbound"), "art", None)):
                if art is not None:
                    art.drop_caches()
        except Exception:
            pass
        for name in list(modules):
            if name == "dbound" or name.startswith("dbound."):
                del modules[name]
    except Exception:
        pass


def _package():
    # Import the dbound that lies beside this file. Picoware searches picoware/apps before
    # picoware/apps/games, so a dbound folder left in picoware/apps by an install from before the
    # game moved would be found first: even an empty one, and the App Store deletes an app's files
    # but never its folders.
    try:
        from sys import path
        here = __file__.rsplit("/", 1)[0]
        path.insert(0, here)
        try:
            import dbound
        finally:
            path.remove(here)
    except Exception:
        pass


def start(view_manager) -> bool:
    global _app
    _unload()
    _package()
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
        if _app is not None:            # the music is playing and the backlight may be dimmed
            try:
                _app.stop()
            except Exception:
                pass
        _app = None
        _log("start", e)
        _unload()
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
    _unload()
    collect()
