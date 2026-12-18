"""Optional non-blocking wooden move click through the shared audio service."""
PATH = 'picoware/apps/games/chess_game/audio/klock.bin'


class Sound:
    def __init__(self, vm):
        self.vm = vm
        self.audio = None
        self.storage = vm.storage
        self.available = bool(getattr(vm, 'has_audio', False) and self.storage and self.storage.exists(PATH))
        self.playing = False

    def move(self, enabled):
        if not enabled or not self.available: return False
        try:
            if self.audio is None:self.audio = self.vm.audio
            self.playing = bool(self.audio.play_wav('/' + PATH))
            return self.playing
        except (AttributeError, OSError, RuntimeError, ValueError, MemoryError):
            self.available = False
            return False

    def close(self):
        if self.playing:
            try: self.audio.stop()
            except (AttributeError, OSError, RuntimeError): pass
            self.playing = False
