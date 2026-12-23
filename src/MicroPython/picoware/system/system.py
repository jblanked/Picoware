"""System - Basic system operations."""


class System:
    """Handle basic system operations."""

    @property
    def board_id(self) -> int:
        """Return the board ID."""
        from picoware_boards import BOARD_ID

        return BOARD_ID

    @property
    def board_name(self):
        """Return the board name."""
        from picoware_boards import get_device_name

        return get_device_name()

    @property
    def device_name(self):
        """Return the device name."""
        from picoware_boards import get_current_name

        return get_current_name()

    @property
    def free_psram(self):
        """Return the amount of free PSRAM memory."""
        from picoware_boards import BOARD_HAS_PSRAM

        if BOARD_HAS_PSRAM == 0:
            return 0

        from picoware.system.psram import PSRAM

        psram = PSRAM()
        return psram.free_heap_size

    @property
    def free_heap(self) -> int:
        """Return the amount of free heap memory."""
        from gc import mem_free

        return mem_free()

    @property
    def freq(self):
        """Return MCU frequency."""
        import machine

        try:
            freq = machine.freq() / 1000000
        except Exception:
            # unpack tuple
            freq = machine.freq()[0] / 1000000
        return int(freq)

    @property
    def has_audio(self) -> bool:
        """Return True if the device has audio capabilities."""
        from picoware_boards import BOARD_HAS_AUDIO

        return BOARD_HAS_AUDIO == 1

    @property
    def has_psram(self) -> bool:
        """Return True if the device has PSRAM capabilities."""
        from picoware_boards import BOARD_HAS_PSRAM

        return BOARD_HAS_PSRAM == 1

    @property
    def has_sd_card(self) -> bool:
        """Return True if the device has an SD card slot."""
        from picoware_boards import BOARD_HAS_SD

        return BOARD_HAS_SD == 1

    @property
    def has_storage(self) -> bool:
        """Return True if the device has persistent file storage."""
        from picoware_boards import BOARD_HAS_SD

        return BOARD_HAS_SD == 1

    @property
    def has_touch(self):
        """Return True if the device has touch capabilities."""
        from picoware_boards import BOARD_HAS_TOUCH

        return BOARD_HAS_TOUCH == 1

    @property
    def has_wifi(self):
        """Return True if the device has WiFi capabilities."""
        from picoware_boards import BOARD_HAS_WIFI

        return BOARD_HAS_WIFI == 1

    @property
    def has_bluetooth(self):
        """Return True if the device has Bluetooth capabilities."""
        from picoware_boards import BOARD_HAS_BLUETOOTH

        return BOARD_HAS_BLUETOOTH == 1

    @property
    def is_circular(self):
        """Return True if the device has a circular display."""
        from picoware_boards import is_circular, BOARD_ID

        return is_circular(BOARD_ID)

    @property
    def free_flash(self):
        """Return the free space in the flash filesystem."""
        from os import statvfs

        stat = statvfs("/")
        free = stat[0] * stat[3]

        return free

    @property
    def total_flash(self):
        """Return the total flash memory size."""
        try:
            from esp import flash_size

            return flash_size()
        except ImportError:
            from os import statvfs

            stat = statvfs("/")
            return stat[1] * stat[2]

    @property
    def used_flash(self):
        """Return the used space in the flash filesystem."""
        from os import statvfs

        stat = statvfs("/")
        size = stat[1] * stat[2]
        free = stat[0] * stat[3]
        used = size - free

        return used

    @property
    def total_heap(self):
        """Return the total heap memory size."""
        from gc import mem_free, mem_alloc

        return mem_free() + mem_alloc()

    @property
    def total_psram(self):
        """Return the total PSRAM memory size."""
        from picoware_boards import BOARD_HAS_PSRAM

        if BOARD_HAS_PSRAM == 0:
            return 0

        from picoware.system.psram import PSRAM

        psram = PSRAM()
        return psram.total_heap_size

    @property
    def used_heap(self):
        """Return the total heap memory used."""
        from gc import mem_alloc

        return mem_alloc()

    @property
    def used_stack(self):
        """Return the total stack memory used."""
        from micropython import stack_use

        return stack_use()

    @property
    def used_psram(self):
        """Return the total PSRAM memory used."""
        from picoware_boards import BOARD_HAS_PSRAM

        if BOARD_HAS_PSRAM == 0:
            return 0

        from picoware.system.psram import PSRAM

        psram = PSRAM()
        return psram.used_heap_size

    @property
    def version(self) -> str:
        """Return the Picoware version."""
        return "2.8.0"

    def bootloader_mode(self):
        """Enter the bootloader mode."""
        from machine import bootloader

        bootloader()

    def hard_reset(self):
        """Reboot the system."""
        from machine import reset

        reset()

    def shutdown_device(self, view_manager=None):
        """Shut down the device.

        Args:
            view_manager (ViewManager): Optional manager to show a shutdown alert. Defaults to None.
        """
        from picoware_boards import (
            BOARD_HAS_PSRAM,
            BOARD_ID,
            BOARD_FLIPPER_ZERO,
            BOARD_WAVESHARE_C6_2_06,
            BOARD_WAVESHARE_2_06,
            BOARD_CROWPANEL_WATCH_2_01,
        )

        if BOARD_ID in (
            BOARD_WAVESHARE_C6_2_06,
            BOARD_WAVESHARE_2_06,
            BOARD_CROWPANEL_WATCH_2_01,
        ):
            from cardputer_battery import shutdown

            if view_manager:
                view_manager.__cleanup()
            shutdown()
            return

        if BOARD_ID == BOARD_FLIPPER_ZERO:
            from flipper_battery import shutdown

            if view_manager:
                view_manager.__cleanup()
            shutdown()
            return

        if BOARD_HAS_PSRAM == 0:
            return

        from picoware_southbridge import is_power_off_supported, write_power_off_delay

        if is_power_off_supported():
            if view_manager:
                view_manager.alert(
                    "Click 'BACK', the device will turn off in 5 seconds"
                )
                view_manager.__cleanup()
                write_power_off_delay(0)

    def soft_reset(self):
        """Reboot the system without resetting the hardware."""
        from machine import soft_reset

        soft_reset()
