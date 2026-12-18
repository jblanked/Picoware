# picoware/apps/Dustline.py - isometric wasteland crawl (thin entry point).
# Helper modules live in picoware/apps/dust/.
_app = None


def start(view_manager) -> bool:
    global _app
    try:
        from dust.app import App
        _app = App(view_manager)
        _app.redraw()
        return True
    except Exception as e:
        print("[Dustline] start failed:", type(e).__name__, e)
        _app = None
        return False


def run(view_manager) -> None:
    if _app is None:
        view_manager.back()
        return
    _app.tick()


def stop(view_manager) -> None:
    global _app
    from gc import collect
    _app = None
    collect()
