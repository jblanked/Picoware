# The editor supplies APP_NAME, EXPECTED, APPROVED and LEGACY_APPROVED before running this file via mpremote.
import os
import hashlib


def exists(path):
    try:
        os.stat(path)
        return True
    except OSError as error:
        if error.args[0] == 2:  # ENOENT on the SD filesystem
            return False
        raise


def checksum(path):
    digest = hashlib.sha256()
    with open(path, "rb") as source:
        while True:
            chunk = source.read(2048)
            if not chunk:
                break
            digest.update(chunk)
    return digest.digest().hex()


def sync():
    if hasattr(os, "sync"):
        os.sync()


def install(folder):
    target = folder + "/" + APP_NAME + ".py"
    stage = target + ".studio-new"
    backup = target + ".studio-old"
    if exists(backup) and not exists(target):
        os.rename(backup, target)
        sync()

    current = checksum(target) if exists(target) else ""
    if current == EXPECTED:
        for path in (stage, backup):
            if exists(path):
                os.remove(path)
        return

    if current != APPROVED:
        if APPROVED:
            raise ValueError("The installed game changed. Check the SD card and retry.")
        return current

    print("STUDIO: Copying the game to the SD card.")
    try:
        with open("/remote/game.bin", "rb") as source, open(stage, "wb") as dest:
            copied = 0
            while True:
                chunk = source.read(2048)
                if not chunk:
                    break
                if dest.write(chunk) != len(chunk):
                    raise OSError("Incomplete SD write")
                copied += len(chunk)
                if copied % 65536 == 0:
                    print("STUDIO: Copied %d KiB." % (copied // 1024))
        sync()
        print("STUDIO: Verifying the staged file.")
        if checksum(stage) != EXPECTED:
            raise ValueError("The SD readback did not match the build. Retry the install.")

        # Only promote over the exact version the user approved.
        if (checksum(target) if exists(target) else "") != APPROVED:
            raise ValueError("The installed game changed during transfer. Retry the install.")
        promoted = False
        try:
            if exists(target):
                if exists(backup):
                    # An interrupted install left its recovery copy. Keep it
                    # until the new contents are verified at their final path.
                    os.remove(target)
                else:
                    os.rename(target, backup)
                sync()
            os.rename(stage, target)
            promoted = True
            sync()
            if checksum(target) != EXPECTED:
                raise ValueError("The installed file did not match the build.")
        except Exception:
            if promoted and exists(target):
                os.remove(target)
            if not exists(target) and exists(backup):
                os.rename(backup, target)
            sync()
            raise
        if exists(backup):
            os.remove(backup)
        sync()
    finally:
        if exists(stage):
            os.remove(stage)


def main():
    try:
        from picoware.system.boards import BOARD_ID, BOARD_PICOCALC_PICO_2W
    except ImportError:
        raise ValueError("This board needs Picoware MicroPython for PicoCalc (Pico 2 W).")
    if BOARD_ID != BOARD_PICOCALC_PICO_2W:
        raise ValueError("Select a PicoCalc running the Pico 2 W build of Picoware.")
    from picoware.system.storage import Storage
    sd = Storage()
    if not sd.mount_vfs():
        raise OSError("Could not mount the SD card. Insert it and retry.")
    apps = "/sd/picoware/apps"
    games = apps + "/games"
    for path in ("/sd/picoware", apps, games):
        if not exists(path):
            os.mkdir(path)

    # AppLoader imports by basename and searches apps before apps/games.
    # A previous export must not silently shadow the verified game.
    old = apps + "/" + APP_NAME + ".py"
    saved = old + ".studio-previous"
    for folder in (apps, games):
        compiled = folder + "/" + APP_NAME + ".mpy"
        if exists(compiled):
            raise ValueError("Move the conflicting module " + compiled + " off the card and retry.")
    if exists(old):
        if exists(saved):
            raise ValueError("Keep both copies safe. Move " + saved + " off the card and retry.")
        previous = checksum(old)
        if not LEGACY_APPROVED:
            return "LEGACY " + previous
        if previous != LEGACY_APPROVED:
            raise ValueError("The previous Apps copy changed. Check the SD card and retry.")

    conflict = install(games)
    if conflict:
        return "CONFLICT " + conflict
    if exists(old):
        if not LEGACY_APPROVED or checksum(old) != LEGACY_APPROVED or exists(saved):
            raise ValueError("The Apps copy changed. Check the SD card and retry.")
        os.rename(old, saved)
        sync()


conflict = None
try:
    conflict = main()
    if conflict:
        print("STUDIO_" + conflict)
    else:
        print("STUDIO_VERIFIED " + EXPECTED)
except Exception as error:
    print("STUDIO_ERROR " + str(error))
