"""Alert - Simple alert dialog."""

class Alert:
    """A simple alert dialog class for displaying messages to the user."""

    def __init__(
        self, draw, text: str, text_color: int = 0xFFFF, background_color: int = 0x0000
    ):
        """Initialize the Alert with drawing context and styling.

        Args:
            draw (Draw): The drawing context to render the alert.
            text (str): The message to display in the alert.
            text_color (int): The color of the text. Defaults to 0xFFFF.
            background_color (int): The background color of the alert. Defaults to 0x0000.
        """
        from picoware.system.system import System

        syst = System()
        self.is_circular = syst.is_circular

        self.display = draw
        self._text = text
        self._starts = None
        self._first = 0
        self._rows = 0
        self.text_color = text_color
        self.background_color = background_color
        self.use_lvgl = draw.use_lvgl
        self._lvgl_alert = None

        # Initialize LVGL Alert if requested
        if self.use_lvgl:
            try:
                from picoware_lvgl import init, Alert as LVGLAlert

                init()

                class LVGLAlertWrapper(LVGLAlert):
                    """Wrapper that forwards text assignment to LVGL."""

                    def __setattr__(self, name, value):
                        """Forward text assignment to the LVGL alert.

                        Args:
                            name (str): The attribute name.
                            value: The attribute value.
                        """
                        if name == "text":
                            self.set_text(value)
                        else:
                            super().__setattr__(name, value)

                # Create LVGL Alert instance
                self._lvgl_alert = LVGLAlertWrapper(text, text_color, background_color)
            except (ImportError, RuntimeError, ValueError):
                self.use_lvgl = False

    def __del__(self):
        """Clean up resources and deinitialize LVGL."""
        if self._lvgl_alert is not None:
            from picoware_lvgl import deinit

            del self._lvgl_alert
            self._lvgl_alert = None
            deinit()
        self._text = ""
        self.text_color = 0
        self.background_color = 0

    @property
    def text(self) -> str:
        """Get the current alert text."""
        if self._lvgl_alert is not None:
            return self._lvgl_alert.text
        return self._text

    @text.setter
    def text(self, value: str) -> None:
        """Set the alert text.

        Args:
            value (str): The new alert text.
        """
        self._text = value
        self._starts = None
        self._first = 0
        if self._lvgl_alert is not None:
            self._lvgl_alert.text = value

    def clear(self) -> None:
        """Clear the display with the background color."""
        if self.use_lvgl and self._lvgl_alert is not None:
            self._lvgl_alert.clear()
            return

        self.display.fill_screen(self.background_color)
        self.display.swap()

    def _wrap(self, columns: int) -> None:
        """Index line starts without keeping a second copy of the traceback."""
        from array import array

        text = self._text
        starts = array("I", [0])
        start = 0
        while start < len(text):
            end = min(start + columns, len(text))
            newline = text.find("\n", start, end + 1)
            if newline >= 0:
                end = newline + 1
            elif text[end : end + 2] == "\r\n":
                end += 2
            elif end < len(text):
                space = text.rfind(" ", start, end + 1)
                # Keep leading indentation with the first word of a long line.
                if space > start and text[start:space].strip():
                    end = space + 1
            starts.append(end)
            start = end
        self._starts = starts
        self._columns = columns

    def scroll(self, direction: int, page: bool = False) -> bool:
        """Consume navigation on overflowing alerts, including at either end."""
        if self._lvgl_alert is not None:
            return self._lvgl_alert.scroll(direction, page)

        if self._starts is None:
            return False
        last = len(self._starts) - 1 - self._rows
        if last <= 0:
            return False
        step = self._rows if page else 1
        first = max(0, min(self._first + direction * step, last))
        if first != self._first:
            self._first = first
            self.draw(self._title)
        return True

    def draw(self, title: str) -> None:
        """Render the title, visible lines and scroll position in one frame."""
        if self._lvgl_alert is not None:
            from picoware_lvgl import tick, task_handler

            tick(5)
            self._lvgl_alert.draw(title)
            task_handler()
            return

        self._title = title
        draw = self.display
        size = draw.size
        font = draw.get_font()
        cell = font.width + font.spacing
        pitch = font.height + 1
        color = self.text_color
        draw.fill_screen(self.background_color)

        if self.is_circular:
            cx, cy = size.x // 2, size.y // 2
            radius = min(cx, cy) * 9 // 10
            draw._circle(cx, cy, radius, color)
            title_y = cy - radius + 5
            # Keep all four corners of the text and scrollbar inside the rim.
            left = cx - radius * 7 // 10
            top = max(cy - radius * 2 // 3, title_y + pitch)
            bottom = cy + radius * 2 // 3
        else:
            title_y = 0
            border = size.x // 16
            bottom = size.y - max(2, draw.scale_y(5))
            draw._rectangle(border, pitch, size.x - 2 * border, bottom - pitch, color)
            left = border + max(3, size.x // 32)
            top = pitch + 2
            bottom -= 2

        draw._text((size.x - len(title) * cell) // 2, title_y, title, color)
        bar_x = size.x - left - 3
        columns = max(1, (bar_x - left - 2) // cell)
        self._rows = max(1, (bottom - top) // pitch)
        if self._starts is None or columns != self._columns:
            self._wrap(columns)

        starts = self._starts
        count = len(starts) - 1
        last = max(0, count - self._rows)
        self._first = min(self._first, last)
        y = top
        for i in range(self._first, min(count, self._first + self._rows)):
            line = self._text[starts[i] : starts[i + 1]].rstrip("\r\n ")
            x = left
            if self.is_circular and not last:
                x = (size.x - len(line) * cell) // 2
            draw._text(x, y, line, color)
            y += pitch

        if last:
            height = self._rows * pitch
            thumb = max(3, height * self._rows // count)
            offset = (height - thumb) * self._first // last
            draw._fill_rectangle(bar_x + 1, top, 1, height, color)
            draw._fill_rectangle(bar_x, top + offset, 3, thumb, color)
        draw.swap()
