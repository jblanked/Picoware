"""One private Studio exchange, started by Blender with --factory-startup."""
import atexit
import hashlib
import json
from pathlib import Path
import struct
import sys
import time
import traceback
import zipfile

import bpy

root = Path(__file__).resolve().parent
mesh = root / "draft.sprite3d"
atlas = root / "draft.sprite3d.rgb565"
uv_file = root / "draft.sprite3d.uv"
ready = root / "ready"
close_option = root / "close_after_send"


def end_session(*_):
    if root.is_dir() and not ready.exists():
        (root / "closed").touch()


class STUDIO_OT_send(bpy.types.Operator):
    bl_idname = "picoware.send_to_studio"
    bl_label = "Send to Studio"
    bl_description = "Return selected meshes to the waiting Pico Scene Studio draft"

    @classmethod
    def poll(cls, context):
        return root.is_dir() and not ready.exists() and not (root / "closed").exists()

    def execute(self, context):
        try:
            mapped = uv_file.exists() or any(
                ob.type == "MESH" and ob.data.uv_layers.active for ob in context.selected_objects)
            uvs = [] if mapped else None
            triangles, warnings = bridge.collect_triangles(
                context, context.selected_objects, default_extra=0, texture_uvs=uvs,
                color_mode="PRESERVE" if textured else "AUTO")
            if len(triangles) > 2048:
                raise ValueError(f"{len(triangles)} triangles selected. Reduce to 2,048 or fewer.")
            if any(abs(x) > 1e6 for t in triangles for x in t.coordinates):
                raise ValueError("Vertex coordinates exceed the Studio limit.")
            if mapped:
                if any(abs(x) > 1e6 for row in uvs for x in row):
                    raise ValueError("UV coordinates exceed the Studio limit.")
                (root / "edited.uv").write_bytes(b"".join(struct.pack("<6f", *row) for row in uvs))
            bridge.write_atomic(root / "edited.sprite3d", bridge.encode(triangles), backup=False)
            close = not bpy.app.background and context.window_manager.studio_close_after_send
            if close:
                close_option.touch()
            else:
                close_option.unlink(missing_ok=True)
            ready.touch()
        except Exception as error:
            self.report({"ERROR"}, str(error))
            return {"CANCELLED"}
        for warning in warnings:
            self.report({"WARNING"}, warning)
        if close:
            # A rejected draft or a cancelled exchange must leave the window open.
            deadline = time.monotonic() + 10

            def close_when_accepted():
                if (root / "accepted").exists():
                    bpy.ops.wm.quit_blender()
                elif root.is_dir() and time.monotonic() < deadline:
                    return 0.1
                return None

            bpy.app.timers.register(close_when_accepted, first_interval=0.1)
        self.report({"INFO"}, "Sent to Studio. Review the draft there before saving.")
        return {"FINISHED"}


class STUDIO_PT_exchange(bpy.types.Panel):
    bl_label = "Pico Scene Studio"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Studio"

    @classmethod
    def poll(cls, context):
        return STUDIO_OT_send.poll(context)

    def draw(self, context):
        layout = self.layout
        objects = context.selected_objects
        valid = bool(objects) and all(obj.type == "MESH" for obj in objects)
        if valid:
            layout.label(text=f"Selected meshes: {len(objects)}", icon="MESH_CUBE")
        else:
            layout.label(text="Select only mesh objects", icon="INFO")
        row = layout.row()
        row.enabled = valid
        row.scale_y = 1.5
        row.operator(STUDIO_OT_send.bl_idname, icon="EXPORT")
        layout.prop(context.window_manager, "studio_close_after_send")
        if context.window_manager.studio_close_after_send:
            layout.label(text="Save .blend work first", icon="INFO")


def show_studio_tab():
    # Blender populates the sidebar categories on the first draw.
    for window in bpy.context.window_manager.windows:
        if window.screen is None:
            continue
        for area in window.screen.areas:
            if area.type != "VIEW_3D":
                continue
            for region in area.regions:
                if region.type == "UI" and hasattr(region, "active_panel_category"):
                    region.active_panel_category = STUDIO_PT_exchange.bl_category
                    area.tag_redraw()


def frame_viewports(obj):
    # Loading factory settings invalidates the startup screen. Use the live
    # windows on the first UI tick, with an explicit context for each view.
    center = tuple((min(axis) + max(axis)) / 2 for axis in zip(*obj.bound_box))
    diameter = max(obj.dimensions.length, 0.01)
    for window in bpy.context.window_manager.windows:
        screen = window.screen
        if screen is None:
            continue
        for area in screen.areas:
            if area.type != "VIEW_3D":
                continue
            space = area.spaces.active
            space.show_region_ui = True
            space.shading.color_type = "TEXTURE" if textured else "MATERIAL"
            region = next((r for r in area.regions if r.type == "WINDOW"), None)
            if region and space.region_3d:
                # Set the view directly. Frame Selected can use stale bounds
                # before Blender has drawn the first frame.
                aspect = max(region.width, region.height) / max(1, min(region.width, region.height))
                distance = diameter * max(2, aspect)
                space.clip_end = max(space.clip_end, distance * 2)
                space.region_3d.view_location = center
                space.region_3d.view_distance = distance


def bake_billboard(obj, options):
    # Each source corner is independent. A welded vertex could join two moving parts.
    poses = options["poses"]
    obj.shape_key_add(name="Basis")
    for index in range(poses):
        points = (root / f"pose-{index}").read_bytes()
        shape = obj.shape_key_add(name=f"Pose {index}", from_mix=False)
        if len(points) != len(shape.data) * 12:
            raise ValueError("Pose vertex count differs from the rest mesh.")
        for vertex, point in zip(shape.data, struct.iter_unpack("<3f", points)):
            vertex.co = bridge.source_to_blender(point)
        for offset in (-1, 0, 1):
            shape.value = float(offset == 0)
            shape.keyframe_insert(data_path="value", frame=1 + index + offset)
    bpy.context.scene.frame_set(1)
    # The bridge excludes the closing frame for loops and includes it for one-shots.
    end = poses + int(options["loop"])
    bridge.bake(bpy.context, str(root / "bake.bin"), animated=poses > 1,
                frame_start=1, frame_end=end, **options)


def start():
    global bridge, textured
    if bpy.app.version < (5, 0, 0):
        raise RuntimeError("The Picoware bridge requires Blender 5.0 or newer.")
    # Only the bundled Picoware sources are loaded. No add-on installation or preferences changes.
    with zipfile.ZipFile(root / "bridge.zip") as archive:
        for name in ("__init__.py", "textures.py", "colliders.py"):
            archive.extract(name, root / "studio_picoware")
    sys.path.insert(0, str(root))
    import studio_picoware as bridge
    sys.path.pop(0)
    textured = atlas.exists()
    if textured:
        files = [mesh, uv_file, atlas]
        width, height = {8192: (64, 64), 16384: (128, 64), 32768: (128, 128)}[atlas.stat().st_size]
        meta = dict(version=1, width=width, height=height,
                    format="RGB565_LE", uv_origin="top-left", triangles=mesh.stat().st_size // 40,
                    sha256={p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in files})
        (root / "draft.sprite3d.json").write_text(json.dumps(meta))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    config = root / "bake.json"
    obj = bridge.load_sprite(bpy.context, mesh, weld=not config.exists())
    if not textured and uv_file.exists():
        # Preserve face materials while making a Studio UV-only draft editable.
        layer = obj.data.uv_layers.new(name="Picoware UV")
        for loop, (u, v) in zip(layer.data, struct.iter_unpack("<2f", uv_file.read_bytes()), strict=True):
            loop.uv = (u, 1 - v)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.context.view_layer.update()
    if config.exists():
        bake_billboard(obj, json.loads(config.read_text(encoding="utf-8")))
        return
    bpy.utils.register_class(STUDIO_OT_send)
    if not bpy.app.background:
        bpy.types.WindowManager.studio_close_after_send = bpy.props.BoolProperty(
            name="Close after send", options={"SKIP_SAVE"},
            description="Quit this Blender session when Studio accepts the selected meshes. Save any .blend work first",
            default=close_option.exists())
        bpy.utils.register_class(STUDIO_PT_exchange)
        bpy.context.preferences.view.show_splash = False
        bpy.app.timers.register(lambda: frame_viewports(obj))
        bpy.app.timers.register(show_studio_tab, first_interval=0.3)
    bpy.app.handlers.load_pre.append(end_session)
    if hasattr(bpy.app.handlers, "exit_pre"):
        bpy.app.handlers.exit_pre.append(end_session)
    atexit.register(end_session)
    (root / "opened").touch()


try:
    start()
except Exception as error:
    (root / "traceback").write_text(traceback.format_exc(), encoding="utf-8")
    (root / "error.tmp").write_text(str(error), encoding="utf-8")
    (root / "error.tmp").replace(root / "error")
    raise
