# Picoware tile collection game. The editor embeds the map and indexed sprites below.
import json
from binascii import a2b_base64
from time import ticks_ms, ticks_diff, ticks_add
from picoware.system.vector import Vector
from picoware.system.buttons import BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_CENTER, BUTTON_BACK

_DIRECTIONS = {BUTTON_UP: (0, -1), BUTTON_DOWN: (0, 1),
               BUTTON_LEFT: (-1, 0), BUTTON_RIGHT: (1, 0)}
_PALETTE = (0, 0xff99, 0xeda9, 0x5dd5)


def _restart():
    global _player, _gems, _total, _score, _items, _message, _ending
    _items, _message, _ending = set(), "", ""
    _gems = set()
    for y, row in enumerate(GAME["rows"]):
        for x, tile in enumerate(row):
            if tile == "P":
                _player = (x, y)
            elif tile == "*":
                _gems.add((x, y))
    _total = len(_gems)
    _score = 0


def _trigger(vm, event):
    global _mode
    if GAME.get("rules"):
        _rules(vm,event,GAME["rules"],_score,_items)
        if _ending:
            _mode = "won"


def _spans(frame):
    # Draw runs of identical pixels with one LCD call per run.
    spans = []
    for y in range(8):
        x = 0
        while x < 8:
            color = int(frame[y * 8 + x])
            end = x + 1
            while end < 8 and frame[y * 8 + end] == frame[y * 8 + x]:
                end += 1
            if color:
                spans.append((x, y, end, _PALETTE[color]))
            x = end
    return spans


def _draw_sprite(draw, x, y, cell, sprite):
    for left, top, end, color in _sprites[sprite]:
        px, py = left * cell // 8, top * cell // 8
        draw.fill_rectangle(Vector(x + px, y + py), Vector(end * cell // 8 - px, (top+1)*cell//8-py), color)


def _center(draw, text, y, color):
    draw.text(Vector(max(0,(int(draw.size.x)-int(draw.len(text)))//2), y), text, color)


def _draw(vm):
    draw = vm.draw
    width, height = int(draw.size.x), int(draw.size.y)
    draw.fill_screen(0x1146)
    if _mode != "walking":
        if _mode == "title":
            _center(draw, GAME["title"], height//2-34, 0xffff)
            _center(draw, "Collect every gem", height//2-9, 0xff99)
            _center(draw, "Center to start", height//2+22, 0xffff)
        else:
            _center(draw, _ending or "All gems collected", height//2-34, 0xff99)
            _center(draw, "Score %d / %d" % (_score, _total), height//2-9, 0xffff)
            _center(draw, "Center to restart", height//2+22, 0xffff)
    else:
        rows = GAME["rows"]
        cell = min((width-8)//len(rows[0]), (height-28)//len(rows))
        ox = (width-cell*len(rows[0]))//2
        oy = (height+20-cell*len(rows))//2
        if _message and ticks_diff(ticks_ms(),_deadline)<0:
            _center(draw,_message,oy-18,0xffff)
        else:
            draw.text(Vector(ox, oy-18), "Score  %d / %d" % (_score, _total), 0xffff)
        for y, row in enumerate(rows):
            for x, tile in enumerate(row):
                px, py = ox+x*cell, oy+y*cell
                color = 0x2348 if (x+y)%2 else 0x29e8
                draw.fill_rectangle(Vector(px,py), Vector(cell,cell), color)
                if tile == "#":
                    draw.fill_rectangle(Vector(px+1,py+1),Vector(cell-2,cell-2),0x432d)
                    draw.fill_rectangle(Vector(px+1,py+1),Vector(cell-2,max(1,cell//8)),0x74b3)
                elif (x,y) in _gems:
                    _draw_sprite(draw,px,py,cell,2+_frame)
        _draw_sprite(draw,ox+_player[0]*cell,oy+_player[1]*cell,cell,_frame)
    draw.swap()


def start(vm):
    global _mode, _frame, _last_frame, _center_held, _sprites
    _mode, _frame, _last_frame = "title", 0, ticks_ms()
    _center_held = False
    if GAME["sound"] or any(r[3]=="chime" for r in GAME.get("rules",())):
        _prepare_chime(vm)
    _sprites = [_spans(frame) for frame in GAME["frames"]]
    _restart()
    _draw(vm)
    return True


def run(vm):
    global _mode, _frame, _last_frame, _center_held, _score, _player
    key = vm.button
    if key == BUTTON_BACK:
        vm.back()
        return
    confirm = key == BUTTON_CENTER and not _center_held
    _center_held = key == BUTTON_CENTER
    now = ticks_ms()
    if _mode != "walking":
        if confirm:
            _restart()
            _mode, _frame, _last_frame = "walking", 0, now
            _trigger(vm,"start")
            _draw(vm)
        return
    changed = False
    if key in _DIRECTIONS:
        dx, dy = _DIRECTIONS[key]
        x, y = _player[0]+dx, _player[1]+dy
        rows = GAME["rows"]
        if 0 <= y < len(rows) and 0 <= x < len(rows[y]) and rows[y][x] != "#":
            _player = (x, y)
            changed = True
            _trigger(vm,"step")
            if _mode=="walking" and _player in _gems:
                _gems.remove(_player)
                _score += 1
                if GAME["sound"]:
                    _play_chime(vm)
                _trigger(vm,"pickup")
                if not _gems:
                    _mode = "won"
    if ticks_diff(now, _last_frame) >= 240:
        _frame ^= 1
        _last_frame = now
        changed = True
    if changed:
        _draw(vm)


def stop(vm):
    global _sprites, _gems
    _sprites = []
    _gems = set()
