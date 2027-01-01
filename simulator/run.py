"""MicroPython-only Picoware simulator entrypoint."""

import builtins
import gc
import os
import sys


def _dirname(path):
    """Return the directory portion of a path."""
    path = path.replace("\\", "/")
    if "/" not in path:
        return "."
    value = path.rsplit("/", 1)[0]
    return value if value else "/"


def _abspath(path):
    """Return an absolute path, resolving relative to cwd."""
    if path.startswith("/"):
        return path
    return os.getcwd() + "/" + path


THIS_DIR = _dirname(_abspath(__file__))
ROOT = _dirname(THIS_DIR)
HARDWARE_DIR = THIS_DIR + "/hardware"
MICROPYTHON_DIR = ROOT + "/src/MicroPython"

_BOARD_DISPLAY_SIZES = {
    "picocalc-pico": (320, 320),
    "picocalc-picow": (320, 320),
    "picocalc-pico2": (320, 320),
    "picocalc-pico2w": (320, 320),
    "picocalc-pimoroni-2w": (320, 320),
    "pimoroni-2w": (320, 320),
    "waveshare-1.28-rp2350": (240, 240),
    "waveshare-1.43-rp2350": (466, 466),
    "waveshare-1.69-rp2350": (240, 280),
    "waveshare-3.49-rp2350": (172, 640),
    "crowpanel-10.1": (1024, 600),
    "crowpanel": (1024, 600),
    "cardputer": (240, 135),
    "cardputer-original": (240, 135),
    "cardputer-zero": (320, 170),
    "waveshare-2.06": (410, 502),
    "waveshare-c6-2.06": (410, 502),
    "waveshare-c6-2-06": (410, 502),
    "waveshare-2.06-esp32s3": (410, 502),
    "pancake": (320, 480),
    "waveshare-c5-3.5": (320, 480),
    "waveshare-c5-3-5": (320, 480),
    "v8": (240, 320),
    "pico-duo": (240, 320),
    "picoduo": (240, 320),
    "flipper-zero": (128, 64),
    "flipper": (128, 64),
    "desktop": (320, 320),
    "unix": (320, 320),
}


def _insert_path(path):
    """Insert a directory into sys.path if not present."""
    if path not in sys.path:
        sys.path.insert(0, path)


def _simulator_display_size(board_name):
    """Return the board's native framebuffer size."""
    name = str(board_name).lower().replace("_", "-")
    aliases = {
        "crowpanel-10-1": "crowpanel",
        "waveshare-1-28-rp2350": "waveshare-1.28-rp2350",
        "waveshare-128-rp2350": "waveshare-1.28-rp2350",
        "waveshare-1-43-rp2350": "waveshare-1.43-rp2350",
        "waveshare-143-rp2350": "waveshare-1.43-rp2350",
        "waveshare-1-69-rp2350": "waveshare-1.69-rp2350",
        "waveshare-169-rp2350": "waveshare-1.69-rp2350",
        "waveshare-3-49-rp2350": "waveshare-3.49-rp2350",
        "waveshare-349-rp2350": "waveshare-3.49-rp2350",
        "waveshare-2-06-esp32s3": "waveshare-2.06",
        "waveshare-206-esp32s3": "waveshare-2.06",
    }
    return _BOARD_DISPLAY_SIZES.get(aliases.get(name, name), (320, 320))


def _parse_args(argv):
    """Parse command-line arguments into an options dict."""
    opts = {
        "headless": True,
        "viewer": False,
        "viewer_dir": "",
        "frames": 0,
        "exit_after_frames": 0,
        "scale": 2,
        "sd": THIS_DIR + "/sdcard",
        "apps_source": ROOT + "/builds/MicroPython/apps_unfrozen",
        "board": "picocalc-pico2w",
        "keys": "",
        "keys_text": "",
        "open": "",
        "app": "",
        "game": "",
        "screenshot": "",
        "trace_keys": False,
        "trace_views": False,
        "trace_imports": False,
        "network": "real",
        "bluetooth": "virtual",
        "audio": "real",
        "speed": "auto",
        "fps": 0,
        "capabilities": False,
        "coverage": "",
        "script": "",
        "wait_view": "",
        "assert_text": "",
        "sim_check": False,
        "keep_interpreter": False,
        "reset_sd": False,
        "sd_profile": "dev",
        "record": "",
    }
    i = 1
    while i < len(argv):
        arg = argv[i]
        if arg == "--headless":
            opts["headless"] = True
        elif arg == "--viewer":
            opts["viewer"] = True
            opts["headless"] = True
        elif arg == "--viewer-dir" and i + 1 < len(argv):
            i += 1
            opts["viewer"] = True
            opts["headless"] = True
            opts["viewer_dir"] = _abspath(argv[i])
        elif arg == "--sdl":
            opts["headless"] = False
        elif arg == "--frames" and i + 1 < len(argv):
            i += 1
            opts["frames"] = int(argv[i])
        elif arg == "--exit-after-frames" and i + 1 < len(argv):
            i += 1
            opts["exit_after_frames"] = int(argv[i])
        elif arg == "--scale" and i + 1 < len(argv):
            i += 1
            opts["scale"] = int(argv[i])
        elif arg == "--sd" and i + 1 < len(argv):
            i += 1
            opts["sd"] = _abspath(argv[i])
        elif arg == "--apps-source" and i + 1 < len(argv):
            i += 1
            opts["apps_source"] = _abspath(argv[i])
        elif arg == "--board" and i + 1 < len(argv):
            i += 1
            opts["board"] = argv[i]
        elif arg == "--keys" and i + 1 < len(argv):
            i += 1
            opts["keys"] = argv[i]
        elif arg == "--keys-text" and i + 1 < len(argv):
            i += 1
            opts["keys_text"] = argv[i]
        elif arg == "--open" and i + 1 < len(argv):
            i += 1
            opts["open"] = argv[i]
        elif arg == "--app" and i + 1 < len(argv):
            i += 1
            opts["app"] = argv[i]
        elif arg == "--game" and i + 1 < len(argv):
            i += 1
            opts["game"] = argv[i]
        elif arg == "--screenshot" and i + 1 < len(argv):
            i += 1
            opts["screenshot"] = argv[i]
        elif arg == "--trace-keys":
            opts["trace_keys"] = True
        elif arg == "--trace-views":
            opts["trace_views"] = True
        elif arg == "--trace-imports":
            opts["trace_imports"] = True
        elif arg == "--network" and i + 1 < len(argv):
            i += 1
            opts["network"] = argv[i]
        elif arg == "--bluetooth" and i + 1 < len(argv):
            i += 1
            opts["bluetooth"] = argv[i]
        elif arg == "--audio" and i + 1 < len(argv):
            i += 1
            opts["audio"] = argv[i]
        elif arg == "--speed" and i + 1 < len(argv):
            i += 1
            opts["speed"] = argv[i]
        elif arg == "--fps" and i + 1 < len(argv):
            i += 1
            opts["fps"] = int(argv[i])
        elif arg == "--capabilities":
            opts["capabilities"] = True
        elif arg == "--coverage" and i + 1 < len(argv):
            i += 1
            opts["coverage"] = argv[i]
        elif arg == "--script" and i + 1 < len(argv):
            i += 1
            opts["script"] = _abspath(argv[i])
        elif arg == "--wait-view" and i + 1 < len(argv):
            i += 1
            opts["wait_view"] = argv[i]
        elif arg == "--assert-text" and i + 1 < len(argv):
            i += 1
            opts["assert_text"] = argv[i]
        elif arg == "--sim-check":
            opts["sim_check"] = True
        elif arg == "--keep-interpreter":
            opts["keep_interpreter"] = True
        elif arg == "--reset-sd":
            opts["reset_sd"] = True
        elif arg == "--sd-profile" and i + 1 < len(argv):
            i += 1
            opts["sd_profile"] = argv[i]
        elif arg == "--record" and i + 1 < len(argv):
            i += 1
            opts["record"] = _abspath(argv[i])
        elif arg == "--help":
            print(
                "usage: micropython simulator/run.py [--viewer] [--viewer-dir DIR] [--sdl] [--headless] [--frames N] [--exit-after-frames N] [--speed auto|real|pico2w|fast|unlimited] [--fps N] [--network real|offline] [--bluetooth virtual|off] [--audio real|silent] [--keys a,b] [--keys-text TEXT] [--record FILE] [--open NAME] [--app NAME] [--game NAME] [--apps-source PATH] [--reset-sd] [--sd-profile clean|dev|media|network-fixtures] [--screenshot PATH] [--coverage apps|games|all] [--script FILE] [--wait-view NAME] [--assert-text TEXT] [--capabilities] [--sim-check] [--keep-interpreter]"
            )
            raise SystemExit
        else:
            print("Unknown argument:", arg)
            raise SystemExit
        i += 1
    return opts


def _mkdir_p(path):
    """Create a directory tree, ignoring existing directories."""
    parts = path.replace("\\", "/").split("/")
    current = "/" if path.startswith("/") else ""
    for part in parts:
        if not part:
            continue
        current = current + ("" if current.endswith("/") or not current else "/") + part
        try:
            os.mkdir(current)
        except OSError:
            pass


def _remove_tree(path):
    """Recursively delete a directory tree."""
    try:
        names = os.listdir(path)
    except OSError:
        try:
            os.remove(path)
        except OSError:
            pass
        return
    for name in names:
        child = path.rstrip("/") + "/" + name
        try:
            mode = os.stat(child)[0]
        except OSError:
            # os.stat() fails for a broken symlink.  Remove the link node so
            # --reset-sd can actually clear persistent simulator fixtures.
            try:
                os.remove(child)
            except OSError:
                pass
            continue
        if mode & 0x4000:
            _remove_tree(child)
        else:
            try:
                os.remove(child)
            except OSError:
                pass
    try:
        os.rmdir(path)
    except OSError:
        pass


def _safe_reset_sd(path):
    """Reset the SD card path, with safety guards."""
    target = _abspath(path)
    sim_default = THIS_DIR + "/sdcard"
    allowed = target == sim_default or target.startswith("/tmp/")
    if not allowed:
        print("--reset-sd refused unsafe path:", target)
        print(
            "Use the default simulator/sdcard or a path under /tmp for destructive reset."
        )
        raise SystemExit(2)
    if target in ("", "/", "/tmp", THIS_DIR, ROOT):
        print("--reset-sd refused root-like path:", target)
        raise SystemExit(2)
    _remove_tree(target)
    _mkdir_p(target)


def _run_main():
    """Execute the Picoware main.py entry point."""
    fatal_errors = []
    from picoware.system.view_manager import ViewManager

    original_alert = ViewManager.alert

    def main_alert(self, message, *args, **kwargs):
        # main.py now reports failures through the UI when a manager exists.
        if str(message).startswith("Critical Error:\n"):
            fatal_errors.append(str(message))
            builtins.print(message)
        return original_alert(self, message, *args, **kwargs)

    def main_print(*args, **kwargs):
        separator = kwargs.get("sep", " ")
        message = separator.join(str(arg) for arg in args)
        if message.startswith("Error occurred:"):
            fatal_errors.append(message)
        builtins.print(*args, **kwargs)

    namespace = {
        "__name__": "__sim_picoware_main__",
        "__file__": MICROPYTHON_DIR + "/main.py",
        "print": main_print,
    }
    with open(MICROPYTHON_DIR + "/main.py", "r") as handle:
        code = handle.read()
    exec(code, namespace)
    ViewManager.alert = main_alert
    try:
        result = namespace["main"]()
    except BaseException:
        if fatal_errors:
            raise RuntimeError(
                "Picoware main reported a fatal error: " + fatal_errors[-1]
            )
        raise
    finally:
        ViewManager.alert = original_alert
    if result is False:
        raise RuntimeError("Picoware main reported a fatal error")
    if fatal_errors:
        raise RuntimeError("Picoware main reported a fatal error: " + fatal_errors[-1])


def _install_view_tracking():
    """Report ViewManager transitions to the simulator harness."""
    import sim_runtime
    from picoware.system.view import View
    from picoware.system.view_manager import ViewManager

    if getattr(View, "_sim_view_tracking_installed", False):
        return

    # Native add, Back and Home can switch views entirely in C. Observe the
    # callbacks bound by View.__init__ instead of replacing native methods.
    original_start = View.__start
    original_stop = View.__stop

    def tracked_start(self, manager):
        started = original_start(self, manager)
        # A start callback may itself navigate to another view.
        if started and getattr(manager.current_view, "name", None) == self.name:
            sim_runtime.note_view(self.name)
        return started

    def tracked_stop(self, manager):
        original_stop(self, manager)
        if sim_runtime._current_view_name == self.name:
            sim_runtime.note_view("")

    def tracked_clear_views(self):
        # Cleanup drops the registry without invoking View.__stop.
        current = self.current_view
        result = super(ViewManager, self).clear_views()
        if current is not None and sim_runtime._current_view_name == current.name:
            sim_runtime.note_view("")
        return result

    ViewManager.clear_views = tracked_clear_views
    View.__start = tracked_start
    View.__stop = tracked_stop
    View._sim_view_tracking_installed = True


def _quote(path):
    """Shell-quote a path string."""
    return "'" + path.replace("'", "'\"'\"'") + "'"


def _interpreter_command():
    """Return the current MicroPython executable for child simulator runs."""
    executable = getattr(sys, "executable", "")
    return _quote(executable if executable else "micropython")


def _bootstrap_runtime(opts):
    """Make direct launches use the built native interpreter and a usable heap."""
    if opts["keep_interpreter"]:
        return
    executable = getattr(sys, "executable", "micropython")
    selected = executable
    if not _module_available("picoware_desktop", "native_modules"):
        build_dir = (
            os.getenv("PICOWARE_DESKTOP_BUILD_DIR")
            or ROOT + "/builds/MicroPython/desktop"
        )
        candidate = build_dir + "/micropython"
        try:
            if os.stat(candidate)[0] & 0o111:
                selected = candidate
        except OSError:
            pass
    heap = gc.mem_alloc() + gc.mem_free()
    if selected == executable and heap >= 8 * 1024 * 1024:
        return
    heap = max(heap, 16 * 1024 * 1024)
    if selected != executable:
        print("[sim] Using the built Picoware C++ interpreter")
    else:
        print("[sim] Restarting with a 16 MiB heap for simulator apps")
    sys.stdout.flush()
    command = _quote(selected) + " -X heapsize=" + str(heap)
    command += " " + " ".join(_quote(str(arg)) for arg in sys.argv)
    status = os.system(command)
    raise SystemExit((status >> 8) if (status & 255) == 0 else 128 + (status & 127))


def _module_available(name, attribute=""):
    """Return whether the selected interpreter supplies an optional module."""
    try:
        module = __import__(name)
        return not attribute or hasattr(module, attribute)
    except ImportError:
        return False


def _board_option(opts):
    """Return the selected simulator board as a quoted child-process option."""
    return " --board " + _quote(opts["board"])


def _board_supports_ghouls(board_name):
    """Match the firmware's board-gated built-in Ghouls game."""
    board = str(board_name).lower().replace("_", "-")
    wifi_boards = (
        "picocalc-picow",
        "picocalc-pico2w",
        "picocalc-esp32-p4",
        "picocalc-esp32p4",
        "picocalc-pimoroni-2w",
        "pimoroni-2w",
        "cardputer",
        "waveshare-2.06",
        "waveshare-2.06-esp32s3",
        "pancake",
        "waveshare-c5-3.5",
        "waveshare-c5-3-5",
        "v8",
        "pico-duo",
        "picoduo",
        "desktop",
        "unix",
    )
    return board in wifi_boards and board != "picocalc-picow"


def _file_exists(path):
    """Return True if the given path exists."""
    try:
        os.stat(path)
        return True
    except OSError:
        return False


def _is_newer(path, other):
    """Return True if path was modified after other."""
    try:
        return os.stat(path)[8] > os.stat(other)[8]
    except Exception:
        return True


def _json_escape(text):
    """Escape a string for inclusion in JSON."""
    text = str(text)
    text = text.replace("\\", "\\\\")
    text = text.replace('"', '\\"')
    text = text.replace("\n", "\\n")
    text = text.replace("\r", "\\r")
    text = text.replace("\t", "\\t")
    return text


def _list_py_entries(path):
    """Return sorted list of .py module names in a directory."""
    try:
        files = os.listdir(path)
    except OSError:
        return []
    out = []
    for item in files:
        if item.startswith(".") or item == "__init__.py":
            continue
        if item.endswith(".py"):
            out.append(item[:-3])
    out.sort()
    return out


def _write_coverage_report(path, mode, rows):
    """Write a JSON coverage report to disk."""
    _mkdir_p(_dirname(path))
    passed = 0
    failed = 0
    skipped = 0
    with open(path, "w") as handle:
        handle.write('{"mode":"' + _json_escape(mode) + '","results":[')
        first = True
        for row in rows:
            status = row[2]
            if status == "pass":
                passed += 1
            elif status == "fail":
                failed += 1
            else:
                skipped += 1
            if not first:
                handle.write(",")
            first = False
            handle.write(
                '{"kind":"'
                + _json_escape(row[0])
                + '","name":"'
                + _json_escape(row[1])
                + '","status":"'
                + _json_escape(row[2])
                + '","reason":"'
                + _json_escape(row[3])
                + '","log":"'
                + _json_escape(row[4])
                + '"}'
            )
        handle.write(
            '],"summary":{"pass":%d,"fail":%d,"skipped":%d}}'
            % (passed, failed, skipped)
        )
    print("coverage", mode, "pass", passed, "fail", failed, "skipped", skipped)
    print("report", path)


def _run_coverage(opts):
    """Run headless coverage sweep over apps and games."""
    mode = opts["coverage"].lower()
    if mode not in ("apps", "games", "all"):
        print("--coverage expects apps, games, or all")
        raise SystemExit
    report_dir = opts["sd"] + "/sim_reports"
    _mkdir_p(report_dir)
    rows = []
    entries = []
    if mode in ("apps", "all"):
        for name in _list_py_entries(opts["apps_source"]):
            entries.append(("app", name))
    if mode in ("games", "all"):
        if _board_supports_ghouls(opts["board"]):
            entries.append(("game", "Ghouls"))
            entries.append(("game", "PicoGTA"))
        for name in _list_py_entries(opts["apps_source"] + "/games"):
            entries.append(("game", name))
    if not entries:
        rows.append(("coverage", mode, "skipped", "no entries found", ""))
    for kind, name in entries:
        view_name = name
        if kind == "game" and name == "Ghouls":
            view_name = "game_ghouls"
        elif kind == "game" and name == "PicoGTA":
            view_name = "game_pico_gta"
        safe = (kind + "-" + name).replace("/", "_").replace(" ", "_")
        log_path = report_dir + "/" + safe + ".log"
        cmd = (
            _interpreter_command()
            + " "
            + _quote(THIS_DIR + "/run.py")
            + " --headless --frames 220 --audio silent --network offline --sd "
            + _quote(opts["sd"])
            + " --apps-source "
            + _quote(opts["apps_source"])
            + _board_option(opts)
            + (" --app " if kind == "app" else " --game ")
            + _quote(name)
            # Calculator waits for a key on the controls screen before start returns.
            + (" --keys enter" if kind == "app" and name == "Calculator" else "")
            + " --wait-view "
            + _quote(view_name)
            + " >"
            + _quote(log_path)
            + " 2>&1"
        )
        status = os.system(cmd)
        if status == 0:
            rows.append((kind, name, "pass", "", log_path))
            print("[coverage:pass]", kind, name)
        else:
            rows.append(
                (kind, name, "fail", "child run exited " + str(status), log_path)
            )
            print("[coverage:fail]", kind, name, status)
    _write_coverage_report(report_dir + "/coverage-" + mode + ".json", mode, rows)
    if any(row[2] == "fail" for row in rows):
        raise SystemExit(1)


def _build_native(target, check=False):
    """Build a native simulator helper via build.sh."""
    cmd = "sh " + _quote(THIS_DIR + "/build.sh")
    if check:
        cmd += " --check"
    cmd += " " + _quote(target)
    return os.system(cmd) == 0


def _run_sim_check(opts):
    """Run the simulator self-check suite."""
    board_name = str(opts["board"]).lower().replace("_", "-")
    if board_name in ("desktop", "unix"):
        _run_desktop_native_check(opts)
        _run_mjs_check(opts)
    _run_mjs_display_size_check()
    _run_mjs_lifecycle_check()
    _run_ble_http_parity_check()
    _run_library_route_check()
    _run_stale_app_link_check(opts)
    _run_c_parity_check(opts)
    _run_ir_parity_check()
    _run_cardputer_grove_check()
    _run_duplicate_app_link_check(opts)
    _seed_mmbasic_parity_fixture(opts)
    commands = (
        "sh " + _quote(THIS_DIR + "/build.sh") + " --check",
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --app fuel_log --wait-view fuel_log --frames 220 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --app Calculator --keys enter --wait-view Calculator --frames 160 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --open Agent --wait-view agent --frames 220 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --open System --wait-view system --frames 220 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --open MMBasic --wait-view mmbasic --keys enter --assert-text "
        + _quote("MMBasic 6.03")
        + " --frames 300 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --app Forecast --wait-view Forecast --frames 220 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --app MicroBrowser --wait-view MicroBrowser --frames 220 --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"])
        + _board_option(opts),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board pancake --app keyboard-simple --frames 40 --wait-view keyboard-simple --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board picocalc-esp32-p4 --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board waveshare-1.69-rp2350 --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board waveshare-2.06 --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board crowpanel --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board v8 --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board waveshare-c5-3.5 --frames 30 --wait-view desktop_view --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --board flipper-zero --app Calculator --keys enter --frames 40 --wait-view Calculator --audio silent --network offline --sd "
        + _quote(opts["sd"])
        + " --apps-source "
        + _quote(opts["apps_source"]),
    )
    if not _module_available("mmbasic", "MMBasic"):
        commands = tuple(
            command for command in commands if "--open MMBasic " not in command
        )
        print("[sim-check:skip] MMBasic native module unavailable in this interpreter")
    for cmd in commands:
        status = os.system(cmd)
        if status != 0:
            print("[sim-check:fail]", cmd, status)
            raise SystemExit(1)
    _run_keyboard_background_check()
    _run_lcd_parity_check()
    _run_flipper_keyboard_preview_check()
    _run_uart_parity_check()
    _run_engine_parity_check()
    _run_texture_parity_check()
    _run_billboard_parity_check()
    _run_board_parity_check()
    _run_font_parity_check()
    _run_scripts_fixture_check(opts)
    _run_touch_check()
    _run_gpio_buttons_check()
    _run_waveshare_169_check()
    _run_v8_battery_check()
    _run_flipper_battery_check()
    _run_log_storage_check(opts)
    _run_audio_shutdown_check()
    _run_circular_choice_check()
    _run_fatal_exit_check(opts)
    if board_name not in ("desktop", "unix"):
        _run_mjs_check(opts)
    if board_name in ("desktop", "unix", "pimoroni-2w") or board_name.startswith(
        "picocalc-"
    ):
        _run_view_manager_input_check(opts)
    _run_cleanup_parity_check(opts)
    from task_checks import (
        check_app_tasks,
        check_fixture_socket,
        check_scheduler,
        check_websocket,
    )

    check_scheduler()
    check_app_tasks()
    check_fixture_socket()
    check_websocket()
    print("[sim-check:pass]")


def _run_view_manager_input_check(opts):
    """Exercise cached view input using the real Input and native host bridge."""
    import sim_runtime
    from picoware.system.view_manager import ViewManager
    from picoware.system.view import View
    from picoware.system.buttons import (
        BUTTON_A,
        BUTTON_UP,
        BUTTON_DOWN,
        BUTTON_CENTER,
        BUTTON_BACK,
    )

    sim_runtime.configure(
        ROOT,
        opts["sd"],
        opts["apps_source"],
        1,
        opts["board"],
        0,
        True,
        False,
        False,
        False,
        "",
        _network_mode="offline",
        _audio_mode="silent",
    )

    class CheckedManager(ViewManager):
        def alert(self, message, back=False):
            raise RuntimeError("view input callback failed: " + str(message))

    _install_view_tracking()
    manager = CheckedManager()
    observed = []

    def parent_run(vm):
        observed.append(("parent", vm.button, vm.button))
        if vm.button == BUTTON_CENTER:
            vm.switch_to("input_child")

    def child_run(vm):
        observed.append(("child", vm.button, vm.button))
        if vm.button == BUTTON_BACK:
            vm.back()

    def frame(expected_view, expected_button):
        before = len(observed)
        manager.run()
        assert len(observed) == before + 1, "a frame must run exactly one view"
        assert observed[-1] == (
            expected_view,
            expected_button,
            expected_button,
        ), observed[-1]
        assert manager.button == -1, "cached button leaked beyond the frame"
        assert not manager.input_manager.was_capitalized, "Input was not reset"

    try:
        manager.add(View("input_parent", parent_run, lambda vm: True, None), True)
        assert sim_runtime._current_view_name == "input_parent"
        manager.add(View("input_child", child_run, lambda vm: True, None))
        frame("parent", -1)
        sim_runtime.push_key(ord("A"))
        frame("parent", BUTTON_A)
        # Repeated reads must not consume the following queued key.
        sim_runtime.push_key(181)
        sim_runtime.push_key(182)
        frame("parent", BUTTON_UP)
        frame("parent", BUTTON_DOWN)
        for _ in range(10):
            frame("parent", -1)
        # Repeat events are distinct presses, not discarded duplicates.
        for _ in range(5):
            sim_runtime.push_key(181)
            frame("parent", BUTTON_UP)
        sim_runtime.push_key(13)
        frame("parent", BUTTON_CENTER)
        assert manager._current_view.name == "input_child"
        assert sim_runtime._current_view_name == "input_child"
        frame("child", -1)
        sim_runtime.enqueue_key_names("back")
        frame("child", BUTTON_BACK)
        assert manager._current_view.name == "input_parent"
        assert sim_runtime._current_view_name == "input_parent"
        frame("parent", -1)

        # A failed start must never satisfy --wait-view, even momentarily.
        sim_runtime.set_script_expectations("failed_start")
        try:
            assert manager.add(View("failed_start", None, lambda vm: False, None), True)
            assert not sim_runtime._seen_wait_view
            assert sim_runtime._current_view_name == "input_parent"
        finally:
            sim_runtime.set_script_expectations()

        from picoware.gui.text_editor import TextEditor

        editor = TextEditor(manager)
        manager.add(
            View(
                "input_editor", lambda vm: editor.run(vm.button), lambda vm: True, None
            ),
            True,
        )
        # An existing SD profile may select Escape for Back.
        backspace_edits = manager._back_button != BUTTON_BACK
        for key, expected in (
            (97, "a"),
            (32, "a "),
            (98, "a b"),
            (8, "a " if backspace_edits else "a b"),
            (0xD4, "a" if backspace_edits else "a "),
        ):
            sim_runtime.push_key(key)
            manager.run()
            assert editor.current_text == expected, (key, editor.current_text, expected)

        sim_runtime.enqueue_key_names("home")
        manager.run()
        assert sim_runtime._current_view_name == "input_parent"
        assert manager._stack_depth == 0

        # A foreign DEVICE_ID scales the first frame and is restored on Back.
        import picoware_boards as boards

        draw = manager.draw
        states = []

        def scaled_start(vm):
            states.append((draw.scale_set, draw.scale_position))
            draw._clear(0)
            draw._fill_rectangle(120, 140, 24, 28, 0xFFFF)
            return True

        def scaled_stop(vm):
            states.append((draw.scale_set, draw.scale_position))

        assert manager.add(
            View(
                "scaled", None, scaled_start, scaled_stop, boards.BOARD_WAVESHARE_1_69_RP2350
            ),
            True,
        )
        assert draw._get_pixel(160, 160) == 0xFFFF
        assert draw._get_pixel(191, 191) == 0xFFFF
        assert draw._get_pixel(192, 192) == 0
        assert manager.add(View("unscaled", None, lambda vm: True, None), True)
        assert not draw.scale_set and not draw.scale_position
        manager.back()
        assert states == [(True, True), (False, False), (True, True)]
        manager.back()
        assert not draw.scale_set and not draw.scale_position
        for device in (boards.BOARD_WAVESHARE_1_43_RP2350, boards.BOARD_WAVESHARE_2_06):
            width, height = boards.get_display_size(device)
            assert manager.add(View("scale_" + str(device), None, lambda vm: True, None, device), True)
            draw._clear(0)
            draw._fill_rectangle(0, 0, width, height, 0xFFFF)
            assert draw._get_pixel(319, 319) == 0xFFFF
            draw._clear(0)
            draw._pixel(width // 2, height // 2, 0xFFFF)
            assert draw._get_pixel(160, 160) == 0xFFFF
            manager.back()
        assert manager.add(View("unknown", None, lambda vm: True, None, 255), True)
        assert not draw.scale_set and not draw.scale_position
        draw._pixel(0, 0, 0xFFFF)
        assert draw._get_pixel(0, 0) == 0xFFFF
        manager.back()
        audio = manager.audio
    finally:
        manager.__cleanup()
        gc.collect()
    if audio is not None:
        assert not audio.initialized
        for method, args, error in (
            (audio.play_wav, ("missing.wav",), RuntimeError),
            (audio.play_mp3, ("missing.mp3",), TypeError),
            (audio.play_note, (None,), TypeError),
            (audio.play_song, (None,), TypeError),
            (audio.set_volume, (50,), TypeError),
            (audio.seek, (0,), TypeError),
            (audio.stop, (), TypeError),
            (audio.deinit, (), TypeError),
        ):
            try:
                method(*args)
            except error as exc:
                assert str(exc) == "Audio not initialized"
            else:
                raise AssertionError("deinitialized audio accepted an operation")
            assert not audio.initialized and not audio.is_playing
    assert not sim_runtime._current_view_name, "cleanup retained the tracked view"
    print(
        "[sim-check:ok] ViewManager input, Back/Home, failed starts, view tracking, DEVICE_ID scaling and audio cleanup"
    )


def _run_cleanup_parity_check(opts):
    """Exercise real manager teardown and recreation, including lazy keyboard."""
    import sim_runtime
    import picoware_keyboard
    from picoware.system.view_manager import ViewManager
    from picoware.system.view import View

    sim_runtime.configure(
        ROOT,
        opts["sd"],
        opts["apps_source"],
        1,
        opts["board"],
        0,
        True,
        False,
        False,
        False,
        "",
        _network_mode="offline",
        _audio_mode="silent",
    )
    for view_count in range(ViewManager.MAX_VIEWS + 1):
        manager = ViewManager()
        keyboard = manager.keyboard
        display = manager.draw
        for index in range(view_count):
            name = "cleanup_probe_" + str(index)
            assert manager.add(View(name, None, lambda vm: True, None), True)
        assert manager._stack_depth == min(
            max(0, view_count - 1), manager.MAX_STACK_SIZE
        )
        manager.__cleanup()
        assert len(manager.views) == manager.MAX_VIEWS
        assert all(view is None for view in manager.views)
        assert manager._stack_depth == 0
        assert all(
            view is None for view in manager.view_stack
        ), "cleanup retained a stacked view"
        for field in (
            "_keyboard",
            "_draw",
            "_input_manager",
            "_app_loader",
            "_storage",
            "_wifi",
            "_time",
            "_timer",
            "_battery",
        ):
            assert getattr(manager, field) is None, field
        assert not display._initialized
        assert sim_runtime.get_lcd() is None
        assert sim_runtime._key_callback is None
        assert not picoware_keyboard._initialized
        manager.__cleanup()
        assert len(manager.views) == manager.MAX_VIEWS
        assert all(view is None for view in manager.views)
        assert manager._stack_depth == 0
        assert all(
            view is None for view in manager.view_stack
        ), "cleanup retained a stacked view"
        del keyboard, display, manager
        gc.collect()
    print(
        "[sim-check:ok] ViewManager cleanup for 0..MAX_VIEWS, navigation stack, repeated cleanup, and recreation"
    )


def _run_cardputer_grove_check():
    """Check the shared Grove ADC against injected GPIO1 samples."""
    from machine import ADC
    import cardputer_battery

    original = ADC._values.get(1)
    percentage = cardputer_battery.get_percentage()
    try:
        for sample, expected in ((0, 0), (32768, 2048), (65535, 4095)):
            ADC.set_value(1, sample)
            assert cardputer_battery.read_grove_adc() == expected
            assert cardputer_battery.get_percentage() == percentage
    finally:
        if original is None:
            ADC._values.pop(1, None)
        else:
            ADC.set_value(1, original)
    print("[sim-check:ok] Cardputer Grove ADC range and battery independence")


def _run_desktop_native_check(opts):
    """Exercise the compiled Desktop MMBasic module and its host bridge."""
    try:
        import picoware_desktop
    except ImportError:
        raise RuntimeError(
            "sim-check requires the Desktop interpreter; "
            "run sh tools/run-micropython-desktop.sh --sim-check"
        )

    if picoware_desktop.BOARD_ID != 15:
        raise RuntimeError("Desktop interpreter board ID mismatch")
    expected_modules = (
        "auto_complete",
        "c",
        "engine",
        "font",
        "ghouls",
        "input_mp",
        "mjs",
        "mmbasic",
        "pico_gta",
        "response",
        "sim_raster",
        "video",
        "view",
        "view_manager",
        "vector",
        "vt",
    )
    if picoware_desktop.native_modules() != expected_modules:
        raise RuntimeError("Desktop interpreter native module set mismatch")

    for name in expected_modules:
        __import__(name)

    import auto_complete
    import font
    import lcd
    import mmbasic
    import response
    import sd_mp
    import sim_runtime
    import vector

    completion = auto_complete.AutoComplete()
    if not completion.add_word("desktop"):
        raise RuntimeError("native AutoComplete rejected a word")
    if completion.search("desk") != ("desktop",):
        raise RuntimeError("native AutoComplete search mismatch")
    font_size = font.FontSize(2)
    if font_size.spacing != 1:
        raise RuntimeError("native FontSize spacing mismatch")
    font_size.set_size(0)
    if font_size.size != 0:
        raise RuntimeError("native FontSize setter mismatch")
    native_response = response.Response()
    native_response.set_status_code(200)
    native_response.set_content(b"ok")
    if native_response.status_code != 200 or native_response.content != b"ok":
        raise RuntimeError("native Response state mismatch")
    native_vector = vector.Vector(1, 2, 3, True)
    if (native_vector.x, native_vector.y, native_vector.z) != (1, 2, 3):
        raise RuntimeError("native Vector state mismatch")

    original_headless = sim_runtime.headless
    original_lcd = sim_runtime.get_lcd()
    original_sd_root = sim_runtime.sd_root
    original_root = sim_runtime.root
    path = "sim_reports/mmbasic-native.bas"
    try:
        sim_runtime.headless = True
        sim_runtime.sd_root = opts["sd"]
        sim_runtime.root = ROOT
        sim_runtime._link_assets()
        display = lcd.LCD()
        # TextEditor (including the REPL) inherits this native widget without
        # attaching a Draw wrapper. Setting its prompt must reach the LCD.
        from textbox import TextBox

        textbox = TextBox(0, 40, display.width, 40, 10, 0xFFFF, 0)
        textbox.set_text(">>> ")
        assert sim_runtime._recent_text[-1] == ">>> " and any(display._buffer)

        engine = mmbasic.MMBasic(0xFFFF, 0, 0x07E0, 320, 320, 8, 8, 0, 0)
        if engine._start():
            raise RuntimeError("native MMBasic accepted an empty start")
        if not engine._start(source='PRINT "Desktop native"\nEND'):
            raise RuntimeError("native MMBasic rejected source input")
        if engine.has_graphics:
            raise RuntimeError("native MMBasic misclassified console source")
        if engine.tick(5) != (1, "", 0):
            raise RuntimeError("native MMBasic END status mismatch")

        sd_mp.write(path, b'CLS\nDO WHILE INKEY$ = "": LOOP\n')
        source = sd_mp.read(path, 0, 0)
        try:
            source = source.decode("utf-8")
        except AttributeError:
            source = str(source, "utf-8")
        engine = mmbasic.MMBasic(0xFFFF, 0, 0x07E0, 320, 320, 8, 8, 0, 0)
        if not engine._start(source=source):
            raise RuntimeError("native MMBasic rejected simulated SD input")
        if engine.tick(5) != (0, "", 0) or not engine.has_graphics:
            raise RuntimeError("native MMBasic graphics/input state mismatch")
        engine.feed_char("x")
        if engine.tick(5) != (1, "", 0):
            raise RuntimeError("native MMBasic input completion mismatch")
        engine.render(True)

        # Exercise native method lookup, city rendering, and repeated teardown.
        from pico_gta import PicoGTA
        import sim_input
        from engine import Image, Sprite3D

        # The player now loads a bundled mesh through native SD storage.
        mesh = "picoware/apps/games/pico_gta/assets/woman.sprite3d"
        sprite = Sprite3D(False, True)
        assert sprite.from_path(mesh, False)
        # Triangle 51 starts the second 2040-byte read. Check the last
        # partial chunk too, against the independently read SD records.
        import ustruct

        assert sprite.triangle_count == sd_mp.get_file_size(mesh) // 40 > 51
        for index in (51, sprite.triangle_count - 1, 0):
            triangle = sprite.get_triangle(index)
            expected = ustruct.unpack("<3f", sd_mp.read(mesh, index * 40, 12))
            assert (triangle.x1, triangle.y1, triangle.z1) == expected
        assert sprite.open_storage("/sd/" + mesh)
        shared = Sprite3D(False, True)
        assert shared.share_storage_file(sprite)
        shared.clear_triangles()
        image = Image(vector.Vector(2, 2), True)
        assert not image.open_storage(mesh + ".missing")
        assert image.open_storage("/sdcard/" + mesh, 2)
        gc.collect()
        image.__del__()
        del sprite, shared, image
        gc.collect()

        # Re-reserving one triangle at a time exhausts PSRAM far below the cap.
        grown = Sprite3D(True)
        for index in range(2000):
            x = float(index % 100)
            assert grown.add_triangle(x, 0.0, 0.0, x + 1.0, 0.0, 0.0, x, 1.0, 0.0)
        assert grown.triangle_count == 2000
        assert grown.get_triangle(1999).x2 == 100.0
        del grown
        gc.collect()

        from input_mp import Input as NativeInput
        from picoware.system.buttons import BUTTON_CENTER, BUTTON_UP

        for _ in range(2):
            keyboard = NativeInput()
            try:
                assert keyboard.get_input() == -1
                sim_runtime.push_key(0)
                assert keyboard.get_input() == 0
                sim_runtime.push_key(181)
                assert keyboard.get_last_button() == BUTTON_UP
                sim_runtime.push_key(13)
                assert keyboard.get_last_button() == BUTTON_CENTER
                assert keyboard.get_last_button() == -1
                before = sim_runtime.loop_count
                keyboard.get_input()
                assert sim_runtime.loop_count > before
            finally:
                keyboard.deinit()
                keyboard.deinit()
            del keyboard
            gc.collect()
        sim_input.init()

        from gameboy import GameBoy
        import cardputer_keyboard
        from picoware.system.buttons import BUTTON_BACK, BUTTON_BACKSPACE, BUTTON_ESCAPE

        # Exercise the same native key mapping used by firmware GameBoy,
        # without launching a ROM/helper for this input contract check.
        for back_button, raw_back in ((BUTTON_BACK, 8), (BUTTON_ESCAPE, 177)):
            keyboard = NativeInput(back_button)
            gameboy = GameBoy()
            try:
                assert keyboard.key_to_button(BUTTON_BACK) == BUTTON_BACK
                assert keyboard.key_to_button(8) == (
                    BUTTON_BACK if back_button == BUTTON_BACK else BUTTON_BACKSPACE
                )
                gameboy.running = True
                for raw, expected in (
                    (181, 0),
                    (182, 1),
                    (183, 2),
                    (180, 3),
                    (93, 59),
                    (91, 58),
                    (45, 54),
                    (61, 57),
                ):
                    sim_runtime.push_key(raw)
                    assert gameboy.run() is None
                    assert gameboy.last_button == expected
                sim_runtime.push_key(raw_back)
                assert gameboy.run() is None
                assert not gameboy.running
                assert cardputer_keyboard.get_key_nonblocking() == -1
            finally:
                gameboy.stop()
                keyboard.deinit()
            del gameboy, keyboard
            gc.collect()
        sim_input.init()

        from ghouls import Ghouls

        for cycle in range(2):
            if cycle:
                # Cleanup must also be allocation-free when the silent
                # storage/audio bridge was already imported.
                __import__("sim_ghouls")
            game = Ghouls("simulator", "offline-test", False)
            try:
                assert game.is_active
                assert not hasattr(game, "update_input")
                assert not hasattr(game, "update_draw")
                assert game.run() is None
                sim_runtime.enqueue_key_names("back")
                assert game.run() is None
                assert not game.is_active
                if cycle:
                    import http

                    http._last_response = object()
                    http._last_error = "old request"
                    game.__del__()
                    assert http._last_response is None and not http.http_last_error()
                    for name in ("run", "is_active", "__del__"):
                        assert not hasattr(game, name)
            finally:
                del game
                gc.collect()
        sim_input.init()

        for _ in range(2):
            city = PicoGTA("simulator", "offline-test")
            try:
                assert city.is_active
                city.run()
                title = bytes(sim_runtime.get_lcd()._buffer)
                sim_runtime.push_key(13)
                city.run()
                # Live traffic lights must retain their shared texture sources.
                gc.collect()
                sim_runtime.push_key(181)
                city.run()
                assert bytes(sim_runtime.get_lcd()._buffer) != title
                # Open the in-game menu, wrap up to Exit and confirm.
                for raw in (sim_runtime.KEY_NAMES["back"], 181, 13):
                    assert city.is_active
                    sim_runtime.push_key(raw)
                    city.run()
                assert not city.is_active
            finally:
                city.__del__()
                for name in ("run", "is_active", "__del__"):
                    assert not hasattr(city, name)
            del city
            gc.collect()

        _check_game_services()
        gc.collect()
    finally:
        sd_mp.remove(path)
        sim_runtime.set_lcd(original_lcd)
        sim_runtime.sd_root = original_sd_root
        sim_runtime.root = original_root
        sim_runtime.headless = original_headless
        gc.collect()
    print(
        "[sim-check:ok] Desktop native logic, MMBasic, SD streaming, game audio, HTTP cleanup, Ghouls and PicoGTA"
    )


def _check_game_services():
    """Exercise native finalisers while Python scheduler dispatch is locked."""
    import http
    import micropython
    import sim_ghouls
    import sim_runtime
    import time
    from engine import Game
    from ghouls import Ghouls
    from vector import Vector

    wav = "picoware/apps/games/pico_gta/assets/menu-click.wav"
    active = Game("sound-parity", Vector(10, 10, 10))
    sound = active.sound
    completed = []

    class Client:
        closed = False

        def close(self):
            self.closed = True

    def old_game(client):
        game = Game("old", Vector(10, 10, 10))
        ghouls = Ghouls("simulator", "offline-test", False)
        game.sound.play_wav(wav)
        http._http = client
        assert http.http_send_request("https://example.com/old")
        assert ghouls.is_active and sim_ghouls._audio.is_playing

    def trigger(replace):
        client = Client()
        old_game(client)
        if not replace:
            for i in range(256):
                try:
                    micropython.schedule(bool, i)
                except RuntimeError:
                    break
            else:
                raise AssertionError("could not fill scheduler queue")
        gc.collect()
        if replace:
            assert http.http_send_request("https://example.com/new")
            sound.play_wav(wav)
        completed.append(client)

    old_audio, old_network = sim_runtime.audio_mode, sim_runtime.network_mode
    try:
        sim_runtime.audio_mode = "silent"
        sim_runtime.network_mode = "offline"
        for replace in (True, False):
            micropython.schedule(trigger, replace)
            for _ in range(16):
                time.sleep_ms(0)
            assert completed.pop().closed
            assert bool(http.http_get_http_response()) == replace
            assert sim_ghouls._audio.is_playing == replace
            sound.stop()
            assert not sim_ghouls._audio.is_playing
            http.http_deinit()

        sim_runtime.audio_mode = "real"
        for _ in range(3):
            start = time.ticks_ms()
            sound.play_note(440, 440, 20)
            assert time.ticks_diff(time.ticks_ms(), start) >= 20
            assert not sim_ghouls._temporary and not sim_ghouls._audio.is_playing
    finally:
        sim_runtime.audio_mode, sim_runtime.network_mode = old_audio, old_network
        sound.stop()
        http.http_deinit()


def _run_c_parity_check(opts):
    """Execute the bundled C programs and check their observable effects."""
    if not _module_available("c", "C"):
        print("[sim-check:skip] native C module unavailable in this interpreter")
        return

    import c
    import lcd
    import sd_mp
    import sim_runtime
    from input_mp import Input
    from time import ticks_diff, ticks_ms

    engine = c.C()
    if os.system('test "$(uname -sm)" = "Linux x86_64"') != 0:
        print("[sim-check:skip] Desktop C execution check requires x86-64 Linux")
        return
    old_root = sim_runtime.root
    old_sd = sim_runtime.sd_root
    old_lcd = sim_runtime.get_lcd()
    old_headless = sim_runtime.headless
    # Keep generated sources and storage.c's output off the user's SD.
    _mkdir_p(opts["sd"])
    scratch = opts["sd"] + "/c-check-" + os.urandom(8).hex()
    os.mkdir(scratch)
    try:
        sim_runtime.root = ROOT
        sim_runtime.sd_root = scratch
        sim_runtime.headless = True
        sim_runtime._link_c_files()
        display = lcd.LCD()
        assert engine.is_initialized
        assert engine.run("int main(){ return 7; }") == 7
        assert engine.run("int main(){ return ; broken syntax }") != 0
        assert engine.run("int main(){ return 6 * 7; }") == 42
        assert engine.run("int main(){ float a=1.5f; float b=2.5f; return (int)(a+b); }") == 4
        assert engine.run("int main(){ float a=1.0f; float a=2.0F; return 0; }") == -1
        assert engine.run("int main(){ int a=6, b=3, shift=0; return (a|b)>>shift; }") == 7

        # C.exec compiles the files in the supplied order as one source.
        paths = ["values.c", "helper.c", "main.c"]
        sd_mp.write(paths[0], "#define FACTOR 6\n")
        sd_mp.write(paths[1], "int scale(int n){ return FACTOR * n; }\n")
        sd_mp.write(paths[2], "int main(){ return scale(7); }\n")
        assert engine.exec(paths) == 42
        try:
            engine.exec([paths[0], "missing.c", paths[2]])
        except OSError:
            pass
        else:
            raise AssertionError("C.exec accepted a missing source file")
        assert engine.exec(tuple(paths)) == 42

        frames = sim_runtime.frame_count
        assert engine.exec("picoware/c/hello.c") == 0
        assert sim_runtime.frame_count - frames == 180
        assert any(display._buffer)
        assert "Hello Picoware" in sim_runtime._recent_text

        keyboard = Input()
        try:
            for key in (ord("A"), ord("b"), 13, 0xB5, 0xD4, ord("A"), ord("A")):
                sim_runtime.push_key(key)
            source = """
                int main() {
                    int caps, button;
                    char c;
                    input_get(&caps, &button, &c);
                    if (caps != 1 || button != 7 || c != 'A') return 1;
                    if (input_get_char(&caps) != 'b' || caps != 0) return 2;
                    if (input_get_button() != 4) return 3;
                    if (input_get_char(0) != 0xB5) return 4;
                    if (input_get_char(&caps) != 0xD4 || caps != 0) return 5;
                    // Overlapping outputs are written in caps, char, button order.
                    input_get(&caps, 0, (char *)&caps);
                    if (caps != 'A') return 6;
                    input_get(&button, &button, (char *)&button);
                    if (button != 7) return 7;
                    if (input_get_char(0) != 255) return 8;
                    if (input_get_button() != -1) return 9;
                    return 0;
                }
            """
            result = engine.run(source)
            assert result == 0, ("C input check failed", result)

            result = engine.run("""
                int main() {
                    int start = time_ms();
                    delay_ms(10);
                    if (time_ms() - start < 9) return 1;
                    char *buf = (char *)malloc(64);
                    if (!buf) return 2;
                    int n = sprintf(buf, "%s %04d %.1f %% %c", "test", 42, 1.5, 'Z');
                    if (n != 17) return 3;
                    lcd_text(0, 0, buf, 0xFFFF);
                    if (printf("%s", buf) != n) return 4;
                    if (sprintf(buf, "%n", &n) != -1 || n != 17) return 5;
                    n = sprintf(buf, "%.*f|%*d|%ld|%p", 2, 1.25, -4, 42, -7, (char *)0x12AB);
                    if (n != 21) return 6;
                    lcd_text(0, 0, buf, 0xFFFF);
                    if (sprintf(buf, "%*.*f", 6, 2, 1.25) != 6) return 7;
                    if (sprintf(buf, "%*d", 100000, 1) != -1) return 8;
                    if (sprintf(buf, "%.*f", 1.5, 1.25) != -1) return 9;
                    free(buf);
                    return 0;
                }
            """)
            assert result == 0, ("C timing/formatting check failed", result)
            assert "test 0042 1.5 % Z" in sim_runtime._recent_text
            assert "1.25|42  |-7|000012AB" in sim_runtime._recent_text

            # Both examples finish their current frame after reading Back.
            frames = sim_runtime.frame_count
            sim_runtime.push_key(8)
            assert engine.exec("picoware/c/fps.c") == 0
            assert sim_runtime.frame_count == frames + 1
            text = sim_runtime._recent_text[-1]
            assert text.startswith("Frames per second ") and float(text.split()[-1]) >= 0
            sim_runtime.push_key(8)
            assert engine.exec("picoware/c/fire-effect.c") == 0
            assert any(display._buffer)
        finally:
            keyboard.deinit()

        start = ticks_ms()
        assert engine.exec("picoware/c/storage.c") == 0
        assert ticks_diff(ticks_ms(), start) >= 990, "storage.c skipped delay_ms"
        assert sd_mp.read("c-test.txt") == b"Hello, World!"
        assert "File created and written successfully." in sim_runtime._recent_text
        assert engine.exec("picoware/c/storage.c") == 0
        assert "Hello, World!" in sim_runtime._recent_text
    finally:
        _remove_tree(scratch)
        sim_runtime.set_lcd(old_lcd)
        sim_runtime.headless = old_headless
        sim_runtime.root = old_root
        sim_runtime.sd_root = old_sd
        gc.collect()
    print("[sim-check:ok] C return values, multi-file execution, LCD, input, timing, formatting, FPS, fire and SD readback")


def _run_ir_parity_check():
    """Exercise the simulator's real IR timer waveform and board pins."""
    import sim_runtime

    from picoware.system import boards

    old_board = sim_runtime.board
    old_board_id = boards.BOARD_ID
    try:
        sim_runtime.board = "cardputer"
        boards.BOARD_ID = boards.BOARD_CARDPUTER
        from picoware.system.infrared import (
            InfraredTransmitter,
            Signal,
            _default_rx_pin,
            _default_tx_pin,
        )

        tx_pin = _default_tx_pin()
        if getattr(tx_pin, "id", None) != 44:
            raise RuntimeError("simulator Cardputer IR TX pin mismatch")
        signal = Signal(
            {
                "name": "simulator",
                "type": "raw",
                "frequency": "38000",
                "duty_cycle": "0.33",
                "data": "9000 4500 560 560",
            }
        )
        sim_runtime.clear_ir_waveform()
        InfraredTransmitter(tx_pin).send(signal)
        waveform = sim_runtime.get_ir_waveform()
        if len(waveform) < 4:
            raise RuntimeError("simulator IR waveform is incomplete")
        first = waveform[0]
        if (
            first["duration_us"] != 9000
            or not first["mark"]
            or first["frequency"] != 38000
        ):
            raise RuntimeError("simulator IR waveform does not match raw signal")

        sim_runtime.board = "flipper-zero"
        boards.BOARD_ID = boards.BOARD_FLIPPER_ZERO
        rx_pin = _default_rx_pin()
        if getattr(rx_pin, "id", None) != "IR_RX":
            raise RuntimeError("simulator Flipper IR RX pin mismatch")
    finally:
        sim_runtime.board = old_board
        boards.BOARD_ID = old_board_id
    print("[sim-check:ok] infrared timer waveform and board pins")


def _seed_mmbasic_parity_fixture(opts):
    """Use a bounded MMBasic fixture instead of the long-running clock demo."""
    path = opts["sd"] + "/picoware/mmbasic/00_simulator_parity.bas"
    _mkdir_p(opts["sd"] + "/picoware/mmbasic")
    with open(path, "w") as handle:
        handle.write('PRINT "Simulator parity"\nEND\n')


def _run_library_route_check():
    """Keep simulator --open routes synchronized with the Library menu."""
    import sim_runtime

    source = MICROPYTHON_DIR + "/picoware/applications/library.py"
    marker = '_library.add_item("'
    items = []
    with open(source, "r") as handle:
        for line in handle:
            if marker not in line:
                continue
            label = line.split(marker, 1)[1].split('"', 1)[0]
            items.append(label)

    if not items:
        raise RuntimeError("simulator Library route check found no menu items")
    for index, label in enumerate(items):
        actual = sim_runtime.LIBRARY_ITEMS.get(label.lower())
        if actual != index:
            raise RuntimeError(
                "simulator Library route mismatch for "
                + label
                + ": expected "
                + str(index)
                + ", got "
                + str(actual)
            )
    indices = sorted(set(sim_runtime.LIBRARY_ITEMS.values()))
    if indices != list(range(len(items))):
        raise RuntimeError("simulator Library route indices are not contiguous")
    print("[sim-check:ok] Library routes synchronized (" + str(len(items)) + " items)")


def _run_stale_app_link_check(opts):
    """Verify persistent SD cleanup removes only broken managed links."""
    import sim_runtime

    probe = opts["sd"] + "/sim-stale-link-check"
    broken = probe + "/RemovedApp.py"
    local = probe + "/LocalApp.py"
    _mkdir_p(probe)
    with open(local, "w") as handle:
        handle.write("# user-installed simulator app\n")
    status = os.system(
        "ln -sf "
        + _quote(ROOT + "/builds/MicroPython/apps_unfrozen/RemovedApp.py")
        + " "
        + _quote(broken)
    )
    if status != 0 or "RemovedApp.py" not in os.listdir(probe):
        _remove_tree(probe)
        raise RuntimeError("simulator stale-link fixture setup failed")
    sim_runtime._prune_stale_links(probe)
    entries = os.listdir(probe)
    if "RemovedApp.py" in entries:
        _remove_tree(probe)
        raise RuntimeError("simulator stale app link was not removed")
    if "LocalApp.py" not in entries:
        _remove_tree(probe)
        raise RuntimeError("simulator stale-link cleanup removed a local app")
    _remove_tree(probe)
    print("[sim-check:ok] stale app links pruned, local apps preserved")


def _run_duplicate_app_link_check(opts):
    """Remove managed .mpy duplicates while preserving regular SD files."""
    import sd_mp
    import sim_runtime

    probe = opts["sd"] + "/sim-duplicate-link-check"
    source_py = probe + "/source-py"
    source_mpy = probe + "/source-mpy"
    destination = probe + "/picoware/apps"
    _mkdir_p(source_py)
    _mkdir_p(source_mpy)
    _mkdir_p(destination)
    with open(source_py + "/ManagedApp.py", "w") as handle:
        handle.write("# managed source app\n")
    with open(source_py + "/CaseApp.py", "w") as handle:
        handle.write("# canonical case app\n")
    with open(source_py + "/caseApp.py", "w") as handle:
        handle.write("# duplicate case app\n")
    with open(source_mpy + "/ManagedApp.mpy", "w") as handle:
        handle.write("managed compiled app\n")
    with open(source_mpy + "/LocalApp.mpy", "w") as handle:
        handle.write("compiled source placeholder\n")
    with open(destination + "/LocalApp.py", "w") as handle:
        handle.write("# local source app\n")
    with open(destination + "/LocalApp.mpy", "w") as handle:
        handle.write("local compiled app\n")

    status = os.system(
        "ln -sf "
        + _quote(source_py + "/caseApp.py")
        + " "
        + _quote(destination + "/caseApp.py")
    )
    if status != 0:
        _remove_tree(probe)
        raise RuntimeError("simulator case-duplicate fixture setup failed")
    sim_runtime._link_app_files_into(source_py, destination)
    case_entries = [
        name for name in os.listdir(destination) if name.lower() == "caseapp.py"
    ]
    if case_entries != ["CaseApp.py"]:
        _remove_tree(probe)
        raise RuntimeError("simulator case-insensitive app duplicate was not removed")
    status = os.system(
        "ln -sf "
        + _quote(source_mpy + "/ManagedApp.mpy")
        + " "
        + _quote(destination + "/ManagedApp.mpy")
    )
    if status != 0:
        _remove_tree(probe)
        raise RuntimeError("simulator duplicate-link fixture setup failed")
    sim_runtime._link_app_files_into(source_mpy, destination, skip_if_py_exists=True)
    entries = os.listdir(destination)
    if "ManagedApp.mpy" in entries:
        _remove_tree(probe)
        raise RuntimeError("simulator managed .mpy duplicate was not removed")
    try:
        with open(destination + "/LocalApp.mpy", "r") as handle:
            local_contents = handle.read()
    except OSError:
        local_contents = ""
    if local_contents != "local compiled app\n":
        _remove_tree(probe)
        raise RuntimeError("simulator duplicate cleanup removed a local .mpy app")
    old_sd, old_source = sim_runtime.sd_root, sim_runtime.apps_source
    try:
        sim_runtime.sd_root, sim_runtime.apps_source = probe, source_mpy
        case_names = [
            name
            for name in sd_mp.list_directory("source-py")
            if name.lower() == "caseapp.py"
        ]
        assert case_names == ["CaseApp.py"]
        path = "picoware/apps/LocalApp.mpy"
        assert sd_mp.read(path) == b"local compiled app\n"
        assert sd_mp.get_file_size(path) == len(b"local compiled app\n")
        assert "LocalApp.mpy" in sd_mp.list_directory("picoware/apps")
        sd_mp.remove(path)
        assert not sd_mp.exists(path)
        assert "LocalApp.mpy" not in sd_mp.list_directory("picoware/apps")
        assert not sd_mp.exists("picoware/apps/ManagedApp.mpy")
    finally:
        sim_runtime.sd_root, sim_runtime.apps_source = old_sd, old_source
        _remove_tree(probe)
    print("[sim-check:ok] duplicate managed apps pruned, local .mpy preserved")


def _run_keyboard_background_check():
    """Exercise the PicoCalc background-poll callback contract."""
    import picoware_keyboard
    import sim_runtime

    received = []

    def on_key(_):
        received.append(picoware_keyboard.get_key_nonblocking())

    sim_runtime._keys = []
    assert picoware_keyboard.init() is None
    assert picoware_keyboard.poll() is None
    assert picoware_keyboard.get_key_nonblocking() is None
    picoware_keyboard.set_key_available_callback(on_key)
    picoware_keyboard.set_background_poll(True)
    sim_runtime.push_key(ord("a"))
    sim_runtime.push_key(ord("b"))
    sim_runtime.input_polled()
    if received != [ord("a")]:
        raise RuntimeError("simulator background keyboard dispatched wrong first key")
    sim_runtime.input_polled()
    if received != [ord("a"), ord("b")]:
        raise RuntimeError("simulator background keyboard did not dispatch queued keys")

    picoware_keyboard.set_background_poll(False)
    sim_runtime.push_key(ord("c"))
    sim_runtime.input_polled()
    if received != [ord("a"), ord("b")]:
        raise RuntimeError("simulator background keyboard ignored disabled state")
    if sim_runtime.pop_key() != ord("c"):
        raise RuntimeError("simulator disabled background keyboard consumed a key")
    # Teardown must discard unread keys and release the background callback.
    picoware_keyboard.set_background_poll(True)
    sim_runtime.push_key(ord("d"))
    assert picoware_keyboard.deinit() is None
    assert picoware_keyboard.deinit() is None
    assert not sim_runtime._keys
    assert sim_runtime._key_callback is None
    assert not sim_runtime._background_key_poll
    assert not picoware_keyboard.key_available()
    assert picoware_keyboard.get_key_nonblocking() is None
    assert picoware_keyboard.poll() is None
    assert received == [ord("a"), ord("b")]

    # Re-enabling polling cannot bypass the firmware initialization guard.
    picoware_keyboard.set_key_available_callback(on_key)
    picoware_keyboard.set_background_poll(True)
    picoware_keyboard.set_background_poll(True)
    sim_runtime.push_key(ord("e"))
    sim_runtime.input_polled()
    sim_runtime.input_polled()
    assert received == [ord("a"), ord("b")]
    assert sim_runtime._keys == [ord("e")]
    assert not picoware_keyboard._initialized

    assert picoware_keyboard.init() is None
    sim_runtime.input_polled()
    sim_runtime.input_polled()
    assert received == [ord("a"), ord("b"), ord("e")]
    assert picoware_keyboard.get_key_nonblocking() is None
    picoware_keyboard.deinit()
    print(
        "[sim-check:ok] picocalc keyboard callbacks, empty reads, teardown, and reinit"
    )


def _run_lcd_parity_check():
    """Verify LCD APIs added by the current Picoware runtime."""
    import lcd

    display = lcd.LCD()
    display.set_brightness(37)
    if display._brightness != 37:
        raise RuntimeError("simulator LCD brightness state mismatch")
    display.set_rgb_led(17, 34, 51)
    if display._rgb_led != (17, 34, 51):
        raise RuntimeError("simulator LCD RGB LED state mismatch")

    display._clear(0)
    display._bytearray(0, 0, 2, 1, bytearray((0x00, 0xFF)), True)
    if display._get_pixel(0, 0) != 0xFFFF or display._get_pixel(1, 0) != 0x0000:
        raise RuntimeError("simulator LCD bytearray inversion mismatch")

    display._clear(0x001F)
    display._fill_triangle_alpha(1, 1, 5, 1, 1, 5, 0xF800, 128)
    blended = display._get_pixel(2, 2)
    if blended in (0x001F, 0xF800):
        raise RuntimeError("simulator LCD alpha triangle mismatch")

    display._clear(0)
    display._polygon(((1, 1), (5, 1), (5, 5), (1, 5)), 0xFFFF)
    if display._get_pixel(1, 1) != 0xFFFF or display._get_pixel(3, 3) != 0:
        raise RuntimeError("simulator LCD polygon outline mismatch")
    display._fill_polygon(((1, 1), (5, 1), (5, 5), (1, 5)), 0x07E0)
    if display._get_pixel(3, 3) != 0x07E0:
        raise RuntimeError("simulator LCD polygon fill mismatch")
    _run_polygon_parity_check(display)
    display.deinit()
    for operation, args in (
        (display.deinit, ()),
        (display._clear, (0,)),
        (display.swap, ()),
        (display.set_brightness, (50,)),
    ):
        try:
            operation(*args)
        except ValueError as error:
            if str(error) != "LCD object is not initialized":
                raise
        else:
            raise RuntimeError("simulator LCD accepted an operation after deinit")
    print(
        "[sim-check:ok] lcd brightness RGB LED bytearray inversion alpha triangle polygon"
    )


def _run_polygon_parity_check(display):
    square = ((1, 1), (9, 1), (9, 9), (1, 9))
    concave = ((1, 1), (9, 1), (9, 9), (7, 9), (7, 3), (3, 3), (3, 9), (1, 9))
    for points in (concave, tuple(reversed(concave))):
        display._clear(0)
        display._fill_polygon(points, 0xFFFF)
        for y in range(1, 9):
            for x in range(1, 10):
                expected = 0xFFFF if y < 3 or x <= 3 or x >= 7 else 0
                if display._get_pixel(x, y) != expected:
                    raise RuntimeError("simulator concave polygon coverage mismatch")

    # Every covered pixel must be blended once, including the former fan seam.
    for alpha, expected in ((0, 0), (128, 0x7BEF), (255, 0xFFFF)):
        display._clear(0)
        display._fill_polygon_alpha(square, 0xFFFF, alpha)
        for y in range(1, 9):
            for x in range(1, 10):
                if display._get_pixel(x, y) != expected:
                    raise RuntimeError("simulator polygon alpha coverage mismatch")
        if display._get_pixel(5, 9) != 0:
            raise RuntimeError("simulator polygon bottom edge must be excluded")

    display._clear(0)
    display._fill_polygon(
        (
            (display.width - 2, 1),
            (display.width + 5, 1),
            (display.width + 5, 4),
            (display.width - 2, 4),
        ),
        0xFFFF,
    )
    if display._get_pixel(display.width - 1, 2) != 0xFFFF or display._get_pixel(0, 2):
        raise RuntimeError("simulator polygon clipping mismatch")

    display._clear(0)
    for points in ((), ((2, 2),), ((2, 2), (5, 5))):
        display._fill_polygon(points, 0xFFFF)
    display._polygon(((2, 2),), 0xFFFF)
    if any(display._buffer):
        raise RuntimeError("simulator degenerate polygon mismatch")

    try:
        for scale_position in (False, True):
            display.set_scaling(2, 2, scale_position)
            # Firmware applies mean scale in both modes, plus position scale.
            corner = 8 if scale_position else 4
            points = ((2, 2), (5, 2), (5, 5), (2, 5))
            for method in (display._polygon, display._fill_polygon):
                display._clear(0)
                method(points, 0xFFFF)
                if display._get_pixel(corner, corner) != 0xFFFF or display._get_pixel(
                    2, 2
                ):
                    raise RuntimeError("simulator polygon scaling mismatch")
    finally:
        display.set_scaling(1, 1, False)


class _KeyboardManagerProbe:
    """Supply the current Keyboard ViewManager contract in input fixtures."""

    def __init__(self, input_manager):
        self.input_manager = input_manager

    @property
    def button(self):
        return self.input_manager.button


def _run_flipper_keyboard_preview_check():
    """Check firmware layout scaling and the shared Flipper keyboard preview."""
    import picoware_boards
    import sim_runtime
    from picoware.system import boards
    from picoware.system.vector import Vector
    from picoware.gui.draw import Draw
    from picoware.gui.keyboard import Keyboard

    class InputProbe:
        has_touch_support = False

    original_id = picoware_boards.BOARD_ID
    original_shared_id = boards.BOARD_ID
    original_headless = sim_runtime.headless
    original_lcd = sim_runtime.get_lcd()
    try:
        sim_runtime.headless = True
        for board_id, dimensions in (
            (picoware_boards.BOARD_FLIPPER_ZERO, (128, 64)),
            (picoware_boards.BOARD_PICOCALC_PICO_2W, (320, 320)),
            (picoware_boards.BOARD_PANCAKE, (320, 480)),
        ):
            picoware_boards.BOARD_ID = boards.BOARD_ID = board_id
            draw = Draw(scale_x=2, scale_y=3, scale_position=True)
            width, height = dimensions
            assert draw.scale(320, 320) == dimensions
            assert draw.scale(22, 48) == (int(22 * width / 320), int(48 * height / 320))
            assert draw.scale(-22, -48) == (
                int(-22 * width / 320),
                int(-48 * height / 320),
            )
            assert draw.scale(0, 0, 0, 0) == (0, 0)
            assert draw.scale(64, 32, 128, 64) == (width // 2, height // 2)
            assert isinstance(draw.scale_x(22), int)
            assert isinstance(draw.scale_y(48.0), float)
            assert abs(draw.scale_x(22.0) - 22 * width / 320) < 0.001
            result = draw.scale_vector(Vector(320, 320))
            assert result == dimensions and isinstance(result[0], int)
            result = draw.scale_vector(Vector(64.0, 32.0), 128, 64)
            assert isinstance(result, tuple) and isinstance(result[0], float)
            assert result == (width / 2, height / 2)
            # Drawing scale remains independent of layout-reference scaling.
            draw._clear(0)
            draw._bytearray(2, 2, 1, 1, b"\xff\xff")
            assert draw._get_pixel(4, 6) == 0xFFFF
            assert draw._get_pixel(5, 8) == 0xFFFF
            assert draw._get_pixel(6, 8) == 0
            draw._clear(0)
            draw._fill_triangle_alpha(2, 2, 6, 2, 2, 6, 0xFFFF, 255)
            assert draw._get_pixel(5, 7) == 0xFFFF
            assert draw._get_pixel(2, 2) == 0

        class TouchProbe:
            has_touch_support = True
            point = (0, 0)
            button = -1
            was_capitalized = False

            def reset(self):
                pass

        touch = TouchProbe()
        keyboard = Keyboard(draw, _KeyboardManagerProbe(touch))

        # Exercise the shared keyboard event loop, including release unlatching.
        def tap_key(character):
            for row, keys in enumerate(keyboard.ROWS):
                for col, key in enumerate(keys):
                    if key.normal == character:
                        x, y, width, height = keyboard._key_rects[row][col]
                        touch.point = (x + width // 2, y + height // 2)
                        keyboard.run(swap=False)
                        return
            raise AssertionError("keyboard fixture key missing: " + character)

        tap_key("a")
        assert keyboard.response == "a"
        keyboard.run(swap=False)
        assert keyboard.response == "a", "held touch repeated a character"
        touch.point = (0, 0)
        keyboard.run(swap=False)
        tap_key("a")
        assert keyboard.response == "aa", "release did not rearm the keyboard"
        tap_key("\b")
        assert keyboard.response == "a"
        keyboard.run(swap=False)
        assert keyboard.response == "", "held backspace must keep deleting"

        picoware_boards.BOARD_ID = boards.BOARD_ID = picoware_boards.BOARD_FLIPPER_ZERO
        draw = Draw()
        keyboard = Keyboard(draw, _KeyboardManagerProbe(InputProbe()))
        assert keyboard._is_flipper
        keyboard._draw_textbox()
        keyboard._draw_keyboard()
        # The keyboard clears from TEXTBOX_HEIGHT downwards after the textbox.
        # Firmware rectangle borders stay inside their width/height extents.
        left, top = int(keyboard.text_border_pos.x), int(keyboard.text_border_pos.y)
        right = left + int(keyboard.text_border_size.x) - 1
        bottom = top + int(keyboard.text_border_size.y) - 1
        assert all(draw._get_pixel(x, bottom) == 0xFFFF for x in range(left, right + 1))
        assert all(draw._get_pixel(right, y) == 0xFFFF for y in range(top, bottom + 1))
        assert draw._get_pixel(left + 1, bottom - 1) == 0
        # Check real pixels, not just submitted text: unscaled keys were offscreen.
        assert any(draw._buffer[32 * draw.width * 2 :])
        for x, y in ((124, 0), (0, 57), (-1, 0)):
            draw._clear(0)
            draw._text(x, y, "A", 0xFFFF)
            assert not any(draw._buffer), "Flipper must reject a clipped glyph"
        draw._text(-3, 0, "AB", 0xFFFF)
        wrapped = bytes(draw._buffer)
        draw._clear(0)
        draw._text(3, 0, "B", 0xFFFF)
        assert bytes(draw._buffer) == wrapped and any(wrapped)
        draw._clear(0)
        draw._text(0, 0, "A\nB", 0xFFFF)
        multiline = bytes(draw._buffer)
        draw._clear(0)
        draw._text(0, 0, "A", 0xFFFF)
        draw._text(0, 10, "B", 0xFFFF)
        assert bytes(draw._buffer) == multiline
        draw._clear(0x001F)
        assert not any(draw._buffer)
        draw._pixel(0, 0, 0xFFFF)
        draw._fill_rectangle(1, 0, 1, 1, 0x07E0)
        assert draw._get_pixel(0, 0) == 0xFFFF and draw._get_pixel(1, 0) == 0
    finally:
        picoware_boards.BOARD_ID = original_id
        boards.BOARD_ID = original_shared_id
        sim_runtime.headless = original_headless
        sim_runtime.set_lcd(original_lcd)
        gc.collect()
    print(
        "[sim-check:ok] touch keyboard hold/release/backspace, layout scaling, and Flipper pixels"
    )


def _run_uart_parity_check():
    """Verify board-default UART pins, including STM32 CPU pin names."""
    from machine import Pin
    from picoware.system import boards
    from picoware.system.uart import UART

    original_board_id = boards.BOARD_ID
    port = None
    try:
        boards.BOARD_ID = boards.BOARD_PICOCALC_PICO_2W
        port = UART()
        if (port._uart_id, port.tx_pin, port.rx_pin) != (1, 4, 5):
            raise RuntimeError("simulator PicoCalc UART defaults mismatch")
        del port
        port = None
        gc.collect()

        boards.BOARD_ID = boards.BOARD_FLIPPER_ZERO
        port = UART()
        if (port._uart_id, port.tx_pin, port.rx_pin) != (
            1,
            Pin.cpu.B6,
            Pin.cpu.B7,
        ):
            raise RuntimeError("simulator Flipper UART defaults mismatch")
    finally:
        boards.BOARD_ID = original_board_id
        if port is not None:
            del port
        gc.collect()
    print("[sim-check:ok] PicoCalc and Flipper UART defaults")


def _run_engine_parity_check():
    """Exercise native game state, level scenery and Sprite3D rendering."""
    import sd_mp
    import sim_runtime
    import ustruct
    from engine import Game, Level, Sprite3D
    from picoware.engine.scenery import Scenery
    from picoware.gui.draw import Draw
    from picoware.system.vector import Vector

    path = "sim_reports/engine-roundtrip.sprite3d"
    roundtrip = "sim_reports/engine-verified.sprite3d"
    # Face the camera; the native renderer correctly culls reversed winding.
    vertices = (2.5, 0.5, -0.5, 2.5, 0.5, 0.5, 3.0, 1.5, 0.0)
    original_headless = sim_runtime.headless
    original_lcd = sim_runtime.get_lcd()
    draw = None
    try:
        sprite = Sprite3D()
        assert sprite.add_triangle(*vertices, 0x07E0, False) is True
        assert sprite.update_triangle(0, *vertices, 0x07E0, False) is True
        for enabled in (True, False, True):
            assert sprite.set_depth_sort_enabled(enabled) is None
            assert sprite.triangle_count == 1
        assert sprite.bake_transform() is True
        if not sprite.reserve_triangles(8) or sprite.triangle_count != 1:
            raise RuntimeError("native Sprite3D reservation changed triangle count")
        if sprite.triangle_count != 1 or not sprite.to_path(path):
            raise RuntimeError("simulator Sprite3D.add_triangle/to_path failed")
        capacity = Sprite3D()
        assert capacity.reserve_triangles(65535) is True
        for _ in range(65535):
            assert capacity.add_triangle(*vertices) is True
        assert capacity.triangle_count == 65535
        assert capacity.add_triangle(*vertices) is False
        assert capacity.triangle_count == 65535
        capacity.clear_triangles()
        assert capacity.create_cube(0, 0, 0, 1, 1, 1) is True
        assert capacity.triangle_count == 8  # Firmware omits top and bottom faces.
        capacity.clear_triangles()
        loaded = Sprite3D()
        if not loaded.from_path(path, False) or loaded.triangle_count != 1:
            raise RuntimeError("simulator Sprite3D.from_path failed")
        # Read the native Triangle3D record, excluding C struct padding.
        for wireframe in (False, True, False):
            loaded.set_wireframe(wireframe)
            if not loaded.to_path(roundtrip):
                raise RuntimeError("simulator Sprite3D round-trip write failed")
            record = sd_mp.read(roundtrip, 0, 0)
            if (
                len(record) != 40
                or ustruct.unpack_from("<9f", record) != vertices
                or ustruct.unpack_from("<H", record, 36)[0] != 0x07E0
                or bool(record[38]) != wireframe
            ):
                raise RuntimeError(
                    "simulator Sprite3D round-trip data/wireframe mismatch"
                )
        sim_runtime.headless = True
        draw = Draw()
        game = Game("sim-parity", Vector(10, 10, 10))
        assert game.should_stop is False
        game.should_stop = True
        assert game.should_stop is True
        game.set_should_stop(False)
        assert game.should_stop is False
        position = Vector(0, 0, 0)
        direction = Vector(1, 0, 0)
        level = Level("sim-parity", Vector(10, 10, 10), game)
        scenery = level.scenery
        assert isinstance(scenery, Scenery) and scenery.count == 0
        assert scenery.reserve(1) and scenery.add(1, 2)
        assert not scenery.add(3, 4)
        assert scenery.reserve(2) and scenery.add(3, 4)
        assert level.scenery.count == 2
        scenery.clear()
        assert scenery.count == 0 and scenery.add(5, 6)
        scenery.release()
        assert scenery.count == 0 and not scenery.add(7, 8)

        def render(source, wireframe=False):
            draw._clear(0)
            level.render_3d_sprite(source, position, direction, 0.5, False, wireframe)
            if not any(draw._buffer):
                raise RuntimeError("simulator Level.render_3d_sprite drew no pixels")
            return bytes(draw._buffer)

        level.set_shadow_color(0)
        plain = render(roundtrip)
        assert render(loaded) == plain
        if render(roundtrip, True) == plain:
            raise RuntimeError("simulator native polygon outline drew no pixels")
        # The optional drawShadow argument defaults to false. Lighting
        # settings must not add a shadow through this public API.
        for color, light_direction in ((0xF800, (1, 1, 1)), (0x001F, (0, 3, 4))):
            level.set_shadow_color(color)
            level.set_light_direction(*light_direction)
            if render(roundtrip) != plain:
                raise RuntimeError(
                    "native file-backed sprite unexpectedly drew a shadow"
                )
    finally:
        draw = None
        sim_runtime.set_lcd(original_lcd)
        sim_runtime.headless = original_headless
        sd_mp.remove(path)
        sd_mp.remove(roundtrip)
        gc.collect()
    print("[sim-check:ok] Game.should_stop, Level.scenery and Sprite3D parity")


def _run_texture_parity_check():
    """Exercise the shared native Sprite3D texture and UV API."""
    import sd_mp
    import ustruct
    from engine import Sprite3D

    uv_path = "sim_reports/texture-parity.uv"
    texture_path = "sim_reports/texture-parity.rgb565"
    try:
        # Exercise simulated PSRAM too when that build option is enabled.
        for use_psram in (False, True):
            sprite = Sprite3D(use_psram)
            assert not sprite.has_texture
            assert sprite.add_triangle(3, 0, -1, 3, 0, 1, 3, 2, 0, 0xFFFF, False)
            assert sprite.get_triangle_uvs(0) is None
            uvs = (0.0, 0.0, 1.0, 0.0, 0.5, 1.0)
            sd_mp.write(uv_path, ustruct.pack("<6f", *uvs))
            assert sprite.from_uv_path(uv_path)
            assert sprite.get_triangle_uvs(0) == uvs
            assert sprite.get_triangle_uvs(1) is None
            sd_mp.write(uv_path, b"invalid")
            assert not sprite.from_uv_path(uv_path)
            assert sprite.get_triangle_uvs(0) == uvs
            for enabled in (False, True):
                sprite.set_depth_sort_enabled(enabled)
                assert sprite.depth_sort_enabled == enabled
            for colors in (
                (0xF800, 0x07E0, 0x001F, 0xFFFF),
                (0x001F, 0xFFFF, 0xF800, 0x07E0),
            ):
                data = ustruct.pack("<4H", *colors)
                sd_mp.write(texture_path, data)
                assert sprite.from_texture_path(texture_path, 2, 2)
                assert sprite.has_texture
                copied = bytearray(8)
                assert sprite.get_texture(copied) and copied == data
                assert not sprite.get_texture(bytearray(7))
                assert not sprite.from_texture_path(texture_path, 3, 2)
                gc.collect()
                assert sprite.get_texture(copied) and copied == data
            sprite = None
            gc.collect()
    finally:
        sd_mp.remove(uv_path)
        sd_mp.remove(texture_path)
    print(
        "[sim-check:ok] native Sprite3D textures, UVs, replacement, and invalid assets"
    )


def _run_billboard_parity_check():
    """Render copied masked images and distinct poses through the native engine."""
    import sim_runtime
    import picoware_boards
    from engine import Game, Level
    from picoware.engine.engine import GameEngine as Engine
    from picoware.engine.billboard import Billboard
    from picoware.engine.entity import ENTITY_TYPE_ENEMY, Entity
    from picoware.engine.image import Image
    from picoware.gui.draw import Draw
    from picoware.system.vector import Vector

    def rejects(action):
        try:
            action()
        except ValueError:
            return
        raise RuntimeError("native billboard/image accepted invalid input")

    original_lcd = sim_runtime.get_lcd()
    original_headless = sim_runtime.headless
    original_size = picoware_boards.get_current_display_size
    game = level = entity = runner = None
    try:
        sim_runtime.headless = True
        picoware_boards.get_current_display_size = lambda: (320, 320)
        draw = Draw()
        asset = Billboard(1, 2)
        for pose, color, mask in ((0, 224, 144), (1, 28, 96)):
            pixels = bytearray([color] * 4)
            coverage = bytearray([mask])
            image = Image(Vector(2, 2), True, pixels, None, coverage)
            rejects(lambda: image.set_size(Vector(1, 1)))
            rejects(lambda: Image(Vector(2, 2), True, pixels, None, b""))
            rejects(lambda: Image(Vector(2, 2), True, b"", None, coverage))
            # Image must copy both buffers before Billboard copies the Image.
            pixels[:] = bytes([3] * 4)
            coverage[0] = 0
            asset.set_direction_pose(0, pose, image)
            del image, pixels, coverage
            gc.collect()
        rejects(lambda: asset.set_direction_pose(1, 0, None))
        rejects(lambda: asset.set_counts(0, 2))
        game = Game("billboard-parity", Vector(10, 10, 10), 0xFFFF, 0x001F)
        level = Level("billboard-parity", Vector(10, 10, 10), game)
        # A player would move the first-person camera to the billboard.
        entity = Entity("billboard", ENTITY_TYPE_ENEMY, Vector(4, 0, 0), Vector(1, 1, 1))
        entity.set_billboard(asset, 2.0)
        level.entity_add(entity)
        # A borrowed current level avoids transferring ownership of its wrapper.
        game.set_current_level(level)
        game.is_active = True
        runner = Engine(game, 30, False)

        def verify(pose, color, mask):
            entity.billboard_pose = pose
            if entity.billboard_pose != pose:
                raise RuntimeError("native billboard pose property mismatch")
            runner.run_async(False)
            # Default camera: (0,0), +X, height 1.6. A 2-unit billboard at
            # depth 4 projects to x=80..239, y=128..287 on a 320x320 screen.
            for y in range(320):
                for x in range(320):
                    expected = 0x001F
                    if 80 <= x < 240 and 128 <= y < 288:
                        pixel = ((y - 128) // 80) * 2 + (x - 80) // 80
                        if mask & (128 >> pixel):
                            expected = color
                    if draw._framebuffer.pixel(x, y) != expected:
                        raise RuntimeError(
                            "native billboard pixels/pose/mask/copy mismatch"
                        )

        verify(0, 0xF800, 144)
        verify(1, 0x07E0, 96)
        verify(0, 0xF800, 144)
        entity.set_billboard_pose(1)
        if entity.billboard_pose != 1:
            raise RuntimeError("native billboard pose setter mismatch")
        rejects(lambda: entity.set_billboard_pose(2))
        rejects(lambda: entity.set_billboard_pose(-1))
        asset.set_direction_pose(0, 1, None)
        verify(1, 0, 0)
    finally:
        if entity is not None:
            entity.set_billboard(None)
            # Level.clear leaves player-owned entities for their Python owner.
            entity.is_player = True
        if level is not None:
            level.clear()
        if game is not None:
            game.set_current_level(None)
            game.is_active = False
        runner = None
        gc.collect()
        picoware_boards.get_current_display_size = original_size
        sim_runtime.set_lcd(original_lcd)
        sim_runtime.headless = original_headless
    print(
        "[sim-check:ok] native Billboard pixels, poses, masks, and owned image copies"
    )


def _run_font_parity_check():
    """Verify board-default fonts and the corrected Font16 spacing."""
    import lcd
    import picoware_boards as boards
    from font import FontSize

    small = (boards.BOARD_CARDPUTER, boards.BOARD_WAVESHARE_2_06)
    medium = (
        boards.BOARD_WAVESHARE_1_43_RP2350,
        boards.BOARD_WAVESHARE_3_49_RP2350,
    )
    for board_id in range(boards.BOARD_DESKTOP + 1):
        expected = 1 if board_id in small else 2 if board_id in medium else 0
        if lcd.default_font_for_board(board_id, boards) != expected:
            raise RuntimeError("simulator board default font mismatch")
    if FontSize(2).spacing != 1:
        raise RuntimeError("simulator Font16 spacing mismatch")
    print("[sim-check:ok] board default fonts and Font16 spacing")


def _run_mjs_display_size_check():
    """Check native JS dimensions against actual LCD board profiles."""
    import lcd
    import mjs
    import picoware_boards as boards
    import sim_runtime

    old_id = boards.BOARD_ID
    old_lcd = sim_runtime.get_lcd()
    old_headless = sim_runtime.headless
    try:
        sim_runtime.headless = True
        js = mjs.MJS()
        js.run('let draw = import("draw");')
        for board_id in (
            boards.BOARD_DESKTOP,
            boards.BOARD_CARDPUTER,
            boards.BOARD_PICO_DUO,
        ):
            boards.BOARD_ID = board_id
            screen = lcd.LCD()
            assert js.run("draw.size.width;") == screen.width
            assert js.run("draw.size.height;") == screen.height
    finally:
        boards.BOARD_ID = old_id
        sim_runtime.set_lcd(old_lcd)
        sim_runtime.headless = old_headless
    print("[sim-check:ok] JS display size Desktop Cardputer PicoDuo")


def _run_mjs_lifecycle_check():
    """Exercise native game ownership and reuse after script cleanup."""
    import mjs

    js = mjs.MJS()
    for cycle in range(3):
        js.run('let draw = import("draw");')
        assert js.run("draw.size.width;") > 0
        js.run(
            'let game = import("game", "parity", {x: 32, y: 32, z: 0}, "0xFFFF", "0x0000");'
        )
        js.run('let level = import("level", "room", {x: 32, y: 32, z: 0}, game);')
        assert js.run('game.get("currentLevel");') is None
        assert js.run('game.get("isActive");') is False
        assert js.run("game.levelAdd(level);") is True
        # Releasing the transferred wrapper must leave the game's level alive.
        js.run("level.destroy();")
        assert js.run("game.start();") is True
        assert js.run('game.get("isActive");') is True
        assert js.run('game.get("currentLevel").get("name");') == "room"
        assert js.run("game.update();") is True
        assert js.run("game.render();") is True
        assert js.run("game.stop();") is True
        assert js.run('game.get("isActive");') is False
        assert js.run('game.get("currentLevel");') is None
        js.run("game.destroy();")
        assert js.reset() is None
        assert js.run("40 + 2;") == 42
    print(
        "[sim-check:ok] JS level registration, ownership transfer, game lifecycle, repeated reset"
    )


def _run_ble_http_parity_check():
    """Exercise shared BLE clients with an offline command peer in both roles."""
    import sim_runtime
    from sim_ble_http import BLEHTTPPeer
    from picoware.system.bluetooth import Bluetooth
    from picoware.system.wifi import WiFiBLE
    from picoware.system.http import HTTPBLE
    from utime import ticks_ms, ticks_diff, sleep_ms

    old_network = sim_runtime.network_mode
    old_bluetooth = sim_runtime.bluetooth_mode
    sim_runtime.network_mode = "offline"
    sim_runtime.bluetooth_mode = "virtual"
    try:
        for width in (1, 7, 20):
            peer = BLEHTTPPeer(
                {
                    "https://fixture.invalid/status": b'{"ok":true}',
                    "https://fixture.invalid/search?q=[PING]": b"query fixture",
                },
                timeout_ms=20,
            )
            commands = (
                (
                    b'[WIFI/SAVE]{"ssid":"Picoware-Sim","password":"literal [PING] and }"}',
                    b"[WIFI/CONNECTED]",
                ),
                (b"[GET]https://fixture.invalid/status\n", b'{"ok":true}'),
                (
                    b'[GET/HTTP]{"url":"https://fixture.invalid/status"}\n',
                    b'{"ok":true}',
                ),
                (b"[GET]https://fixture.invalid/search?q=[PING]\n", b"query fixture"),
                (b"[WIFI/SAVE]{bad}", b"[ERROR]"),
                (b"[PING]\n", b"[PONG]"),
            )
            for command, expected in commands:
                replies = []
                for offset in range(0, len(command), width):
                    reply = peer.reply(command[offset : offset + width])
                    if reply:
                        replies.append(reply)
                assert len(replies) == 1 and expected in replies[0], (command, replies)
            for partial in (
                b"[GET]https://fixture.invalid/",
                b"[WIFI/SAVE]{",
                b'[WIFI/SAVE]{"ssid":"unfinished',
            ):
                assert peer.reply(partial) is None
                sleep_ms(21)
                assert peer.reply(b"[PI") is None
                assert b"[PONG]" in peer.reply(b"NG]")
                assert peer.reply(partial) is None
                peer.reset()
                assert b"[PONG]" in peer.reply(b"[PING]")
            assert peer.reply(b"\r\n") is None
            assert b"[ERROR]" in peer.reply(b"[GET]" + b"x" * 8192)
            peer.reset()
            assert b"[PONG]" in peer.reply(b"[PING]")
        for role in (WiFiBLE.RECEIVER, WiFiBLE.SENDER):
            bt = Bluetooth()
            peer = BLEHTTPPeer(
                {
                    "https://fixture.invalid/status": b'{"ok":true}',
                    "https://fixture.invalid/search?q=[PING]": b"query fixture",
                },
                timeout_ms=20,
            )
            bt._ble.sim_set_command_peer(peer.reply)
            if role == WiFiBLE.RECEIVER:
                assert bt.register()
                assert bt.advertise(100000)
            else:
                assert bt.connect(0, b"\x02\x50\x43\x57\x10\x01")
            wifi = WiFiBLE(bt, timeout_ms=20, _type=role)
            http = HTTPBLE(bt, timeout_ms=20, _type=role)
            assert wifi.ble is bt and http.ble is bt
            assert wifi.ping() and http.ping() and wifi.ping()
            # Exercise malformed request recovery through actual BLE callbacks.
            send = bt.send if role == WiFiBLE.RECEIVER else bt.write
            assert send(b"[WIFI/SAVE]{bad}")
            assert wifi.ping()
            assert send(b"[GET]https://fixture.invalid/unfinished")
            sleep_ms(21)
            assert http.ping()
            # A malformed quoted SSID reaches the real client's timeout path.
            assert not wifi.connect('unfinished"')
            assert "timed out" in wifi.error
            assert wifi.ping()
            assert isinstance(wifi.scan(), list) and wifi.scan()
            assert wifi.connect("Picoware-Sim")
            assert wifi.is_connected() and wifi.device_ip != "0.0.0.0"
            result = http.request("GET", "https://fixture.invalid/status")
            assert result.json()["ok"] is True
            result = http.request("GET", "https://fixture.invalid/search?q=[PING]")
            assert result.text == "query fixture"
            assert http.request("GET", "https://fixture.invalid/missing") is None
            assert wifi.ping()
            wifi.disconnect()
            assert not wifi.is_connected()
            bt._ble.sim_set_command_peer(lambda data: None)
            for client in (wifi, http):
                started = ticks_ms()
                assert not client.ping()
                assert "timed out" in client.error
                assert 20 <= ticks_diff(ticks_ms(), started) < 1000
            sim_runtime.bluetooth_mode = "off"
            bt.disconnect(2 if role == WiFiBLE.RECEIVER else None)
            for client in (wifi, http):
                assert not client.ping()
                assert "send failed" in client.error
            sim_runtime.bluetooth_mode = "virtual"
    finally:
        sim_runtime.network_mode = old_network
        sim_runtime.bluetooth_mode = old_bluetooth
    print(
        "[sim-check:ok] BLE fragmentation, malformed/partial recovery, roles, GET, send failure, timeout"
    )


def _run_scripts_fixture_check(opts):
    """Verify bundled JavaScript files are linked into the simulated SD."""
    path = opts["sd"].rstrip("/") + "/picoware/scripts/hello.js"
    try:
        with open(path, "r") as handle:
            contents = handle.read()
    except OSError:
        contents = ""
    if 'draw.text(0, 10, "Hello From JavaScript")' not in contents:
        raise RuntimeError("simulator bundled scripts fixture is missing")
    for name in ("engine-example.js", "flappy-bird.js"):
        path = opts["sd"].rstrip("/") + "/picoware/scripts/" + name
        with open(path, "r") as handle:
            contents = handle.read()
        if (
            "draw.size.width" not in contents
            or "engine.runAsync(false)" not in contents
            or "game.levelAdd(level)" not in contents
        ):
            raise RuntimeError("bundled JS game fixture is missing: " + name)
    print("[sim-check:ok] bundled JavaScript scripts fixture")


def _run_board_parity_check():
    """Verify the latest board profile and capability helpers."""
    import picoware_boards as boards

    with open(MICROPYTHON_DIR + "/picoware_boards/picoware_boards.h") as source:
        for line in source:
            fields = line.split()
            if (
                len(fields) == 3
                and fields[0] == "#define"
                and fields[1].startswith("BOARD_")
                and not fields[1].startswith("BOARD_HAS_")
                and fields[2].isdigit()
            ):
                assert getattr(boards, fields[1]) == int(fields[2]), fields[1]
    p4 = boards.BOARD_PICOCALC_ESP32_P4
    assert boards.get_name(p4) == "PicoCalc - ESP32-P4"
    assert boards.get_display_size(p4) == (320, 320)
    for capability in (
        boards.has_psram,
        boards.has_sd_card,
        boards.has_wifi,
        boards.has_audio,
        boards.has_bluetooth,
        boards.has_keyboard,
    ):
        assert capability(p4)
    assert not boards.has_touch(p4)
    picocalc_ids = (
        boards.BOARD_PICOCALC_PICO,
        boards.BOARD_PICOCALC_PICOW,
        boards.BOARD_PICOCALC_PICO_2,
        boards.BOARD_PICOCALC_PICO_2W,
        boards.BOARD_PICOCALC_PIMORONI_2W,
        boards.BOARD_PICOCALC_ESP32_P4,
    )
    if boards.BOARD_HAS_PICOCALC != int(boards.BOARD_ID in picocalc_ids):
        raise RuntimeError("simulator PicoCalc capability mismatch")
    audio_ids = picocalc_ids + (
        boards.BOARD_CARDPUTER,
        boards.BOARD_POOM,
        boards.BOARD_WAVESHARE_2_06,
        boards.BOARD_WAVESHARE_C6_2_06,
        boards.BOARD_WAVESHARE_C5_3_5,
        boards.BOARD_DESKTOP,
    )
    for board_id in range(boards.BOARD_PICOCALC_ESP32_P4 + 1):
        assert boards.has_audio(board_id) == (board_id in audio_ids)
    assert boards.BOARD_HAS_AUDIO == int(boards.BOARD_ID in audio_ids)
    keyboard_ids = picocalc_ids + (boards.BOARD_CARDPUTER,)
    if boards.BOARD_HAS_KEYBOARD != int(boards.BOARD_ID in keyboard_ids):
        raise RuntimeError("simulator keyboard capability mismatch")
    for board_id in range(boards.BOARD_DESKTOP + 1):
        if boards.has_keyboard(board_id) != (board_id in keyboard_ids):
            raise RuntimeError("simulator keyboard helper mismatch: " + str(board_id))
    if not boards.has_sd_card(boards.BOARD_PICO_DUO):
        raise RuntimeError("simulator PicoDuo SD capability mismatch")
    if boards.has_sd_card(boards.BOARD_WAVESHARE_C6_2_06):
        raise RuntimeError("simulator Waveshare C6 SD capability mismatch")
    if boards.BOARD_HAS_SD != int(boards.has_sd_card(boards.BOARD_ID)):
        raise RuntimeError("simulator SD constant/helper mismatch")
    if boards.get_name(boards.BOARD_V8) != "V8":
        raise RuntimeError("simulator V8 board name mismatch")
    if boards.get_display_size(boards.BOARD_V8) != (240, 320):
        raise RuntimeError("simulator V8 display size mismatch")
    if not boards.has_sd_card(boards.BOARD_V8):
        raise RuntimeError("simulator V8 SD capability mismatch")
    if not boards.has_touch(boards.BOARD_V8):
        raise RuntimeError("simulator V8 touch capability mismatch")
    if not boards.has_wifi(boards.BOARD_V8):
        raise RuntimeError("simulator V8 WiFi capability mismatch")
    if boards.has_audio(boards.BOARD_V8):
        raise RuntimeError("simulator V8 audio capability mismatch")
    if boards.has_psram(boards.BOARD_V8):
        raise RuntimeError("simulator V8 PSRAM capability mismatch")
    if boards.get_name(boards.BOARD_WAVESHARE_1_69_RP2350) != "Waveshare 1.69":
        raise RuntimeError("simulator Waveshare 1.69 board name mismatch")
    if boards.get_display_size(boards.BOARD_WAVESHARE_1_69_RP2350) != (240, 280):
        raise RuntimeError("simulator Waveshare 1.69 display size mismatch")
    if boards.has_sd_card(boards.BOARD_WAVESHARE_1_69_RP2350):
        raise RuntimeError("simulator Waveshare 1.69 SD capability mismatch")
    if not boards.has_touch(boards.BOARD_WAVESHARE_1_69_RP2350):
        raise RuntimeError("simulator Waveshare 1.69 touch capability mismatch")
    if boards.has_wifi(boards.BOARD_WAVESHARE_1_69_RP2350):
        raise RuntimeError("simulator Waveshare 1.69 WiFi capability mismatch")
    if boards.has_audio(boards.BOARD_WAVESHARE_1_69_RP2350):
        raise RuntimeError("simulator Waveshare 1.69 audio capability mismatch")
    if boards.has_psram(boards.BOARD_WAVESHARE_1_69_RP2350):
        raise RuntimeError("simulator Waveshare 1.69 PSRAM capability mismatch")
    if boards.get_name(boards.BOARD_DESKTOP) != "Desktop":
        raise RuntimeError("simulator Desktop board name mismatch")
    if boards.get_display_size(boards.BOARD_DESKTOP) != (320, 320):
        raise RuntimeError("simulator Desktop display size mismatch")
    if not boards.has_sd_card(boards.BOARD_DESKTOP):
        raise RuntimeError("simulator Desktop SD capability mismatch")
    if boards.has_touch(boards.BOARD_DESKTOP):
        raise RuntimeError("simulator Desktop touch capability mismatch")
    if not boards.has_wifi(boards.BOARD_DESKTOP):
        raise RuntimeError("simulator Desktop WiFi capability mismatch")
    if not boards.has_audio(boards.BOARD_DESKTOP):
        raise RuntimeError("simulator Desktop audio capability mismatch")
    if boards.has_psram(boards.BOARD_DESKTOP):
        raise RuntimeError("simulator Desktop PSRAM capability mismatch")
    print("[sim-check:ok] V8, Waveshare 1.69, and Desktop board profiles")


def _run_gpio_buttons_check():
    """Exercise GPIO and touch through the firmware Input polling paths."""
    import gpio_buttons
    import sim_runtime
    import picoware.system.input as input_module
    import picoware_boards
    from picoware.system import buttons
    from picoware.gui.draw import Draw
    from picoware.gui.keyboard import Keyboard
    from picoware.system import boards

    original_keys = sim_runtime._keys
    original_board = sim_runtime.board
    original_has_touch = input_module.BOARD_HAS_TOUCH
    original_native_touch = picoware_boards.BOARD_HAS_TOUCH
    original_profile = picoware_boards.BOARD_ID
    original_shared = boards.BOARD_ID
    original_lcd = sim_runtime.get_lcd()
    original_headless = sim_runtime.headless
    original_touch = sim_runtime.touch_point()
    original_gesture = sim_runtime.touch_gesture()
    inp = None
    try:
        sim_runtime._keys = []
        sim_runtime.clear_touch()
        sim_runtime.board = "waveshare-2.06"
        input_module.BOARD_HAS_TOUCH = 1
        picoware_boards.BOARD_ID = picoware_boards.BOARD_WAVESHARE_2_06
        boards.BOARD_ID = picoware_boards.BOARD_ID
        sim_runtime.headless = True
        picoware_boards.BOARD_HAS_TOUCH = 1
        inp = input_module.Input()
        assert inp.point == (0, 0)
        for _ in range(2):
            sim_runtime.set_touch_point(205, 251, notify=False)
            assert inp.button == buttons.BUTTON_CENTER
            assert inp.point == (205, 251) and inp.point == (0, 0)
            assert inp.button == buttons.BUTTON_NONE
            assert inp.point == (205, 251)
            sim_runtime.clear_touch()
            assert inp.button == buttons.BUTTON_NONE and inp.point == (0, 0)
        # Exercise the SDL event parser, including held-key release.
        saved_held = sim_runtime._held_keys, sim_runtime._held_key_order
        saved_record = sim_runtime.record_path
        try:
            sim_runtime._held_keys, sim_runtime._held_key_order = {}, []
            sim_runtime.record_path = ""
            for code, expected in ((8, buttons.BUTTON_BACK), (13, buttons.BUTTON_CENTER)):
                events = "down %d 0\ndown %d 1\nup %d 0\n" % (code, code, code)
                sim_runtime._apply_viewer_keys(events)
                assert inp.button == expected and inp.button == buttons.BUTTON_NONE
                assert not sim_runtime.is_key_held(code)
                picoware_boards.BOARD_ID = picoware_boards.BOARD_WAVESHARE_C6_2_06
                sim_runtime._apply_viewer_keys(events)
                assert inp.button == expected and inp.button == expected
                picoware_boards.BOARD_ID = picoware_boards.BOARD_WAVESHARE_2_06
        finally:
            picoware_boards.BOARD_ID = picoware_boards.BOARD_WAVESHARE_2_06
            sim_runtime._held_keys, sim_runtime._held_key_order = saved_held
            sim_runtime.record_path = saved_record

        # Check the S3 repeat boundary without depending on host scheduling.
        old_ticks = sim_runtime._ticks_ms
        try:
            now = 1000
            sim_runtime._ticks_ms = lambda: now
            sim_runtime.set_touch_point(205, 60, notify=False)
            sim_runtime._keys = [8, 13]
            assert gpio_buttons.key_available()
            assert inp.button == buttons.BUTTON_BACK and inp.point == (0, 0)
            assert inp.button == buttons.BUTTON_CENTER and inp.point == (0, 0)
            assert inp.button == buttons.BUTTON_UP
            sim_runtime.push_key(8)
            assert inp.button == buttons.BUTTON_BACK
            assert inp.point == (205, 60)
            sim_runtime.push_key(13)
            assert inp.button == buttons.BUTTON_CENTER and inp.point == (0, 0)
            now += 99
            assert inp.button == buttons.BUTTON_NONE
            sim_runtime.set_touch_point(205, 442, notify=False)
            now += 1
            assert inp.button == buttons.BUTTON_DOWN
            assert inp.button == buttons.BUTTON_NONE
            now += 100
            assert inp.button == buttons.BUTTON_DOWN
            sim_runtime.clear_touch()
            assert inp.button == buttons.BUTTON_NONE
            sim_runtime.set_touch_point(205, 60, notify=False)
            assert inp.button == buttons.BUTTON_UP
            sim_runtime.clear_touch()
            assert inp.button == buttons.BUTTON_NONE
        finally:
            sim_runtime._ticks_ms = old_ticks
        keyboard = Keyboard(Draw(), _KeyboardManagerProbe(inp))
        assert keyboard.input_manager is inp

        def touch_key(character):
            for row, keys in enumerate(keyboard.ROWS):
                for col, key in enumerate(keys):
                    if key.normal == character:
                        x, y, width, height = keyboard._key_rects[row][col]
                        sim_runtime.set_touch_point(
                            x + width // 2, y + height // 2, notify=False
                        )
                        return
            raise AssertionError("missing touch key")

        def tick_keyboard():
            assert keyboard.run(swap=False)

        touch_key("a")
        tick_keyboard()
        assert keyboard.response == "a"
        tick_keyboard()
        assert keyboard.response == "a"
        sim_runtime.clear_touch()
        tick_keyboard()
        assert inp.point == (0, 0)
        touch_key("a")
        tick_keyboard()
        assert keyboard.response == "aa"
        touch_key("\b")
        tick_keyboard()
        assert keyboard.response == "a"
        tick_keyboard()
        assert keyboard.response == ""
        sim_runtime.clear_touch()
        tick_keyboard()
        for code, expected in ((8, buttons.BUTTON_BACK), (13, buttons.BUTTON_CENTER)):
            for poll_first in (False, True):
                inp.reset()
                sim_runtime._keys = [code]
                if poll_first:
                    if (
                        not gpio_buttons.key_available()
                        or not gpio_buttons.key_available()
                    ):
                        raise RuntimeError(
                            "simulator GPIO press was lost while polling"
                        )
                    assert inp.point == (0, 0)
                    if sim_runtime.peek_key() != code:
                        raise RuntimeError("touch consumed a GPIO key")
                if inp.button != expected or sim_runtime.has_key():
                    raise RuntimeError("simulator GPIO Input.button mismatch")
                inp.reset()
                if gpio_buttons.key_available() or inp.button != buttons.BUTTON_NONE:
                    raise RuntimeError("simulator GPIO event repeated")
        inp.reset()
        sim_runtime._keys = [sim_runtime.KEY_NAMES["up"], 8, 13]
        if inp.button != buttons.BUTTON_UP:
            raise RuntimeError("simulator GPIO interfered with touch direction")
        for expected in (buttons.BUTTON_BACK, buttons.BUTTON_CENTER):
            inp.reset()
            if not gpio_buttons.key_available() or inp.button != expected:
                raise RuntimeError("simulator mixed GPIO/touch input order mismatch")
        gpio_buttons.deinit()
        if gpio_buttons.key_available() or gpio_buttons.get_key() != 0:
            raise RuntimeError("simulator GPIO deinit mismatch")
    finally:
        if inp is not None:
            inp.__del__()
        gpio_buttons.deinit()
        picoware_boards.BOARD_HAS_TOUCH = original_native_touch
        input_module.BOARD_HAS_TOUCH = original_has_touch
        picoware_boards.BOARD_ID = original_profile
        boards.BOARD_ID = original_shared
        sim_runtime.set_lcd(original_lcd)
        sim_runtime.headless = original_headless
        sim_runtime.board = original_board
        sim_runtime._keys = original_keys
        sim_runtime.set_touch_point(*original_touch, original_gesture, False)
    print(
        "[sim-check:ok] Waveshare S3 GPIO priority, 100 ms touch repeat, release and mixed keys"
    )


def _run_touch_check():
    """Verify scripted keys land in the shared percentage-based touch zones."""
    import picoware_boards
    import sim_runtime
    from touch import Touch

    profiles = (
        ("crowpanel", picoware_boards.BOARD_CROWPANEL_10_1),
        ("waveshare-2.06", picoware_boards.BOARD_WAVESHARE_2_06),
        ("pancake", picoware_boards.BOARD_PANCAKE),
        ("waveshare-c5-3.5", picoware_boards.BOARD_WAVESHARE_C5_3_5),
        ("v8", picoware_boards.BOARD_V8),
    )
    expected = (
        (sim_runtime.KEY_NAMES["up"], "up"),
        (sim_runtime.KEY_NAMES["down"], "down"),
        (sim_runtime.KEY_NAMES["left"], "left"),
        (sim_runtime.KEY_NAMES["right"], "right"),
        (sim_runtime.KEY_NAMES["back"], "back"),
        (sim_runtime.KEY_NAMES["enter"], "center"),
    )

    def zone(point, size):
        x, y = point
        width, height = size
        if 0 <= x <= width * 0.1 and 0 <= y <= height * 0.1:
            return "back"
        if width * 0.9 <= x <= width and height * 0.3 <= y <= height * 0.7:
            return "right"
        if 0 <= x <= width * 0.1 and height * 0.3 <= y <= height * 0.7:
            return "left"
        if width * 0.2 <= x <= width * 0.8 and 0 <= y <= height * 0.2:
            return "up"
        if width * 0.2 <= x <= width * 0.8 and height * 0.8 <= y <= height:
            return "down"
        if width * 0.4 <= x <= width * 0.6 and height * 0.4 <= y <= height * 0.6:
            return "center"
        return "none"

    original_board = sim_runtime.board
    try:
        touch = Touch()
        for board, board_id in profiles:
            size = picoware_boards.get_display_size(board_id)
            sim_runtime.board = board
            for key, expected_zone in expected:
                point = touch._point_for_key(key)
                actual_zone = zone(point, size)
                if actual_zone != expected_zone:
                    raise RuntimeError(
                        "simulator touch key mismatch: "
                        + board
                        + " "
                        + expected_zone
                        + " -> "
                        + str(point)
                        + " ("
                        + actual_zone
                        + ")"
                    )
    finally:
        sim_runtime.board = original_board
    print(
        "[sim-check:ok] touch layout crowpanel waveshare-2.06 pancake waveshare-c5-3.5 v8"
    )


def _run_v8_battery_check():
    """Exercise the V8 battery shim used by the desktop."""
    import sim_runtime
    import v8_battery

    original_percentage = sim_runtime.battery_percentage()
    try:
        if v8_battery.init() is not None:
            raise RuntimeError("simulator V8 battery init return mismatch")
        sim_runtime.set_battery_percentage(64)
        if v8_battery.get_percentage() != 64:
            raise RuntimeError("simulator V8 battery percentage mismatch")
        voltage = v8_battery.get_voltage()
        if not isinstance(voltage, int) or voltage < 3000 or voltage > 5000:
            raise RuntimeError("simulator V8 battery voltage mismatch")
    finally:
        sim_runtime.set_battery_percentage(original_percentage)
    print("[sim-check:ok] V8 battery percentage and voltage")


def _run_waveshare_169_check():
    """Exercise the Waveshare 1.69 hard-IRQ touch and battery shims."""
    from machine import Pin
    import sim_runtime
    import waveshare_battery
    import waveshare_touch

    original_percentage = sim_runtime.battery_percentage()
    pin = Pin(21, Pin.IN, Pin.PULL_UP)
    try:
        waveshare_touch.reset_state()
        pin.irq(
            handler=waveshare_touch.read_data,
            trigger=Pin.IRQ_FALLING,
            hard=True,
        )
        waveshare_touch.set_touch_point(120, 140)
        if waveshare_touch.get_cached_point() != (120, 140):
            raise RuntimeError("simulator Waveshare 1.69 cached touch mismatch")
        if not pin._irq_hard:
            raise RuntimeError("simulator Waveshare 1.69 hard IRQ flag mismatch")
        waveshare_touch.reset()
        if waveshare_touch.get_cached_point() != (0, 0):
            raise RuntimeError("simulator Waveshare 1.69 touch reset mismatch")

        if waveshare_battery.init() is not None:
            raise RuntimeError("simulator Waveshare battery init return mismatch")
        sim_runtime.set_battery_percentage(64)
        if waveshare_battery.get_percentage() != 64:
            raise RuntimeError("simulator Waveshare battery percentage mismatch")
        voltage = waveshare_battery.get_voltage()
        if not isinstance(voltage, int) or voltage < 3000 or voltage > 5000:
            raise RuntimeError("simulator Waveshare battery voltage mismatch")
        raw = waveshare_battery.read()
        if raw < 0 or raw > 4095:
            raise RuntimeError("simulator Waveshare battery ADC mismatch")
    finally:
        pin.irq(handler=None)
        waveshare_touch.reset_state()
        sim_runtime.set_battery_percentage(original_percentage)
    print("[sim-check:ok] Waveshare 1.69 hard IRQ touch and battery")


def _run_flipper_battery_check():
    """Exercise the Flipper battery shim lifecycle and simulated shutdown."""
    import flipper_battery
    import sim_runtime

    if flipper_battery.deinit() is not True:
        raise RuntimeError("simulator Flipper battery deinit failed")
    if flipper_battery.is_initialized():
        raise RuntimeError("simulator Flipper battery stayed initialized")

    for getter in (flipper_battery.get_percentage, flipper_battery.get_voltage_mv):
        try:
            getter()
        except RuntimeError:
            pass
        else:
            raise RuntimeError("simulator Flipper battery getter worked before init")

    if flipper_battery.init() is not True or not flipper_battery.is_initialized():
        raise RuntimeError("simulator Flipper battery init failed")
    percentage = flipper_battery.get_percentage()
    voltage = flipper_battery.get_voltage_mv()
    if percentage < 0 or percentage > 100 or voltage <= 0:
        raise RuntimeError("simulator Flipper battery reading is invalid")

    if flipper_battery.deinit() is not True or flipper_battery.is_initialized():
        raise RuntimeError("simulator Flipper battery lifecycle mismatch")
    if flipper_battery.deinit() is not True:
        raise RuntimeError("simulator Flipper battery deinit is not idempotent")

    flipper_battery.init()
    try:
        flipper_battery.shutdown()
    except sim_runtime.StopSimulation:
        pass
    else:
        raise RuntimeError("simulator Flipper shutdown did not stop the simulation")
    if flipper_battery.is_initialized():
        raise RuntimeError("simulator Flipper shutdown did not deinitialize battery")
    print("[sim-check:ok] flipper battery lifecycle shutdown")


def _run_log_storage_check(opts):
    """Verify storage-mode logs persist under the selected simulated SD root."""
    import log
    import sim_runtime

    original_sd_root = sim_runtime.sd_root
    relative_path = "sim_reports/log-parity.txt"
    try:
        sim_runtime.sd_root = opts["sd"]
        logger = log.Log(log.Log.LOG_MODE_STORAGE, relative_path, True)
        if logger.log("stored", log.Log.LOG_TYPE_INFO) is not True:
            raise RuntimeError("simulator storage log write failed")

        path = sim_runtime.host_path(relative_path)
        try:
            with open(path, "r") as handle:
                contents = handle.read()
        except OSError:
            contents = ""
        if contents != "[INFO]stored\n":
            raise RuntimeError("simulator storage log contents mismatch")
        if logger.logs != ["[INFO]stored"]:
            raise RuntimeError("simulator in-memory log contents mismatch")

        if logger.reset() is not True or logger.logs:
            raise RuntimeError("simulator storage log reset failed")
        with open(path, "r") as handle:
            if handle.read():
                raise RuntimeError("simulator storage log file was not reset")
    finally:
        sim_runtime.sd_root = original_sd_root
    print("[sim-check:ok] storage log persistence reset")


def _run_audio_shutdown_check():
    """Verify shutdown signals every active simulator audio helper."""
    import sim_runtime

    probe_root = "/tmp/picoware-sim-audio-shutdown-check"
    filenames = (
        "sim_audio.status",
        "sim_audio.cmd",
        "sim_audio_mix_1.status",
        "sim_audio_mix_1.cmd",
        "unrelated.status",
    )
    original_sd_root = sim_runtime.sd_root
    _mkdir_p(probe_root)
    try:
        for name in filenames:
            try:
                os.remove(probe_root + "/" + name)
            except OSError:
                pass
        with open(probe_root + "/sim_audio.status", "w") as handle:
            handle.write("playing=1\n")
        with open(probe_root + "/sim_audio_mix_1.status", "w") as handle:
            handle.write("playing=1\n")
        with open(probe_root + "/unrelated.status", "w") as handle:
            handle.write("playing=1\n")

        sim_runtime.sd_root = probe_root
        if sim_runtime.shutdown_audio_sidecars(0):
            raise RuntimeError("simulator audio shutdown ignored active helpers")
        for name in ("sim_audio.cmd", "sim_audio_mix_1.cmd"):
            with open(probe_root + "/" + name, "r") as handle:
                if handle.read() != "stop\n":
                    raise RuntimeError("simulator audio shutdown command mismatch")
        if sim_runtime._exists(probe_root + "/unrelated.cmd"):
            raise RuntimeError("simulator audio shutdown signaled an unrelated helper")
    finally:
        sim_runtime.sd_root = original_sd_root
        for name in filenames + ("unrelated.cmd",):
            try:
                os.remove(probe_root + "/" + name)
            except OSError:
                pass
        try:
            os.rmdir(probe_root)
        except OSError:
            pass
    print("[sim-check:ok] audio sidecar shutdown")


def _run_circular_choice_check():
    """Render the native circular Choice path without board-module reloading."""
    import sim_runtime
    from picoware.gui.choice import Choice
    from picoware.gui.draw import Draw
    from picoware.system.vector import Vector

    original_headless = sim_runtime.headless
    draw = None
    choice = None
    start_text = len(getattr(sim_runtime, "_recent_text", []))
    try:
        sim_runtime.headless = True
        draw = Draw()
        choice = Choice(
            draw,
            Vector(0, 0),
            draw.size,
            "Circular choice",
            ["No", "Yes"],
        )
        choice.is_circular = True
        choice.draw()
        rendered = getattr(sim_runtime, "_recent_text", [])[start_text:]
        for text in ("Circular choice", "No", "Yes"):
            if text not in rendered:
                raise RuntimeError(
                    "simulator circular Choice did not render text: " + text
                )
    finally:
        choice = None
        draw = None
        sim_runtime.set_lcd(None)
        sim_runtime.headless = original_headless
        gc.collect()
    print("[sim-check:ok] circular Choice render")


def _run_fatal_exit_check(opts):
    """Prove a main.py-caught assertion still makes the child exit nonzero."""
    probe_sd = "/tmp/picoware-sim-fatal-probe-sd"
    probe_log = "/tmp/picoware-sim-fatal-probe.log"
    missing_text = "__PICOWARE_SIM_EXPECTED_MISSING_TEXT__"
    cmd = (
        _interpreter_command()
        + " "
        + _quote(THIS_DIR + "/run.py")
        + " --headless --frames 1 --assert-text "
        + _quote(missing_text)
        + " --audio silent --network offline --reset-sd --sd "
        + _quote(probe_sd)
        + " --apps-source "
        + _quote(opts["apps_source"])
        + " >"
        + _quote(probe_log)
        + " 2>&1"
    )
    status = os.system(cmd)
    try:
        with open(probe_log, "r") as handle:
            output = handle.read()
    except OSError:
        output = ""
    if status == 0:
        raise RuntimeError("simulator fatal-error probe unexpectedly exited zero")
    if "assert-text not seen: " + missing_text not in output:
        raise RuntimeError("simulator fatal-error probe missed assertion evidence")
    if "Picoware main reported a fatal error" not in output:
        raise RuntimeError("simulator fatal-error probe missed propagated failure")
    print("[sim-check:ok] fatal main errors exit nonzero")


def _run_mjs_check(opts=None):
    """Smoke-test the JavaScript modules supplied by native and shim MJS."""
    import mjs
    import sim_runtime
    import sd_mp

    original_state = {
        "root": sim_runtime.root,
        "sd_root": sim_runtime.sd_root,
        "apps_source": sim_runtime.apps_source,
        "board": sim_runtime.board,
        "headless": sim_runtime.headless,
        "network_mode": sim_runtime.network_mode,
    }
    original_lcd = sim_runtime.get_lcd()
    test_paths = (
        "sim_reports/mjs-bridge.txt",
        "sim_reports/mjs.bmp",
    )

    if opts:
        sim_runtime.root = ROOT
        sim_runtime.sd_root = opts["sd"]
        sim_runtime.apps_source = opts["apps_source"]
        sim_runtime.board = opts["board"]
        sim_runtime.headless = True
        sim_runtime.network_mode = "offline"
        sim_runtime.seed_sd("network-fixtures")

    try:
        import lcd

        if sim_runtime.get_lcd() is None:
            lcd.LCD()

        js = mjs.MJS()
        if getattr(js, "is_initialized", True) is not True:
            raise RuntimeError("simulator mjs failed to initialize")
        js.run('let audio = import("audio");')
        if js.run("audio.isPlaying();") is not False:
            raise RuntimeError("simulator mjs audio state mismatch")

        from picoware.system.battery import Battery

        battery = Battery()
        js.run('let battery = import("battery");')
        for name, expected in (
            ("percentage", battery.percentage),
            ("hasVoltage", battery.has_voltage),
            ("voltage", battery.voltage),
        ):
            if js.run("battery." + name + ";") != expected:
                raise RuntimeError("simulator mjs battery mismatch: " + name)

        # Desktop supplies the native Video API but does not decode movies.
        # Check construction and idle lifecycle without claiming playback.
        js.run('let video = import("video", "sim_reports/mjs-video.mp4");')
        if js.run("video.path;") != "sim_reports/mjs-video.mp4":
            raise RuntimeError("simulator mjs video path mismatch")
        if js.run("video.active;") is not False:
            raise RuntimeError("simulator mjs video idle state mismatch")
        if js.run("video.run();") is not False:
            raise RuntimeError("simulator mjs inactive video advanced")
        if js.run("video.stop();") is not False:
            raise RuntimeError("simulator mjs video stop result mismatch")

        js.run('let psram = import("psram");')
        js.run('psram.write32("0x20", "0x12345678");')
        if js.run('psram.read32("0x20");') != 0x12345678:
            raise RuntimeError("simulator mjs psram round-trip failed")

        js.run('let bluetooth = import("bluetooth");')
        if not js.run("bluetooth.register();"):
            raise RuntimeError("simulator mjs bluetooth registration failed")

        js.run('let websocket = import("websocket");')
        if js.run("websocket.isConnected();") is not False:
            raise RuntimeError("simulator mjs websocket state mismatch")

        js.run('let draw = import("draw");')
        if js.run('draw.len("Hello World");') != 66:
            raise RuntimeError("simulator mjs draw length mismatch")
        js.run('draw.clear("#000000"); draw.pixel(1, 1, "#ffffff");')
        js.run('draw.line(1, 1, 4, 4, "#ffffff");')
        js.run('draw.rectangle(2, 2, 5, 5, "#ffffff");')
        js.run('draw.fillRectangle(3, 3, 4, 4, "#ffffff");')
        js.run('draw.fillRoundRectangle(4, 4, 5, 5, 2, "#ffffff");')
        js.run('draw.circle(8, 8, 3, "#ffffff");')
        js.run('draw.fillCircle(12, 12, 3, "#ffffff");')
        js.run('draw.triangle(15, 15, 20, 15, 18, 20, "#ffffff");')
        js.run('draw.fillTriangle(22, 15, 27, 15, 24, 20, "#ffffff");')
        js.run('draw.char(30, 15, "A", "#ffffff", 0);')
        js.run('draw.text(3, 3, "MJS", "#ffffff", 0);')
        js.run("draw.swap();")
        screenshot_path = sim_runtime.host_path("sim_reports/mjs.bmp")
        _mkdir_p(_dirname(screenshot_path))
        js.run('draw.screenshot("sim_reports/mjs.bmp");')
        try:
            if os.stat(screenshot_path)[6] <= 54:
                raise RuntimeError("simulator mjs screenshot is empty")
        except OSError:
            raise RuntimeError("simulator mjs screenshot missing")

        js.run('let settings = import("settings");')
        expected_settings = (
            ("settings.anthropicApiKey", ""),
            ("settings.geminiApiKey", ""),
            ("settings.jblankedApiKey", ""),
            ("settings.localUrl", "http://127.0.0.1:8080/v1/chat/completions"),
            ("settings.screenBrightness", 100),
            ("settings.xaiApiKey", ""),
        )
        for expression, expected in expected_settings:
            if js.run(expression + ";") != expected:
                raise RuntimeError("simulator mjs setting mismatch: " + expression)
        # Native MJS converts returned arrays to Python dictionaries; inspect
        # the JavaScript length to test the actual settings array contract.
        if hasattr(js, "is_initialized"):
            js.run("let servers = settings.mcpServers;")
            if js.run("servers.length;") != 0:
                raise RuntimeError("simulator mjs MCP server defaults mismatch")
        elif js.run("settings.mcpServers;") != []:
            raise RuntimeError("simulator shim MCP server defaults mismatch")

        js.run('let storage = import("storage");')
        if not js.run('storage.write("sim_reports/mjs-bridge.txt", "native bridge");'):
            raise RuntimeError("simulator mjs storage write failed")
        if js.run('storage.size("sim_reports/mjs-bridge.txt");') != 13:
            raise RuntimeError("simulator mjs storage size mismatch")
        if js.run('storage.read("sim_reports/mjs-bridge.txt");') != "native bridge":
            raise RuntimeError("simulator mjs storage read mismatch")
        if js.run('storage.readChunk("sim_reports/mjs-bridge.txt", 7, 6);') != "bridge":
            raise RuntimeError("simulator mjs storage chunk mismatch")

        js.run('let http = import("http");')
        if not js.run('http.requestStart("https://example.com", "GET", "", "");'):
            raise RuntimeError("simulator mjs HTTP request failed")
        if js.run("http.isFinished();") is not True:
            raise RuntimeError("simulator mjs HTTP completion mismatch")
        response = js.run("http.getResponse(4096);")
        if not response or '"fixture"' not in response:
            raise RuntimeError("simulator mjs HTTP response mismatch")

        if not js.run('websocket.start("ws://example.com", 80);'):
            raise RuntimeError("simulator mjs WebSocket start failed")
        try:
            import time

            connected = False
            for _ in range(20):
                if js.run("websocket.isConnected();") is True:
                    connected = True
                    break
                time.sleep(0.01)
            if not connected:
                raise RuntimeError("simulator mjs WebSocket connection mismatch")
            if not js.run('websocket.send("hello");'):
                raise RuntimeError("simulator mjs WebSocket send failed")
            received = False
            for _ in range(20):
                if js.run("websocket.getResponse(2048);") == "hello":
                    received = True
                    break
                time.sleep(0.01)
            if not received:
                raise RuntimeError("simulator mjs WebSocket response mismatch")
        finally:
            if not js.run("websocket.stop();"):
                raise RuntimeError("simulator mjs WebSocket stop failed")

        js.run('log("native mjs log");')
        print(
            "[sim-check:ok] mjs native/shim battery video settings storage HTTP WebSocket LCD logging"
        )
    finally:
        try:
            for path in test_paths:
                sd_mp.remove(path)
        except Exception:
            pass
        sim_runtime.set_lcd(original_lcd)
        for name, value in original_state.items():
            setattr(sim_runtime, name, value)
        gc.collect()


def _write_error_file(path, exc):
    """Write exception details to an error log file."""
    if not path:
        return
    try:
        import sys as _sys

        with open(path, "w") as handle:
            handle.write("Picoware simulator exception\n")
            try:
                import sim_runtime

                handle.write(
                    "View: "
                    + str(getattr(sim_runtime, "_current_view_name", ""))
                    + "\n"
                )
            except Exception:
                pass
            handle.write("\n")
            try:
                _sys.print_exception(exc, handle)
            except Exception:
                handle.write(str(exc))
                handle.write("\n")
    except OSError:
        pass


def _wait_for_viewer_close(frame):
    """Block until the viewer quit signal appears."""
    quit_path = frame + ".quit"
    while True:
        try:
            os.stat(quit_path)
            return
        except OSError:
            pass
        time_sleep(0.1)


def _relaunch_self(reset_sd=False):
    """Restart the simulator process via micropython."""
    args = []
    for arg in sys.argv:
        args.append(_quote(str(arg)))
    if reset_sd and "--reset-sd" not in sys.argv:
        args.append("--reset-sd")
    cmd = (
        _interpreter_command()
        + " "
        + " ".join(args)
        + " >/tmp/picoware-sim-restart.log 2>&1 &"
    )
    os.system(cmd)


def time_sleep(seconds):
    """Sleep for the given number of seconds."""
    try:
        import time

        time.sleep(seconds)
    except Exception:
        pass


def _start_viewer(opts):
    """Build and launch the native SDL viewer, returning frame/key paths."""
    frame = opts["sd"] + "/sim_frame.rgb565"
    keys = opts["sd"] + "/sim_keys.txt"
    binary = THIS_DIR + "/viewer/sdl_fb_viewer"

    if not _build_native("viewer"):
        print("Could not build SDL viewer. Run: sh simulator/build.sh viewer")
        raise SystemExit

    try:
        os.remove(keys)
    except OSError:
        pass
    try:
        os.remove(frame + ".stop")
    except OSError:
        pass
    try:
        os.remove(frame + ".quit")
    except OSError:
        pass
    try:
        os.remove(frame + ".error")
    except OSError:
        pass
    try:
        os.remove(frame + ".status")
    except OSError:
        pass
    try:
        os.remove(frame + ".control")
    except OSError:
        pass
    try:
        os.remove(frame + ".log")
    except OSError:
        pass

    board_name = str(opts["board"]).lower().replace("_", "-")
    width, height = _simulator_display_size(board_name)
    cmd = (
        _quote(binary)
        + " "
        + _quote(frame)
        + " "
        + _quote(keys)
        + " "
        + str(opts["scale"])
        + " "
        + str(width)
        + " "
        + str(height)
        + " >/tmp/picoware-sim-viewer.log 2>&1 &"
    )
    os.system(cmd)
    return frame, keys


def main():
    """Picoware simulator entry point."""
    opts = _parse_args(sys.argv)
    _bootstrap_runtime(opts)
    _insert_path(ROOT)
    _insert_path(MICROPYTHON_DIR)
    _insert_path(HARDWARE_DIR)

    import sim_usocket
    import sim_tls

    sys.modules["usocket"] = sim_usocket
    sys.modules["socket"] = sim_usocket
    sys.modules["tls"] = sim_tls
    sys.modules["ssl"] = sim_tls
    if opts["reset_sd"]:
        _safe_reset_sd(opts["sd"])
    _mkdir_p(opts["sd"])

    if opts["sim_check"]:
        _run_sim_check(opts)
        return

    if opts["coverage"]:
        _run_coverage(opts)
        return

    viewer_frame = ""
    viewer_keys = ""
    if opts["viewer_dir"]:
        viewer_frame = opts["viewer_dir"] + "/frame.rgb565"
        viewer_keys = opts["viewer_dir"] + "/keys.txt"
    elif opts["viewer"]:
        viewer_frame, viewer_keys = _start_viewer(opts)

    import sim_runtime

    frame_limit = opts["exit_after_frames"]
    if not frame_limit and opts["headless"] and not opts["viewer"]:
        frame_limit = opts["frames"]

    sim_runtime.configure(
        ROOT,
        opts["sd"],
        opts["apps_source"],
        opts["scale"],
        opts["board"],
        frame_limit,
        opts["headless"],
        opts["trace_keys"],
        opts["trace_views"],
        opts["trace_imports"],
        opts["screenshot"],
        opts["viewer"],
        viewer_frame,
        viewer_keys,
        opts["network"],
        opts["bluetooth"],
        opts["audio"],
        opts["speed"],
        opts["fps"],
        opts["sd_profile"],
        opts["record"],
    )
    sim_runtime.set_script_expectations(opts["wait_view"], opts["assert_text"])
    if opts["capabilities"]:
        sim_runtime.print_capabilities()
        return
    _install_view_tracking()
    try:
        if opts["open"]:
            sim_runtime.request_open(opts["open"])
        if opts["app"]:
            sim_runtime.request_app(opts["app"])
        if opts["game"]:
            sim_runtime.request_game(opts["game"])

        delayed_input = bool(opts["open"] or opts["app"] or opts["game"])
        delayed_loops = 180 if opts["app"] or opts["game"] else 120
        if opts["keys_text"]:
            if delayed_input:
                sim_runtime.schedule_text(delayed_loops, opts["keys_text"])
            else:
                sim_runtime.enqueue_text(opts["keys_text"])
        if opts["keys"]:
            if delayed_input:
                sim_runtime.schedule_key_names(delayed_loops + 1, opts["keys"])
            else:
                sim_runtime.enqueue_key_names(opts["keys"])
        if opts["script"]:
            sim_runtime.run_script_file(opts["script"])
    except sim_runtime.LaunchTargetError as e:
        print("[sim:launch:fail]", e)
        raise SystemExit(2)

    restart_requested = False
    restart_reset_sd = False
    try:
        _run_main()
    except sim_runtime.StopSimulation:
        pass
    except sim_runtime.RestartSimulation as r:
        restart_requested = True
        restart_reset_sd = bool(getattr(r, "reset", False))
    except Exception as e:
        try:
            sys.print_exception(e)
        except Exception:
            print("Unhandled simulator exception:", e)
        if opts["viewer"] and viewer_frame:
            _write_error_file(viewer_frame + ".error", e)
            _wait_for_viewer_close(viewer_frame)
        else:
            _write_error_file(opts["sd"] + "/sim_error.txt", e)
        raise SystemExit(1)
    finally:
        try:
            sim_runtime.shutdown_audio_sidecars()
        except Exception:
            pass
        try:
            sim_runtime.finish_recording()
        except Exception:
            pass
        if opts["viewer"] and viewer_frame:
            try:
                with open(viewer_frame + ".stop", "w") as handle:
                    handle.write("stop\n")
            except OSError:
                pass
        gc.collect()
    if restart_requested:
        _relaunch_self(restart_reset_sd)


if __name__ == "__main__":
    main()
