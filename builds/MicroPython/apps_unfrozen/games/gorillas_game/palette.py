"""Keep native code separate so freeze-all.sh can precompile game.py."""

import micropython


@micropython.native
def mix_color(first, second, amount):
    """Blend RGB565 palette entries once when the match starts."""
    red = (
        ((first >> 11) & 31) * (256 - amount) + ((second >> 11) & 31) * amount
    ) // 256
    green = (
        ((first >> 5) & 63) * (256 - amount) + ((second >> 5) & 63) * amount
    ) // 256
    blue = ((first & 31) * (256 - amount) + (second & 31) * amount) // 256
    return (red << 11) | (green << 5) | blue
