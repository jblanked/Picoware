"""Drive the SD player's actual timing and idle redraw functions with a simulated clock."""
import ast
from pathlib import Path
from types import SimpleNamespace

runtime = Path(__file__).resolve().parents[1] / "scene/picocalc_app.py"
source = ast.parse(runtime.read_text(encoding="utf-8"))
# Leave out hardware imports and display code so this also runs in desktop CI.
source.body = [f for f in source.body if isinstance(f, ast.FunctionDef)
               and f.name in ("_advance_sprites", "run")]


def playback(fps, loop, interval):
    sprite = [16, 4, 2, fps, loop, 0, 0, 0]
    shown = [0]
    env = dict(_room_time=0, _sprites={0: sprite}, _billboards={0: True}, _ending="", _held=False,
               _feedback=lambda *args: False, _arena=None, ticks_ms=lambda: now,
               ticks_diff=lambda end, start: end-start, _draw=lambda draw: shown.append(sprite[6]),
               BUTTON_UP=1, BUTTON_DOWN=2, BUTTON_LEFT=3, BUTTON_RIGHT=4, BUTTON_CENTER=5, BUTTON_BACK=6)
    exec(compile(source, str(runtime), "exec"), env)
    vm = SimpleNamespace(button=0, draw=None)
    for now in range(interval, 1001, interval):
        env["run"](vm)
    return shown


for rate in (8, 12, 20, 60):
    assert playback(rate, True, 10) == [i % 2 for i in range(rate+1)]
    assert playback(rate, False, 10) == [0, 1]
assert playback(20, True, 100) == [i % 2 for i in range(11)]
