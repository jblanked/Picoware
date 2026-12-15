"""Triangle3D - 3D triangles for the game engine.

Args:
    x1 (float): First vertex X coordinate. Defaults to 0.0.
    y1 (float): First vertex Y coordinate. Defaults to 0.0.
    z1 (float): First vertex Z coordinate. Defaults to 0.0.
    x2 (float): Second vertex X coordinate. Defaults to 0.0.
    y2 (float): Second vertex Y coordinate. Defaults to 0.0.
    z2 (float): Second vertex Z coordinate. Defaults to 0.0.
    x3 (float): Third vertex X coordinate. Defaults to 0.0.
    y3 (float): Third vertex Y coordinate. Defaults to 0.0.
    z3 (float): Third vertex Z coordinate. Defaults to 0.0.
    color (int): Triangle color. Defaults to 0x0000.
    wireframe (bool): Whether to render a wireframe with the triangle. Defaults to False.

Attributes:
    x1 (float): First vertex X coordinate. Writable.
    y1 (float): First vertex Y coordinate. Writable.
    z1 (float): First vertex Z coordinate. Writable.
    x2 (float): Second vertex X coordinate. Writable.
    y2 (float): Second vertex Y coordinate. Writable.
    z2 (float): Second vertex Z coordinate. Writable.
    x3 (float): Third vertex X coordinate. Writable.
    y3 (float): Third vertex Y coordinate. Writable.
    z3 (float): Third vertex Z coordinate. Writable.
    color (int): Triangle color. Writable.
    wireframe (bool): Whether to render a wireframe with the triangle. Writable.

Methods:
    - get_center(): Return the triangle center.
    - is_facing_camera(camera_pos): Return whether the triangle faces a camera position.
    - set_x1(x1): Set the first vertex X coordinate.
    - set_y1(y1): Set the first vertex Y coordinate.
    - set_z1(z1): Set the first vertex Z coordinate.
    - set_x2(x2): Set the second vertex X coordinate.
    - set_y2(y2): Set the second vertex Y coordinate.
    - set_z2(z2): Set the second vertex Z coordinate.
    - set_x3(x3): Set the third vertex X coordinate.
    - set_y3(y3): Set the third vertex Y coordinate.
    - set_z3(z3): Set the third vertex Z coordinate.
    - set_color(color): Set the triangle color.
    - set_wireframe(wireframe): Set whether to render a wireframe with the triangle.
    - __del__(): Release the native triangle resources.
"""

from engine import Triangle3D
