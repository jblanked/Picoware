"""Host storage and audio services for the firmware's native Ghouls game."""

import os
import struct
import time
import sim_runtime

_audio = None
_stop_pending = False
_temporary = []
_sequence = 0


def _matches(pattern, name):
    """Match the firmware's case-insensitive * and ? filename wildcards."""
    pattern, name = pattern.lower(), name.lower()
    p = n = 0
    star = -1
    retry = 0
    while n < len(name):
        if p < len(pattern) and pattern[p] in ("?", name[n]):
            p += 1
            n += 1
        elif p < len(pattern) and pattern[p] == "*":
            star, retry = p, n
            p += 1
        elif star >= 0:
            retry += 1
            p, n = star + 1, retry
        else:
            return False
    return all(char == "*" for char in pattern[p:])


def _player():
    global _audio
    _finish_cleanup()
    if _audio is None:
        from audio import Audio

        _audio = Audio()
    return _audio


def _wave(data, channels, rate):
    """Play generated PCM through the same WAV backend as firmware assets."""
    global _sequence
    if sim_runtime.audio_mode != "real":
        return True
    player = _player()
    _sequence += 1
    path = "sim_reports/ghouls-audio-{}-{}.wav".format(id(_temporary), _sequence)
    target = sim_runtime.host_path(path)
    sim_runtime.mkdir_p(target.rsplit("/", 1)[0])
    header = struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + len(data),
                         b"WAVE", b"fmt ", 16, 1, channels, rate,
                         rate * channels * 2, channels * 2, 16, b"data", len(data))
    keep = False
    try:
        with open(target, "wb") as handle:
            handle.write(header)
            handle.write(data)
        if not player.play_wav(path):
            return False
        _temporary.append(target)
        keep = True
        return True
    finally:
        if not keep:
            _remove_wave(target)


def _remove_wave(path):
    try:
        os.remove(path)
    except OSError:
        pass


def list_files(pattern, skip=0, maximum=65535):
    import sd_mp

    directory, mask = pattern.rsplit("/", 1) if "/" in pattern else ("", pattern)
    names = []
    for entry in sd_mp.read_directory(directory):
        name = entry["filename"]
        if not name.startswith(".") and not entry["is_directory"] and _matches(mask or "*", name):
            names.append(name)
    return sorted(names)[skip:skip + maximum]


def play_pcm(data):
    return _wave(data, 2, 44100)


def play_tone(left, right, duration):
    if duration <= 0 or (left <= 0 and right <= 0):
        return True
    # Firmware blocks for a note even when the host has no audio device.
    start = time.ticks_ms()
    played = True
    if sim_runtime.audio_mode == "real" and (not sim_runtime.headless or sim_runtime.viewer):
        played = _player()._play_tone(left, right, duration)
    remaining = duration - time.ticks_diff(time.ticks_ms(), start)
    if remaining > 0:
        time.sleep_ms(remaining)
    return played


def play_wav(path):
    return _player().play_wav(path)


def _defer_cleanup():
    # Called with the GC heap locked. Drain before reusing the shared player.
    global _stop_pending
    _stop_pending = True


def _finish_cleanup(_scheduled=None):
    if _stop_pending:
        stop()


def stop():
    global _stop_pending
    _stop_pending = False
    if _audio is None and not _temporary:
        return
    if _audio is not None:
        _audio.stop()
    for path in _temporary:
        _remove_wave(path)
    del _temporary[:]
