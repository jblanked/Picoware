"""Run Studio's on-device installer against an isolated SD card and upload."""
import contextlib
import hashlib
import io
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch


def run(script, card, upload, **inputs):
    # Redirect both mount points, retaining the relative paths chosen by the installer.
    code = script.replace('"/sd/', '"' + card.as_posix() + '/').replace(
        '"/remote/', '"' + upload.as_posix() + '/')
    board = SimpleNamespace(BOARD_ID=1, BOARD_PICOCALC_PICO_2W=1)
    storage = SimpleNamespace(Storage=lambda: SimpleNamespace(mount_vfs=lambda: True))
    modules = {"picoware.system.boards": board, "picoware.system.storage": storage}
    with patch.dict(sys.modules, modules), patch("os.sync", create=True):
        exec(code, inputs)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check(root):
    script = (Path(__file__).resolve().parents[1] / "scene/install_app.py").read_text()
    card = root / "sd"
    card.mkdir()
    data = b"game" * 2048
    upload = root / "game.bin"
    upload.write_bytes(data)
    old = card / "picoware/apps/Game_Test.py"
    game = old.parent / "games" / old.name
    backup = old.with_suffix(".py.studio-previous")

    def install(approved="", legacy=""):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            run(script, card, root, APP_NAME="Game_Test", EXPECTED=digest(data),
                APPROVED=approved, LEGACY_APPROVED=legacy)
        return output.getvalue().strip().splitlines()[-1]

    success = "STUDIO_VERIFIED " + digest(data)
    assert install() == success and game.read_bytes() == data and not old.exists()
    assert install() == success
    game.write_bytes(b"existing")
    old.write_bytes(b"legacy")
    previous, existing = digest(b"legacy"), digest(b"existing")
    assert install() == "STUDIO_LEGACY " + previous
    assert install(legacy=previous) == "STUDIO_CONFLICT " + existing
    assert game.read_bytes() == b"existing" and old.read_bytes() == b"legacy"
    old.write_bytes(b"changed")
    assert install(existing, previous).startswith("STUDIO_ERROR ")
    old.write_bytes(b"legacy")
    upload.write_bytes(b"bad transfer")
    assert install(existing, previous).startswith("STUDIO_ERROR ")
    assert old.read_bytes() == b"legacy" and game.read_bytes() == b"existing"
    upload.write_bytes(data)
    assert install(existing, previous) == success
    assert backup.read_bytes() == b"legacy" and not old.exists()
    assert game.read_bytes() == data and install() == success
    old.write_bytes(b"another")
    assert install().startswith("STUDIO_ERROR ")
    assert backup.read_bytes() == b"legacy" and old.read_bytes() == b"another"


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        check(Path(folder))
