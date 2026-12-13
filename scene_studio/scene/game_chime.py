# Picoware allocates its audio buffers on first access. Request them before
# the room meshes split the heap into smaller blocks.
_note = None


def _prepare_chime(vm):
    global _note
    _note = None
    try:
        if vm.audio is not None:
            from picoware.system.audio import AudioNote
            _note = AudioNote(880, 880, 50)
    except (RuntimeError, MemoryError, OSError, ImportError):
        pass  # Sound is optional. Pickups and exits must still work.


def _play_chime(vm):
    global _note
    if _note is not None:
        try:
            vm.audio.play_note(_note)
        except (RuntimeError, MemoryError, OSError):
            _note = None
