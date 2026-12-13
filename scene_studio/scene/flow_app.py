# Included only for projects with a saved Game Flow.
from gc import collect

_level_start, _level_run, _level_stop = start, run, stop
_screen = None


def _record(offset):
    with open(__file__, "rb") as source:
        source.seek(offset)
        return json.loads(a2b_base64(source.readline()[7:]))


def _caption(draw, text, y, color=0xffff):
    if not text:
        return
    x = max(0, (320-int(draw.len(text)))//2)
    draw.text(Vector(x+1, y+1), text, 0)
    draw.text(Vector(x, y), text, color)


def _screen_draw(draw, elapsed=0, buttons_only=False):
    kind = _screen["kind"]
    if not buttons_only:
        draw.fill_screen(0x10e4)
        if "image" in _screen:
            with open(__file__, "rb") as source:
                source.seek(_screen["image"])
                for y in range(0, 320, 4):
                    draw.image_bytearray(Vector(0,y), Vector(320,4), a2b_base64(source.readline()[6:]))
    title = _screen.get("title","")
    if kind in ("menu","over"):
        if not buttons_only:
            _caption(draw,title,46,0xff51)
        choices = _screen["choices"]
        for i, label in enumerate(choices):
            y = 172 - 16*len(choices) + 32*i
            draw.fill_rectangle(Vector(32,y),Vector(256,28),0x2410 if i==_choice else 0x1926)
            _caption(draw,label,y+6,0xff51 if i==_choice else 0xffff)
    elif kind=="credits":
        lines = title.split("\n")
        y = 314-(306+len(lines)*24)*elapsed//_screen["ms"]
        for line in lines:
            if 0<=y<=300:
                _caption(draw,line,y)
            y += 24
    elif kind=="fade":
        t = min(31,62*elapsed//_screen["ms"])
        t = min(t,62-62*elapsed//_screen["ms"])
        draw.fill_screen(0)
        _caption(draw,title,150,t*0x0841)
    else:
        _caption(draw,title,268 if "image" in _screen else 150)
    draw.swap()


def _visit(vm, target):
    global _screen, _choice, _since, _frame_time, _previous, _failed, _mode, _center_held, _held, ENTRY, GAME
    if _screen and _screen["kind"]=="level":
        _level_stop(vm)
        if TILES:
            GAME = None
        collect()
    _screen = _record(FLOW[target])
    _choice = 0
    kind = _screen["kind"]
    _previous = vm.button
    if kind=="exit":
        vm.back()
        return
    if kind=="level":
        _failed = False
        if TILES:
            GAME = _record(_screen["map"])
            _level_start(vm)
            _mode = "walking"
            _center_held = True
            _trigger(vm,"start")
            _draw(vm)
        else:
            ENTRY = _screen["scene"]
            _level_start(vm)
            _held = True
    else:
        _screen_draw(vm.draw)
        _since = _frame_time = ticks_ms()


def start(vm):
    global _screen
    _screen = None
    _visit(vm, _record(FLOW["start"])["to"][0])
    return True


def run(vm):
    global _choice, _previous, _frame_time
    key = vm.button
    press = key != _previous
    _previous = key
    if key==BUTTON_BACK:
        vm.back()
        return
    kind = _screen["kind"]
    confirm = press and key==BUTTON_CENTER
    if kind=="level":
        done = _mode=="won" if TILES else bool(_ending)
        if not done:
            _level_run(vm)
        elif confirm:
            level = LEVELS.get(_room) if not TILES else None
            node = _record(FLOW[level]) if level else _screen
            failed = _failed or (not TILES and _arena and _arena.shield<=0)
            target = node["to"][1 if failed else 0]
            _visit(vm,target or LEVELS[node["scene"]])
    elif kind in ("menu","over"):
        if confirm:
            _visit(vm,_screen["to"][_choice])
        elif press and key in (BUTTON_UP,BUTTON_DOWN):
            _choice = (_choice+(1 if key==BUTTON_DOWN else -1)) % len(_screen["to"])
            _screen_draw(vm.draw,0,True)
    elif kind!="exit":
        now = ticks_ms()
        elapsed = ticks_diff(now,_since)
        if elapsed>=_screen["ms"] or (confirm and _screen.get("skip",True)):
            _visit(vm,_screen["to"][0])
        elif kind in ("credits","fade") and ticks_diff(now,_frame_time)>=40:
            _screen_draw(vm.draw,elapsed)
            _frame_time = now


def stop(vm):
    global _screen, GAME
    if _screen and _screen["kind"]=="level":
        _level_stop(vm)
        if TILES:
            GAME = None
    _screen = None
    collect()
