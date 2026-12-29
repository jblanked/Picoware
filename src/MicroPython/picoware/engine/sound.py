"""Sound - sound context for the game engine.

Provides methods to play WAV files and sound notes.

Methods:
    - play_wav(filename: str): Play a WAV file.
    - play_note(left_frequency: int, right_frequency: int, duration_ms: int): Play a sound note with the specified left and right frequencies and duration.
    - stop(): Stop any currently playing sound.
    - __del__(): Release the native sound resources.
"""

from engine import Sound
