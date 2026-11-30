"""In-process PicoChess lobby and relay for offline simulator sockets."""

import json

_rooms = {}
_next_room = 0


def _json(value, status="200 OK"):
    from sim_usocket import _bytes_response
    return _bytes_response(json.dumps(value).encode(), "application/json", status)


def _upgrade(room, request, sock):
    from hashlib import sha1
    from binascii import b2a_base64

    if room not in _rooms:
        return _json({"error": "Lobby not found"}, "404 Not Found")
    peers = _rooms[room]["peers"]
    if len(peers) >= 2:
        return _json({"error": "Game full"}, "409 Conflict")
    for line in request.split(b"\r\n")[1:]:
        if line.lower().startswith(b"sec-websocket-key:") and sock is not None:
            key = line.split(b":", 1)[1].strip()
            digest = sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest()
            sock._peers = peers
            peers.append(sock)
            return (b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                    b"Connection: Upgrade\r\nSec-WebSocket-Accept: "
                    + b2a_base64(digest).strip() + b"\r\n\r\n")
    return _json({"error": "Missing WebSocket key"}, "400 Bad Request")


def respond(method, path, request, sock):
    global _next_room
    if path.startswith("/ws/"):
        return _upgrade(path.rstrip("/").rsplit("/", 1)[-1], request, sock)

    route = path[len("/picoware/api/picochess/"):]
    if method == "GET" and route == "lobbies/2/8/":
        rows = []
        for room_id, room in _rooms.items():
            players = room["players"]
            if len(players) == 1:
                rows.append({"lobby_id": room_id, "max_players": 2, "data": room["data"],
                             "player_count": len(players), "player_list": players})
        return _json({"lobbies": rows[:8]})
    if method != "POST" or route not in ("lobby/create/", "lobby/join/", "lobby/remove/"):
        return _json({"error": "Unknown route"}, "404 Not Found")
    try:
        payload = json.loads(request.split(b"\r\n\r\n", 1)[1])
        if route == "lobby/create/":
            metadata = payload["data"]
            _next_room += 1
            room_id = "sim-%d" % _next_room
            _rooms[room_id] = {"data": metadata, "players": [], "peers": []}
            return _json({"lobby_id": room_id}, "201 Created")
        room_id = payload["lobby_id"]
        player = payload["player_id"]
    except (ValueError, KeyError, TypeError, IndexError):
        return _json({"error": "Invalid lobby request"}, "400 Bad Request")
    if room_id not in _rooms:
        return _json({"error": "Lobby not found"}, "404 Not Found")
    players = _rooms[room_id]["players"]
    if route == "lobby/join/":
        if player not in players:
            if len(players) >= 2:
                return _json({"error": "Game full"}, "409 Conflict")
            players.append(player)
    elif player in players:
        players.remove(player)
        if not players:
            del _rooms[room_id]
    return _json({"lobby_id": room_id})
