"""Input - Keyboard and touch input handling."""

import input_mp
from picoware.system.boards import (
    BOARD_HAS_TOUCH,
)


class Input(input_mp.Input):
    """Handles input from the keyboard."""

    def __del__(self):
        """Destructor to clean up resources."""
        self.__deinit()

    @property
    def button(self) -> int:
        """Returns the last button pressed."""
        return self.read()

    @property
    def has_touch_support(self) -> bool:
        """Returns True if touch input is supported on the current board."""
        return BOARD_HAS_TOUCH == 1

    def __deinit(self):
        """Deinitialize the input system."""
        self.reset()
        self.deinit()

    def read(self) -> int:
        """Reads the last button pressed.

        Returns:
            int: The button pressed.
        """
        return self.get_last_button()

    def reset(self) -> None:
        """Resets the input state."""
        self._was_capitalized = False
