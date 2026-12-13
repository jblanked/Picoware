# Execute the same validated rows as the desktop rule editor.
def _rules(vm, trigger, rows, score, items, arena=None):
    global _message, _ending, _deadline, _failed
    for event, test, value, action, arg in rows:
        if trigger != event:
            continue
        if ((test=="has" and value not in items) or (test=="lacks" and value in items)
                or (test=="score" and int(value)!=score)
                or (test=="shield" and (not arena or int(value)!=arena.shield))):
            continue
        if action=="give":
            items.add(arg)
        elif action=="take":
            items.discard(arg)
        elif action=="chime":
            _play_chime(vm)
        elif action=="heal" and arena:
            arena.shield = min(arena.maximum, arena.shield+int(arg))
        elif action=="message":
            _message = arg
            _deadline = ticks_add(ticks_ms(),2500)
        elif action in ("finish","fail"):
            _failed = action=="fail"
            _ending = arg
            break
