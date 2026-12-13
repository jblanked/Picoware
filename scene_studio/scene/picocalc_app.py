# Pico Scene Studio SD app. Scene data follows the player.
from binascii import a2b_base64
import json
import deflate
from io import BytesIO
from time import ticks_ms, ticks_diff, ticks_add
from struct import unpack_from
from math import cos, sin, radians, atan2, sqrt, floor, ceil, pi
from gc import collect
import engine
from picoware.engine.level import Level
from picoware.system.vector import Vector
from picoware.system.buttons import BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_BACK, BUTTON_CENTER


class RoomGame(engine.Game):
    pass


_game = None
_arena = None
_logic = ()
_level = None
_objects = []
_batches = []
_ground = None
_terrain = []
# Level clips at 0.1 render units. On the steepest legal grid a slope can
# rise 128 units in 0.025 after scaling, close enough to disappear even at normal eye height.
# Scale the mesh and eye together to move that cut inside the eye clearance.
# A power of two preserves shared edges and the projected screen positions.
_LAND_SCALE = 4096
_sprites, _frames, _billboards = {}, {}, {}


def _unpack(encoded):
    packed = BytesIO(a2b_base64(encoded))
    size = unpack_from(">I", packed.read(4))[0]
    bits = 5
    while bits < 15 and (1 << bits) < size:
        bits += 1
    with deflate.DeflateIO(packed, deflate.ZLIB, bits) as stream:
        return stream.read(size)


def _mesh(encoded):
    data = _unpack(encoded)
    # Picoware drops the native wrapper without releasing PSRAM triangles.
    # Use GC-owned buffers so replacing a room can reclaim the entire mesh.
    mesh = engine.Sprite3D(False)
    if not mesh.reserve_triangles(len(data) // 38):
        raise MemoryError("Could not load a room mesh")
    mesh.set_depth_sort_enabled(False)
    for offset in range(0, len(data), 38):
        if not mesh.add_triangle(*unpack_from("<9fH", data, offset), False):
            raise MemoryError("Could not load a room mesh")
    return mesh


def _mesh_batches(rows):
    return [(owner, caster, _mesh(data)) for owner, caster, data in rows]


def _collider(row):
    x, z, height, encoded = row
    data = _unpack(encoded)
    low = [float("inf")] * 3
    high = [-float("inf")] * 3
    for offset in range(0, len(data), 38):
        face = unpack_from("<9fH", data, offset)
        for i in range(9):
            axis = i % 3
            low[axis] = min(low[axis], face[i])
            high[axis] = max(high[axis], face[i])
    return x, z, low, high, height, data


def _ground_at(x, z):
    top = 0
    for ox, oz, base, cs, sn, grid in _terrain:
        dx, dz = x-ox, z-oz
        n, width, depth, _, sy, heights, _ = grid
        u = ((cs*dx+sn*dz)/width+.5)*n
        v = ((cs*dz-sn*dx)/depth+.5)*n
        if 0 <= u <= n and 0 <= v <= n:
            top = max(top, base+sy*_sample_grid(n, heights, u, v))
    return top


def _sample_grid(n, heights, x, z):
    if x >= n or z >= n:
        return 0
    k = (int(z)*(n+1)+int(x))*2
    x, z = x-int(x), z-int(z)
    a, b = unpack_from("<HH", heights, k)
    c, d = unpack_from("<HH", heights, k+2*(n+1))
    if x+z <= 1:
        return .01*(a*(1-x-z)+b*x+c*z)
    return .01*(d*(x+z-1)+b*(1-z)+c*(1-x))


def _terrain_chunk(grid, colors):
    # Shared sample grid, native render mesh per chunk, no triangle colliders.
    n, width, depth, side, rise, heights, meshes = grid
    across = n//side
    x0 = len(meshes)%across*side
    z0 = len(meshes)//across*side
    mesh = engine.Sprite3D(False)
    if not mesh.reserve_triangles(2*side*side):
        raise MemoryError("Could not load terrain")
    mesh.set_depth_sort_enabled(True)
    sx, sy, sz = width*_LAND_SCALE, rise*.01*_LAND_SCALE, depth*_LAND_SCALE
    pos = 0
    for j in range(z0, z0+side):
        z, t = (j/n-.5)*sz, ((j+1)/n-.5)*sz
        for i in range(x0, x0+side):
            x, r = (i/n-.5)*sx, ((i+1)/n-.5)*sx
            k = 2*(j*(n+1)+i)
            a, b = unpack_from("<HH", heights, k)
            c, d = unpack_from("<HH", heights, k+2*(n+1))
            first, second = unpack_from("<HH", colors, pos)
            pos += 4
            if not (mesh.add_triangle(x,a*sy,z, x,c*sy,t, r,b*sy,z, first,False)
                    and mesh.add_triangle(r,d*sy,t, r,b*sy,z, x,c*sy,t, second,False)):
                raise MemoryError("Could not create terrain triangles")
    meshes.append((((x0+side*.5)/n-.5)*width, ((z0+side*.5)/n-.5)*depth, mesh))


def _draw_terrain(direction):
    order = []
    for index, (ox, oz, base, cs, sn, grid) in enumerate(_terrain):
        n, width, depth, side, _, _, meshes = grid
        dx, dz = _x-ox, _z-oz
        x, z = cs*dx+sn*dz, cs*dz-sn*dx
        fx = cs*direction.x+sn*direction.y
        fz = cs*direction.y-sn*direction.x
        reach = .5*side/n*(abs(fx)*width+abs(fz)*depth)
        eye = Vector(x*_LAND_SCALE, z*_LAND_SCALE)
        aim = Vector(fx, fz)
        height = (_eye_height-base)*_LAND_SCALE
        for i, (cx, cz, mesh) in enumerate(meshes):
            distance = (cx-x)*fx+(cz-z)*fz
            if distance+reach > 0:
                order.append((-distance, index, i, mesh, eye, aim, height))
    order.sort()
    for _, _, _, mesh, eye, aim, height in order:
        _level.render_3d_sprite(mesh, eye, aim, height)


def _load_room(name, vm=None):
    global _room, _ground, _x, _z, _heading, _hidden, _inside
    global _terrain, _eye_offset, _eye_height, _room_time, _batches, _arena, _logic
    _logic = ()
    _arena = None
    _sprites.clear()
    _billboards.clear()
    _frames.clear()
    _objects.clear()
    _batches = []
    _events.clear()
    _ground = None
    _terrain.clear()
    collect()
    grids = []
    # Seek directly to this room's data in the generated app on SD.
    with open(__file__, "rb") as source:
        source.seek(ROOMS[name])
        while True:
            offset = source.tell()
            line = source.readline()
            if line == b"#@end\n":
                break
            tag, raw = line[2:].split(b" ", 1)
            if tag == b"frame":
                # Frames follow their sprite record in pose/direction order.
                _frames[sprite_id][2].append(offset)
                continue
            row = json.loads(raw)
            if tag == b"start":
                _x, _z, degrees, _eye_offset = row
                _heading = radians(degrees)
            elif tag == b"grid":
                grid = row + [bytearray(2*(row[0]+1)**2), []]
                grids.append(grid)
            elif tag == b"heights":
                data = _unpack(row[1])
                grid[5][row[0]:row[0]+len(data)] = data
            elif tag == b"land":
                _terrain_chunk(grid, _unpack(row[0]))
            elif tag == b"terrain":
                row[5] = grids[row[5]]
                _terrain.append(row)
                _objects.append(None)  # Keep prop/event indices aligned.
            elif tag == b"rules":
                _logic = row
            elif tag == b"arena":
                _arena = Arena(row)
            elif tag == b"rival":
                _objects.append(None)
            elif tag == b"sprite":
                sprite_id = row[0]
                _sprites[sprite_id] = row[1:] + [0, 0]  # pose and fractional frame (thousandths)
                _frames[sprite_id] = [-1, None, []]
            elif tag == b"billboard":
                sprite, x, z, bottom, yaw, sx, sy, sz = row
                yaw = radians(yaw)
                row[4] = yaw
                _billboards[len(_objects)] = row
                rx = sqrt((sx*cos(yaw))**2+(sz*sin(yaw))**2)/2
                rz = sqrt((sx*sin(yaw))**2+(sz*cos(yaw))**2)/2
                _objects.append((x,z,(-rx,0,-rz),(rx,sy,rz),bottom,None))
            elif tag == b"mesh":
                _objects.append(_collider(row))
            elif tag == b"event":
                _events[row[0]] = row[1]
            elif tag == b"nodes":
                # Reserve the exact index before mesh allocations fragment the heap.
                # Growing a 256-entry list would require a contiguous 2 KiB block.
                _batches = [None] * row[0]
                node_index = 0
            elif tag == b"node":
                row[6] = _mesh_batches(row[6])
                _batches[node_index] = row
                node_index += 1
            elif tag == b"ground":
                _ground = _mesh_batches(row)
    _room_time = ticks_ms()
    _eye_height = _eye_offset + _ground_at(_x, _z)
    _room = name
    _hidden = {i for i, e in _events.items() if e["remove"] and (name, e["id"]) in _done}
    _inside = set()
    collect()
    _trigger(vm, "start")


def _trigger(vm, event):
    if _logic and not _ending:
        _rules(vm,event,_logic,_arena.score if _arena else 0,_inventory,_arena)


def _restart(vm):
    global _ending, _message, _prompt
    _inventory.clear()
    _done.clear()
    _ending, _message, _prompt = "", "", ""
    _load_room(ENTRY, vm)
    if not _ending:
        _feedback(False, vm)
    if _arena:
        _arena.update(False, vm)


def start(vm):
    global _game, _level, _events, _inventory, _done, _message, _prompt, _held
    _events, _inventory, _done = {}, set(), set()
    _message, _prompt, _held = "", "", False
    try:
        if HAS_CHIME:
            _prepare_chime(vm)
        size = vm.draw.size
        _game = RoomGame("Room", size, 65535, 0, None, None, None, None, vm.draw)
        _level = Level("Room", size, _game)
        _restart(vm)
        _draw(vm.draw)
        return True
    except Exception:
        stop(vm)
        raise


def _feedback(interact, vm):
    global _ending
    global _message, _deadline, _prompt, _inside
    previous = _prompt
    _prompt = ""
    dirty = False
    nearby = set()
    closest = None
    best = float("inf")
    touched = None
    ground = _ground_at(_x, _z)
    for i, rule in _events.items():
        if (_room, rule["id"]) in _done:
            continue
        x, z, low, high, height, _ = _objects[i]
        if high[1]+height < ground or low[1]+height > ground+1.4:
            continue
        dx = max(0, low[0]+x-_x, _x-high[0]-x)
        dz = max(0, low[2]+z-_z, _z-high[2]-z)
        distance = dx*dx + dz*dz
        if rule["trigger"] == "touch" and distance <= .25**2:
            if i in _inside:
                nearby.add(i)
            elif touched is None:
                touched = i
        elif rule["trigger"] == "interact" and distance <= 1.4**2 and distance < best:
            closest, best = i, distance
    _inside = nearby
    if closest is not None:
        _prompt = "Center: " + (_events[closest]["prompt"] or "Interact")
    chosen = closest if interact and closest is not None else touched
    if chosen is not None:
        rule = _events[chosen]
        if chosen == touched:
            _inside.add(chosen)
        passed = not rule["required"] or rule["required"] in _inventory
        _message = rule["message"] if passed else rule["otherwise"]
        _deadline = ticks_add(ticks_ms(), 2500)
        if passed:
            if rule.get("sound"):
                _play_chime(vm)
            if rule["give"]:
                _inventory.add(rule["give"])
            if rule["once"] or rule["remove"]:
                _done.add((_room, rule["id"]))
                if chosen == closest:
                    _prompt = ""
            if rule["remove"]:
                _hidden.add(chosen)
            _trigger(vm,rule["trigger"])
            if rule["give"]:
                _trigger(vm,"pickup")
            if _ending:
                return True
            if rule.get("finish"):
                _ending = _message or "Level complete"
                _prompt = ""
            elif rule["destination"]:
                _load_room(rule["destination"],vm)
                _prompt = ""
        dirty = True
    elif _message and ticks_diff(ticks_ms(), _deadline) >= 0:
        _message = ""
        dirty = True
    return dirty or previous != _prompt


def _label(draw, text, x, y, width):
    draw.fill_rectangle(Vector(x, y), Vector(width, 16), 0x1082)
    draw.text(Vector(x+3, y+1), text, 0xffff)


def _overlay(draw):
    width, height = int(draw.size.x), int(draw.size.y)
    item, corner = HUD["item"], HUD["corner"]
    if item and item in _inventory:
        w = min(width-8, int(draw.len(item))+19)
        x = width-w-4 if corner.endswith("right") else 4
        y = height-20 if corner.startswith("Bottom") else 4
        _label(draw, "", x, y, w)
        draw.fill_rectangle(Vector(x+3,y+4),Vector(5,5),0xff40)
        draw.fill_rectangle(Vector(x+7,y+6),Vector(6,2),0xff40)
        draw.fill_rectangle(Vector(x+11,y+7),Vector(2,3),0xff40)
        draw.text(Vector(x+16,y+1),item,0xffff)
    y = height-20
    if item in _inventory and corner.startswith("Bottom"):
        y -= 18
    if _ending:
        y = height//2+34
        _label(draw, "Center to play again", (width-int(draw.len("Center to play again"))-6)//2, y,
               int(draw.len("Center to play again"))+6)
        y -= 28
    for text in (_prompt, _ending if _ending else _message):
        if text:
            lines = []
            while int(draw.len(text)) > width-14:
                end = len(text)-1
                while end>1 and int(draw.len(text[:end])) > width-14:
                    end -= 1
                space = text[:end+1].rfind(" ")
                if space > 0:
                    end = space
                lines.append(text[:end])
                text = text[end:].lstrip()
            lines.append(text)
            for line in reversed(lines):
                w = int(draw.len(line))+6
                _label(draw, line, (width-w)//2, y, w)
                y -= 18


def _blocked(x, z):
    if abs(x) > 420 or abs(z) > 420:
        return True
    if _arena and _arena.occupied(x,z):
        return True
    ground = _ground_at(x, z)
    if _terrain and ground-_ground_at(_x, _z) > sqrt((x-_x)**2+(z-_z)**2)+.00001:
        return True
    for i, collider in enumerate(_objects):
        if collider is None:
            continue
        cx, cz, low, high, height, data = collider
        if i in _hidden or (i in _events and _events[i]["trigger"] == "touch"):
            continue
        px, pz = x - cx, z - cz
        if high[1]+height <= ground or low[1]+height >= ground+1.4:
            continue
        if not (low[0]-.22 <= px <= high[0]+.22 and low[2]-.22 <= pz <= high[2]+.22):
            continue
        if data is None:
            _, _, _, _, yaw, sx, _, sz = _billboards[i]
            lx, lz = px*cos(yaw)+pz*sin(yaw), -px*sin(yaw)+pz*cos(yaw)
            if (lx/(sx/2+.22))**2 + (lz/(sz/2+.22))**2 <= 1:
                return True
            continue
        for offset in range(0, len(data), 38):
            f = unpack_from("<9fH", data, offset)
            positive = negative = False
            for i in (0, 3, 6):
                j = (i+3) % 9
                dx, dz = f[j]-f[i], f[j+2]-f[i+2]
                ox, oz = px-f[i], pz-f[i+2]
                side = dx*oz - dz*ox
                positive |= side > 0
                negative |= side < 0
                square = dx*dx + dz*dz
                t = max(0, min(1, (ox*dx+oz*dz)/square)) if square else 0
                if (ox-t*dx)**2 + (oz-t*dz)**2 <= .22**2:
                    return True
            if positive != negative:
                return True
    return False


def _clip(poly, a, b, c):
    """Keep the part of a convex screen polygon where a*x + b*y + c >= 0."""
    result = []
    x, y = poly[-1]
    d = a*x + b*y + c
    for u, v in poly:
        e = a*u + b*v + c
        if (d < 0) != (e < 0):
            t = d / (d - e)
            result.append((x + t*(u-x), y + t*(v-y)))
        if e >= 0:
            result.append((u, v))
        x, y, d = u, v, e
    return result


def _advance_sprites():
    # Keep one clock per asset. If a render took several frame periods, show the
    # next pose once instead of skipping a whole loop on a slow display.
    global _room_time
    now = ticks_ms()
    elapsed = max(0, ticks_diff(now, _room_time))
    _room_time = now
    changed = False
    for sprite in _sprites.values():
        count, fps, loop = sprite[2], sprite[3], sprite[4]
        if count == 1 or (not loop and sprite[6] == count-1):
            continue
        sprite[7] += elapsed * fps
        if sprite[7] >= 1000:
            sprite[7] %= 1000
            sprite[6] = (sprite[6] + 1) % count
            changed = True
    return changed


def _sprite_views(draw, fx, fz):
    width, height = int(draw.size.x), int(draw.size.y)
    views = []
    sampled = {}
    for index, obj in _billboards.items():
        if index in _hidden:
            continue
        sprite, x, z, bottom, yaw, sx, sy, sz = obj
        dx, dz = x - _x, z - _z
        depth = fx*dx + fz*dz
        if depth <= .1:
            continue
        side, directions, _, _, _, zero, pose, _ = _sprites[sprite]
        angle = atan2(-dz, -dx)
        scale = height / depth
        local = angle - yaw
        w = scale * sqrt((sx*sin(local))**2 + (sz*cos(local))**2)
        h = scale * sy
        left = width*.5 + (fx*dz-fz*dx)*scale - w*.5
        top = height*.5 - (bottom+sy-_eye_height)*scale
        l, t = max(0,left), max(0,top)
        r, b = min(width,left+w), min(height,top+h)
        if r-l < 1 or b-t < 1:
            continue
        direction = floor((local-radians(zero))*directions/(2*pi)+.5) % directions
        frame = pose*directions + direction
        cached = _frames[sprite]
        # Repeated instances share a frame even when other directions intervene.
        # Only one frame per asset persists between draws.
        key = sprite * 8 + direction
        if key not in sampled:
            if cached[0] != frame:
                with open(__file__, "rb") as source:
                    source.seek(cached[2][frame])
                    encoded = json.loads(source.readline()[8:])[1]
                cached[0], cached[1] = frame, _unpack(encoded)
            sampled[key] = cached[1]
        # World-space origin for the screen's (0,0) on this billboard plane.
        ox = _x + fx*depth + fz*width/(2*scale)
        oz = _z + fz*depth - fx*width/(2*scale)
        oy = _eye_height + height/(2*scale)
        views.append((depth, (left,top,w,h,side,sampled[key],ox,oy,oz,scale),
                      [(l,t),(r,t),(r,b),(l,b)]))
    views.sort(key=lambda view: -view[0])
    return views


def _draw_sprite_part(draw, info, poly):
    left, top, w, h, side, frame = info[:6]
    xmin, xmax = min(p[0] for p in poly), max(p[0] for p in poly)
    ymin, ymax = min(p[1] for p in poly), max(p[1] for p in poly)
    first = max(0, int((xmin-left)*side/w))
    last = min(side, ceil((xmax-left)*side/w))
    for row in range(max(0,int((ymin-top)*side/h)), min(side,ceil((ymax-top)*side/h))):
        y0, y1 = max(ymin,top+h*row/side), min(ymax,top+h*(row+1)/side)
        strip = _clip(poly, 0,1,-y0)
        if strip:
            strip = _clip(strip, 0,-1,y1)
        if len(strip)<3:
            continue
        x = first
        while x < last:
            pixel = row*side+x
            if not (frame[side*side+pixel//8] & (128 >> (pixel%8))):
                x += 1
                continue
            color = frame[pixel]
            end = x+1
            while end < last:
                i = row*side+end
                if frame[i]!=color or not frame[side*side+i//8] & (128 >> (i%8)):
                    break
                end += 1
            shape = _clip(strip, 1,0,-(left+w*x/side))
            if shape:
                shape = _clip(shape, -1,0,left+w*end/side)
            if len(shape)>=3:
                rgb = ((color>>5)*31//7<<11) | (((color>>2)&7)*9<<5) | ((color&3)*31//3)
                points = [Vector(int(u),int(v)) for u,v in shape]
                for n in range(2,len(points)):
                    draw.fill_triangle(points[0],points[n-1],points[n],rgb)
            x = end


def _split_views(views, node, fx, fz):
    # Clip camera-facing sprites on the same BSP planes as the fixed meshes.
    front, back = [], []
    nx, ny, nz, offset = node[:4]
    for depth, info, poly in views:
        ox, oy, oz, scale = info[6:]
        a, b, c = (-nx*fz+nz*fx)/scale, -ny/scale, nx*ox+ny*oy+nz*oz-offset
        distances = [a*x+b*y+c for x,y in poly]
        if min(distances) >= 0:
            front.append((depth,info,poly))
        elif max(distances) <= 0:
            back.append((depth,info,poly))
        else:
            front.append((depth,info,_clip(poly,a,b,c)))
            back.append((depth,info,_clip(poly,-a,-b,-c)))
    return front, back


def _draw(draw):
    global _last_draw
    _last_draw = ticks_ms()
    direction = Vector(cos(_heading), sin(_heading))
    eye = Vector(_x, _z)
    size = draw.size
    draw.fill_screen(0x10c5 if _arena else 0x5D9F)
    horizon = int(size.y * .52)
    draw.fill_rectangle(Vector(0, horizon), Vector(size.x, size.y-horizon), 0x31ec if _arena else 0xBDF7)
    def render_batches(groups):
        for owner, caster, mesh in groups:
            if owner not in _hidden and caster not in _hidden:
                _level.render_3d_sprite(mesh, eye, direction, _eye_height)
    if _ground:
        render_batches(_ground)
    if _terrain:
        _draw_terrain(direction)
    views = _sprite_views(draw, direction.x, direction.y) if _billboards else []
    # Missing children are leaves containing only the clipped sprite fragments.
    stack = [(0 if _batches else -1, views)]
    while stack:
        index, parts = stack.pop()
        if index == -1:
            for _, info, poly in parts:
                _draw_sprite_part(draw, info, poly)
            continue
        if index < -1:
            render_batches(_batches[-index-2][6])
            continue
        node = _batches[index]
        nx, ny, nz, offset, near, far, _ = node
        front, back = _split_views(parts, node, direction.x, direction.y) if parts else ((),())
        if nx*_x + ny*_eye_height + nz*_z < offset:
            near, far, front, back = far, near, back, front
        if near >= 0 or front:
            stack.append((near, front))
        stack.append((-index-2, ()))
        if far >= 0 or back:
            stack.append((far, back))
    if _arena:
        _arena.draw(draw,eye,direction)
    _overlay(draw)
    draw.swap()


def run(vm):
    global _x, _z, _heading, _held, _eye_height
    button = vm.button
    if button == BUTTON_BACK:
        vm.back()
        return
    interact = button == BUTTON_CENTER and not _held
    _held = button == BUTTON_CENTER
    if _ending:
        if interact:
            _restart(vm)
            _draw(vm.draw)
        return
    if button in (BUTTON_LEFT, BUTTON_RIGHT):
        _heading += .12 if button == BUTTON_RIGHT else -.12
    elif button in (BUTTON_UP, BUTTON_DOWN):
        step = .19 if button == BUTTON_UP else -.19
        x, z = _x + step*cos(_heading), _z + step*sin(_heading)
        if _terrain:
            grade = (_ground_at(x,z)-_ground_at(_x,_z))/abs(step)
            step *= max(.85,min(1.15,1-.25*grade))
            x, z = _x + step*cos(_heading), _z + step*sin(_heading)
        if not _blocked(x, _z):
            _x = x
        if not _blocked(_x, z):
            _z = z
        _eye_height = _eye_offset + _ground_at(_x, _z)
    dirty = _feedback(interact, vm)
    if _arena and not _ending:
        if interact or button in (BUTTON_UP,BUTTON_DOWN,BUTTON_LEFT,BUTTON_RIGHT) or ticks_diff(ticks_ms(),_last_draw)>=65:
            _arena.update(interact,vm)
            dirty = _arena.started or dirty
    animate = _billboards and _advance_sprites()
    if dirty or animate or button in (BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT):
        _draw(vm.draw)


def stop(vm):
    global _game, _level, _objects, _batches, _ground, _arena, _terrain
    _arena = None
    _objects = []
    _batches = []
    _ground = None
    _terrain.clear()
    _events.clear()
    _sprites.clear()
    _frames.clear()
    _billboards.clear()
    _done.clear()
    _inventory.clear()
    _level = None
    _game = None
    collect()
