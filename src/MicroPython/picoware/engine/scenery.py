"""Scenery - static (x, y) level scenery for the game engine.

An empty container of item positions that render automatically during level
rendering. Reached via Level.scenery; takes no constructor arguments.

Attributes:
    count (int): Number of items currently added. Read-only.

Methods:
    - add(x, y): Add a scenery item at (x, y). Returns True on success, False if full or freed. Call reserve first.
    - reserve(count): Grow capacity to count items, preserving existing items. Returns True on success. Items live in PSRAM when enabled.
    - clear(): Remove all items; capacity is preserved.
    - release(): Free the backing storage and reset capacity and count.
    - set_draw(callback): Set the per-item draw callback. Returns True. Bound methods receive (index, draw, game, camera); plain functions receive (scenery, index, draw, game, camera). Without a callback, items draw nothing.
    - __del__(): Release the native scenery resources.
"""

from engine import Scenery
