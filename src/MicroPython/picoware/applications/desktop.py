"""Desktop - Animated desktop home screen."""

from utime import ticks_ms, ticks_diff


class PicowareAnimation:
    """Class to draw "Picoware" animation"""

    def __init__(self, draw):
        """Initialize the Picoware animation.

        Args:
            draw (Draw): The drawing context.
        """
        from picoware.system.boards import BOARD_FLIPPER_ZERO, BOARD_ID, BOARD_POOM

        self.display = draw
        self.letter_states = []
        self.animation_complete = False
        self.circle_radius = 0
        self.circle_max_radius = 80
        self.circle_opacity = 100
        self.size = self.display.size
        self.center_x = self.size.x // 2
        self.center_y = self.size.y // 2
        self.frame_counter = 0

        self._color = 0xFFFF if BOARD_ID in (BOARD_FLIPPER_ZERO, BOARD_POOM) else 0x4208

        self._initialize_letter_animation()

    def __del__(self):
        """Clean up the letter animation state."""
        del self.letter_states
        self.letter_states = None

    def _initialize_letter_animation(self) -> None:
        """Initialize the animation state for each letter in 'Picoware'."""
        from picoware.system.boards import BOARD_FLIPPER_ZERO, BOARD_ID, BOARD_POOM
        from picoware.system.colors import (
            TFT_RED,
            TFT_GREEN,
            TFT_BLUE,
            TFT_YELLOW,
            TFT_VIOLET,
            TFT_CYAN,
            TFT_ORANGE,
            TFT_PINK,
            TFT_SKYBLUE,
        )

        self.letter_states = []

        text = "Picoware"
        self.letter_states = []
        self.circle_opacity = 100

        # Calculate target position (center of screen)
        char_width = self.display.font_size.x
        total_width = len(text) * char_width
        target_y = self.center_y
        start_x = (self.size.x - total_width) // 2

        # Color palette (RGB565 format)
        colors = [
            TFT_RED,
            TFT_GREEN,
            TFT_BLUE,
            TFT_YELLOW,
            TFT_VIOLET,
            TFT_CYAN,
            TFT_ORANGE,
            TFT_PINK,
            TFT_SKYBLUE,
        ]

        # Different starting Y positions and delays for each letter
        from random import randint, choice

        for i, char in enumerate(text):
            letter_state = {
                "char": char,
                "target_x": start_x + (i * char_width),
                "target_y": target_y,
                "current_y": target_y + randint(-80, -40),  # Start above target
                "delay": i * 3,  # Staggered start times
                "frame": 0,
                "opacity": 0,  # Start invisible (0-100 scale)
                "color": (
                    0xFFFF
                    if BOARD_ID in (BOARD_FLIPPER_ZERO, BOARD_POOM)
                    else choice(colors)
                ),  # Random color for each letter (white for Flipper Zero/Poom)
            }
            self.letter_states.append(letter_state)

    def draw(self) -> None:
        """Draw the animated 'Picoware' text."""

        # Draw background animations
        if self.circle_radius < self.circle_max_radius:
            self.circle_radius += 2
        else:
            # Reset for continuous animation
            self.circle_radius = 0
            self.circle_opacity = 100

        # Fade out as it expands
        if self.circle_radius > self.circle_max_radius // 2:
            self.circle_opacity = max(0, self.circle_opacity - 3)

        # Draw circle with fade effect
        if self.circle_opacity > 20:  # Only draw if visible enough

            # Draw if opacity threshold is met
            if (
                self.frame_counter % max(1, (100 - self.circle_opacity) // 20 + 1)
            ) == 0:
                self.display._circle(
                    self.center_x, self.center_y, self.circle_radius, self._color
                )

        all_settled = True

        for letter in self.letter_states:
            # Handle delay before letter starts moving
            if letter["frame"] < letter["delay"]:
                letter["frame"] += 1
                all_settled = False
                continue

            # Animate Y position (ease-out effect)
            if letter["current_y"] > letter["target_y"]:
                diff = letter["current_y"] - letter["target_y"]
                letter["current_y"] -= max(1, diff // 4)  # Ease-out
                all_settled = False
            else:
                letter["current_y"] = letter["target_y"]

            # Fade in opacity (0-100 scale)
            if letter["opacity"] < 100:
                letter["opacity"] = min(100, letter["opacity"] + 5)
                all_settled = False

            # Draw the letter with fade effect
            if letter["opacity"] > 0:
                # Higher opacity = more solid appearance
                opacity_threshold = 100 - letter["opacity"]

                # Use modulo to create a fade pattern
                # At low opacity, only draw occasionally; at high opacity, always draw
                if (self.frame_counter % max(1, opacity_threshold // 10 + 1)) == 0:
                    self.display._text(
                        letter["target_x"],
                        int(letter["current_y"]),
                        letter["char"],
                        letter["color"],
                    )

            letter["frame"] += 1

        self.animation_complete = all_settled
        self.frame_counter += 1


_desktop = None
_desktop_picoware = None
_desktop_time_updated = False
_has_wifi = True
_desktop_update_fetched = False
_desktop_update_parsed = False
_desktop_http = None
_desktop_request_cancelled = False
_desktop_update_available = False
_desktop_time = None
_desktop_low_power_mode = False
_desktop_wifi_retry_time = None


def start(view_manager) -> bool:
    """Start the loading animation.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        bool: True on success.
    """
    from picoware.gui.desktop import Desktop

    global _desktop, _desktop_picoware, _has_wifi, _desktop_request_cancelled, _desktop_update_fetched, _desktop_update_parsed, _desktop_update_available, _desktop_time
    global _desktop_time_updated, _desktop_low_power_mode, _desktop_wifi_retry_time

    _desktop_time = ticks_ms()
    _desktop_wifi_retry_time = _desktop_time

    if _desktop is None:
        _desktop = Desktop(
            view_manager.draw,
            view_manager.foreground_color,
            view_manager.background_color,
        )

    if _desktop_picoware is None:
        _desktop_picoware = PicowareAnimation(view_manager.draw)

    if not view_manager.has_wifi:
        _has_wifi = False
        return True

    _has_wifi = True

    from picoware.applications.wifi.utils import connect_to_saved_wifi

    connect_to_saved_wifi(view_manager)

    _time = view_manager.time

    wifi = view_manager.wifi

    if wifi.is_connected() and _time.is_set:
        _time.fetch()

    if _desktop_request_cancelled:
        _desktop_time_updated = False
        _desktop_update_fetched = False
        _desktop_update_parsed = False
        _desktop_request_cancelled = False

    _desktop_update_available = False
    _desktop_low_power_mode = False

    view_manager.low_power_mode_allowed = False

    return _desktop is not None


def _finish_update() -> None:
    """Release the completed update workflow so the desktop may sleep."""
    global _desktop_http, _desktop_update_fetched, _desktop_update_parsed, _desktop_update_available

    if _desktop_http is not None:
        _desktop_http.close()
        _desktop_http = None
    _desktop_update_fetched = True
    _desktop_update_parsed = True
    _desktop_update_available = False


def run(view_manager) -> None:
    """Animate the loading spinner.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    from picoware.system.buttons import BUTTON_LEFT, BUTTON_CENTER, BUTTON_UP

    global _desktop_time_updated, _desktop_update_fetched, _desktop_update_parsed, _desktop_http, _desktop_update_available, _desktop_low_power_mode, _desktop_time

    global _desktop_wifi_retry_time

    button: int = view_manager.button

    if _desktop_low_power_mode and not view_manager.in_low_power_mode:
        _desktop_time = ticks_ms()

    # Keep networking alive until the update result has been handled, even if
    # the HTTP request has already completed or the confirmation took a while.
    if (
        _desktop_time is not None
        and not view_manager.in_low_power_mode
        and _desktop_http is None
        and ticks_ms() - _desktop_time > 30 * 1000
    ):
        view_manager.low_power_mode_allowed = True
        _desktop_low_power_mode = True
        return

    if button == BUTTON_LEFT:
        from picoware.applications.system import system_info
        from picoware.system.view import View

        view_manager.add(
            View("system_info", system_info.run, system_info.start, system_info.stop)
        )
        view_manager.switch_to("system_info")
        return
    if button == BUTTON_CENTER:
        from picoware.applications import library
        from picoware.system.view import View

        view_manager.add(View("library", library.run, library.start, library.stop))
        view_manager.switch_to("library")
        return
    if button == BUTTON_UP:
        from picoware.applications import notifications
        from picoware.system.view import View

        view_manager.add(
            View(
                "notifications",
                notifications.run,
                notifications.start,
                notifications.stop,
            )
        )
        view_manager.switch_to("notifications")
        return

    battery_level: int = view_manager.battery.percentage
    _desktop.set_battery(battery_level)

    if view_manager.in_low_power_mode:
        view_manager.draw.erase()
        _desktop.draw_header(False, view_manager._bluetooth is not None)
        _desktop.set_time(view_manager.time.time)
        _desktop_picoware.draw()
        view_manager.draw.swap()
        return

    # Clear and draw header
    view_manager.draw.erase()
    wifi = view_manager.wifi
    _desktop.draw_header(
        wifi is not None and wifi.is_connected(), view_manager._bluetooth is not None
    )

    # Draw animated picoware text every frame
    _desktop_picoware.draw()

    # Swap buffer to display
    view_manager.draw.swap()

    if not _has_wifi:
        return

    wifi = view_manager.wifi
    is_connected = False if wifi is None else wifi.is_connected()
    _time = view_manager.time
    if not is_connected:
        from picoware.system.wifi import WIFI_STATE_IDLE, WIFI_STATE_TIMEOUT, WIFI_STATE_ISSUE

        now = ticks_ms()
        if wifi is not None and wifi.state in (WIFI_STATE_IDLE, WIFI_STATE_TIMEOUT, WIFI_STATE_ISSUE) and (
            _desktop_wifi_retry_time is None
            or ticks_diff(now, _desktop_wifi_retry_time) >= 5000
        ):
            from picoware.applications.wifi.utils import connect_to_saved_wifi

            _desktop_wifi_retry_time = now
            connect_to_saved_wifi(view_manager)
    elif _time is not None:
        if _desktop_time_updated:
            # time is RTC, so no need to fetch, just pass the updated time
            _desktop.set_time(_time.time)
        elif _time.is_set:
            _desktop_time_updated = True
            if not _desktop_update_fetched:
                if _desktop_http is None:
                    from picoware.system.http import HTTP

                    _desktop_http = HTTP(view_manager=view_manager)
                    if not _desktop_http:
                        view_manager.log(
                            "Failed to create HTTP context for update check", 2
                        )
                        _finish_update()
                        return

                from picoware.applications.system.update import (
                    __check_for_update_start,
                )

                if not __check_for_update_start(_desktop_http, view_manager):
                    view_manager.log("Failed to start update check", 2)
                    _finish_update()
                    return
                _desktop_update_fetched = True  # only check once even on fail...

        elif not _time.is_fetching:
            _desktop_time_updated = False
            _time.fetch(view_manager.gmt_offset)

    # A completed request still needs handling if WiFi disconnected.
    if _desktop_update_fetched and not _desktop_update_parsed:
        if _desktop_http is None:
            view_manager.log("Error checking for update: http context is None", 2)
            _finish_update()
            return
        if not _desktop_http.is_request_complete():
            return
        from picoware.applications.system.update import (
            __check_for_update_is_available,
            __check_for_update_download_start,
        )

        if __check_for_update_is_available(_desktop_http):
            _desktop_update_available = True
            _should_download = view_manager.alert(
                "There's a new Picoware update available!! Press `Center` to start downloading in the background or `Back` to decline. Do not leave the desktop to allow the download to complete."
            )
            if not _should_download:
                view_manager.log("User declined update download")
                _finish_update()
                return
            if not __check_for_update_download_start(
                _desktop_http, view_manager.storage
            ):
                view_manager.alert("Failed to start update download")
                _finish_update()
                return
        else:
            view_manager.log("No update available")
            _finish_update()
        _desktop_update_parsed = True  # only parse once even on fail...
        return

    if _desktop_update_parsed and _desktop_update_available:
        if _desktop_http is None:
            _finish_update()
            return
        if not _desktop_http.is_request_complete():
            return
        if _desktop_http.response and _desktop_http.response.status_code == 200:
            from picoware.applications.system.update import (
                __draw_download_complete,
            )

            __draw_download_complete(view_manager)
        else:
            view_manager.alert("There was an error downloading the update")
        _finish_update()


def stop(view_manager) -> None:
    """Stop the loading animation.

    Args:
        view_manager (ViewManager): The view manager context.
    """
    global _desktop
    global _desktop_picoware
    global _desktop_time_updated
    global _has_wifi
    global _desktop_request_cancelled
    global _desktop_low_power_mode
    global _desktop_time

    if _desktop:
        del _desktop
        _desktop = None
    if _desktop_picoware:
        del _desktop_picoware
        _desktop_picoware = None

    _desktop_time_updated = view_manager.time.is_set
    _desktop_request_cancelled = not _desktop_update_parsed or _desktop_update_available
    if _desktop_http is not None:
        _finish_update()

    _desktop_low_power_mode = False
    _desktop_time = 0
    view_manager.low_power_mode_allowed = True
    view_manager.collect()
