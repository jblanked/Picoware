"""Level - Game level containing entities and rendering state.

Args:
    name (str): Level name.
    size (Vector): Level world size.
    game (Game): Game that owns the level.
    start (callable or None): Callback called when the level starts. Defaults to None.
    stop (callable or None): Callback called when the level stops. Defaults to None.

Attributes:
    name (str): Level name. Writable.
    size (Vector): Level world size. Writable.
    entity_count (int): Number of entities in the level. Read-only.
    clear_allowed (bool): Whether level clearing is allowed. Writable.
    scenery (Scenery): The level's scenery container. Read-only.

Methods:
    - clear(): Clear the level's non-player entities.
    - entity_add(entity): Add an entity to the level.
    - entity_remove(entity): Remove an entity from the level.
    - set_name(name): Set the level name.
    - set_size(size): Set the level world size.
    - set_clear_allowed(clear_allowed): Set whether clearing is allowed.
    - set_light_direction(x, y, z): Set the 3D lighting direction.
    - set_shadow_color(color): Set the 3D shadow color.
    - get_entity(index): Return an entity by index.
    - render_3d_sprite(path or Sprite3D, player_pos (Vector), player_dir (Vector), view_height (float), clamp=False, wireframe=False, drawShadow=False): Render a file-backed or in-memory 3D sprite.
    - __del__(): Release the native level resources.
"""

from micropython import const
from engine import Level

CAMERA_FIRST_PERSON = const(0)
CAMERA_THIRD_PERSON = const(1)
