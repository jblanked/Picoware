"""Optional integration check. Run with Python and the path to a Blender 5+ executable."""
from pathlib import Path
import argparse
import json
import os
import shutil
import struct
import subprocess
import tempfile

source = Path(__file__).resolve().parents[1]
bridge = source / "scene/picoware-blender-1.6.0.zip"
if not bridge.exists():
    bridge = source.parent / "tools/blender_picoware_ai" / bridge.name

edit = """
import bpy
obj = bpy.context.active_object
assert obj.select_get()
obj.location.x += 3
if add_map:
    obj.data.uv_layers.new(name="Added in Blender")
if obj.data.uv_layers.active:
    obj.data.uv_layers.active.data[0].uv = (0.125, 0.75)
assert bpy.ops.picoware.send_to_studio() == {'FINISHED'}
assert not bpy.ops.picoware.send_to_studio.poll()
"""


def check(executable, width, height, mapped=True, add_map=False, interactive=False):
    with tempfile.TemporaryDirectory(prefix="Studio bridge ") as work:
        root = Path(work)
        shutil.copyfile(bridge, root / "bridge.zip")
        script = root / "session.py"
        shutil.copyfile(source / "scene/blender_session.py", script)
        original = (source / "library/crate.sprite3d").read_bytes()
        mesh = root / "draft.sprite3d"
        mesh.write_bytes(original)
        if mapped:
            (root / "draft.sprite3d.uv").write_bytes(struct.pack("<2f", .25, .625) * (len(original) // 40 * 3))
        if width:
            (root / "draft.sprite3d.rgb565").write_bytes(b"\xff\xff" * width * height)
        args = [executable]
        expression = f"add_map = {add_map}\n" + edit
        if interactive:
            # Run after the startup screen has been replaced and the UI has drawn.
            expression = f"""
import bpy
from pathlib import Path
session = Path({str(root)!r})

def timeout():
    (session / "timeout").touch()
    bpy.ops.wm.quit_blender()

def accept():
    # Sending alone must leave Blender open until Studio validates the draft.
    (session / "accepted").touch()

def verify():
    try:
        assert bpy.context.window and bpy.context.screen
        views = [a for a in bpy.context.screen.areas if a.type == "VIEW_3D"]
        assert views and views[0].spaces.active.show_region_ui
        sidebar = next(r for r in views[0].regions if r.type == "UI")
        assert getattr(sidebar, "active_panel_category", "Studio") == "Studio"
        assert not bpy.context.window_manager.studio_close_after_send
        bpy.context.window_manager.studio_close_after_send = True
        exec({expression!r})
        bpy.app.timers.register(accept, first_interval=0.6)
        bpy.app.timers.register(timeout, first_interval=5)
    except Exception:
        bpy.ops.wm.quit_blender()
        raise
bpy.app.timers.register(verify, first_interval=2)
"""
        else:
            args.append("--background")
        subprocess.run([*args, "--factory-startup", "--disable-autoexec",
                        "--python-exit-code", "1", "--python", str(script), "--python-expr", expression],
                       env=dict(os.environ, TMPDIR=work, TEMP=work, TMP=work, BLENDER_USER_CONFIG=str(root / "config")),
                       check=True, timeout=90)
        assert mesh.read_bytes() == original and (root / "ready").exists()
        if interactive:
            assert (root / "accepted").exists() and not (root / "timeout").exists()
            assert (root / "close_after_send").exists()
        output = (root / "edited.sprite3d").read_bytes()
        assert len(output) == len(original)
        for offset in range(0, len(original), 40):
            before = struct.unpack_from("<9fHH", original, offset)
            after = struct.unpack_from("<9fHH", output, offset)
            assert all(y == (x + 3 if i in (0, 3, 6) else x) for i, (x, y) in enumerate(zip(before, after)))
        if not (mapped or add_map):
            assert not (root / "edited.uv").exists()
            print("Verified face colors")
            return
        uvs = (root / "edited.uv").read_bytes()
        assert len(uvs) == len(original) // 40 * 24
        assert struct.unpack_from("<2f", uvs) == (.125, .25)
        if mapped:
            assert uvs[8:] == (root / "draft.sprite3d.uv").read_bytes()[8:]
        print("Verified", f"{width}x{height} UVs" if width else "UV-only" if mapped else "new UV map")


def check_bake(executable):
    with tempfile.TemporaryDirectory(prefix="Studio billboard ") as work:
        root = Path(work)
        shutil.copyfile(bridge, root / "bridge.zip")
        script = root / "session.py"
        shutil.copyfile(source / "scene/blender_session.py", script)
        mesh = (source / "library/crate.sprite3d").read_bytes()
        (root / "draft.sprite3d").write_bytes(mesh)
        settings = dict(resolution=16, directions=4, poses=2, loop=True, playback_fps=20,
                        forward="NEG_Y", elevation=15, pixel_art=True, outline=True)
        (root / "bake.json").write_text(json.dumps(settings))
        for index in range(2):
            with (root / f"pose-{index}").open("wb") as stream:
                for triangle in struct.iter_unpack("<9fHH", mesh):
                    for i in (0, 3, 6):
                        x, y, z = triangle[i:i+3]
                        stream.write(struct.pack("<3f", x, y+index, z))
        subprocess.run([executable, "--background", "--factory-startup", "--disable-autoexec",
                        "--python-exit-code", "1", "--python", str(script)], check=True, timeout=120)
        data = (root / "bake.bin").read_bytes()
        info = json.loads((root / "bake.bin.json").read_text())
        assert info["forward_axis"] == "NEG_Y" and info["azimuth"] == 0
        assert data[:8] == b"PWBB" + bytes([1, 4, 2, 1])
        stride = 16 * 16 * 9 // 8
        assert len(data) == 24 + 8 * stride
        assert data[24:24+4*stride] != data[24+4*stride:]
        print("Verified animated Blender billboard and facing metadata")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("blender", nargs="?", default="blender")
    parser.add_argument("--interactive", action="store_true", help="Also test startup in a real Blender window")
    options = parser.parse_args()
    blender = options.blender
    if options.interactive:
        check(blender, 128, 128, interactive=True)
        print("Verified Studio sidebar and close after acknowledgement")
    check(blender, 0, 0, mapped=False)
    check(blender, 0, 0, mapped=False, add_map=True)
    for size in ((0, 0), (64, 64), (128, 64), (128, 128)):
        check(blender, *size)
    check_bake(blender)
