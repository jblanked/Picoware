"""Decorators for feature availability checks."""

import picoware_boards


def audio_required(func: callable) -> callable:
    """Decorator to check if Audio is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when audio is missing.

    Raises:
        RuntimeError: If the decorated function is called without audio support.
    """
    if picoware_boards.BOARD_HAS_AUDIO == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because audio is not available.

            Raises:
                RuntimeError: If audio support is missing on the board.
            """
            raise RuntimeError(
                "%s requires Audio, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def psram_required(func: callable) -> callable:
    """Decorator to check if PSRAM is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when PSRAM is missing.

    Raises:
        RuntimeError: If the decorated function is called without PSRAM support.
    """
    if picoware_boards.BOARD_HAS_PSRAM == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because PSRAM is not available.

            Raises:
                RuntimeError: If PSRAM support is missing on the board.
            """
            raise RuntimeError(
                "%s requires PSRAM, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def server_settings_required(func: callable) -> callable:
    """Decorator to check if server settings are available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when server settings are missing.

    Raises:
        RuntimeError: If the decorated function is called without server settings support.
    """
    if picoware_boards.BOARD_HAS_SD == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because server settings are not available.

            Raises:
                RuntimeError: If server settings support is missing on the board.
            """
            raise RuntimeError(
                "%s requires server settings but storage is not available"
                % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        view_manager = args[0]
        from picoware.system.settings import Settings

        _settings = Settings(view_manager.storage)
        server_settings = _settings.server_settings
        _username = server_settings.get("username")
        _password = server_settings.get("password")

        if not _username or not _password:
            raise RuntimeError(
                "View requires a server username and password to connect.\nAdd them in Library -> System -> Settings -> Server Settings"
            )
        return func(*args, **kwargs)

    return wrapper


def storage_required(func: callable) -> callable:
    """Decorator to check if storage is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when storage is missing.

    Raises:
        RuntimeError: If the decorated function is called without SD storage support.
    """
    if picoware_boards.BOARD_HAS_SD == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because SD storage is not available.

            Raises:
                RuntimeError: If SD storage support is missing on the board.
            """
            raise RuntimeError(
                "%s requires SD storage, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def bluetooth_required(func: callable) -> callable:
    """Decorator to check if Bluetooth is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when Bluetooth is missing.

    Raises:
        RuntimeError: If the decorated function is called without Bluetooth support.
    """
    if picoware_boards.BOARD_HAS_BLUETOOTH == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because Bluetooth is not available.

            Raises:
                RuntimeError: If Bluetooth support is missing on the board.
            """
            raise RuntimeError(
                "%s requires Bluetooth, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def device_required(device_id: int) -> callable:
    """Decorator factory to check if device support is available.

    Args:
        device_id (int): The ID of the required device.

    Returns:
        callable: A decorator that wraps the function, or a stub that
            raises when device support is missing.
    """

    def decorator(func: callable) -> callable:
        """Decorate a function to require a specific device.

        Args:
            func (callable): The function to decorate.

        Returns:
            callable: The wrapped function, or a stub that raises when
                device support is missing.

        Raises:
            RuntimeError: If the decorated function is called without the
                required device support.
        """
        if picoware_boards.BOARD_ID != device_id:

            def unavailable(*args, **kwargs):
                """Raise an error because the required device is not available.

                Raises:
                    RuntimeError: If the required device support is missing on the board.
                """
                raise RuntimeError(
                    "%s requires device ID %d, which is not available"
                    % (func.__name__, device_id)
                )

            return unavailable

        def wrapper(*args, **kwargs):
            """Call the wrapped function with the given arguments.

            Returns:
                object: The result of the wrapped function.
            """
            return func(*args, **kwargs)

        return wrapper

    return decorator


def infrared_rx_required(func: callable) -> callable:
    """Decorator to check if infrared reception support is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when infrared reception is missing.

    Raises:
        RuntimeError: If the decorated function is called without infrared reception support.
    """
    if picoware_boards.BOARD_HAS_IR_RX == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because infrared reception is not available.

            Raises:
                RuntimeError: If infrared reception support is missing on the board.
            """
            raise RuntimeError(
                "%s requires infrared reception, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def infrared_tx_required(func: callable) -> callable:
    """Decorator to check if infrared transmission support is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when infrared transmission is missing.

    Raises:
        RuntimeError: If the decorated function is called without infrared transmission support.
    """
    if picoware_boards.BOARD_HAS_IR == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because infrared transmission is not available.

            Raises:
                RuntimeError: If infrared transmission support is missing on the board.
            """
            raise RuntimeError(
                "%s requires infrared transmission, which is not available"
                % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def keyboard_required(func: callable) -> callable:
    """Decorator to check if keyboard support is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when keyboard support is missing.

    Raises:
        RuntimeError: If the decorated function is called without keyboard support.
    """
    if picoware_boards.BOARD_HAS_KEYBOARD == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because keyboard is not available.

            Raises:
                RuntimeError: If keyboard support is missing on the board.
            """
            raise RuntimeError(
                "%s requires keyboard, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Call the wrapped function with the given arguments.

        Returns:
            object: The result of the wrapped function.
        """
        return func(*args, **kwargs)

    return wrapper


def memory_required(amount: int):
    """Decorator to check if sufficient memory is available.

    Args:
        amount (int): The required amount of memory in bytes.

    Returns:
        callable: The wrapped function, or a stub that raises when memory is insufficient.

    Raises:
        RuntimeError: If the decorated function is called without sufficient memory.
    """
    import gc

    def decorator(func: callable) -> callable:
        def wrapper(*args, **kwargs):
            gc.collect()
            mem_free = gc.mem_free()
            if mem_free < amount:
                raise RuntimeError(
                    "%s requires at least %d bytes of free memory but you have %d"
                    % (func.__name__, amount, mem_free)
                )
            return func(*args, **kwargs)

        return wrapper

    return decorator


def timed_function(func: callable) -> callable:
    """Decorator to measure the execution time of a function in milliseconds: https://docs.micropython.org/en/latest/reference/speed_python.html#id10

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function that measures execution time.
    """
    import time

    myname = getattr(func, "__name__", str(func))

    def new_func(*args, **kwargs):
        t = time.ticks_us()
        result = func(*args, **kwargs)
        delta = time.ticks_diff(time.ticks_us(), t)
        print("Function %s Time = %6.3fms" % (myname, delta / 1000))
        return result

    return new_func


def wifi_required(func: callable) -> callable:
    """Decorator to check if WiFi is available.

    Args:
        func (callable): The function to decorate.

    Returns:
        callable: The wrapped function, or a stub that raises when WiFi is missing.

    Raises:
        RuntimeError: If the decorated function is called without WiFi connected.
    """
    if picoware_boards.BOARD_HAS_WIFI == 0:

        def unavailable(*args, **kwargs):
            """Raise an error because WiFi is not available.

            Raises:
                RuntimeError: If WiFi support is missing on the board.
            """
            raise RuntimeError(
                "%s requires WiFi, which is not available" % func.__name__
            )

        return unavailable

    def wrapper(*args, **kwargs):
        """Connect to saved WiFi and call the wrapped function.

        Args:
            *args: Positional arguments passed to the wrapped function.
            **kwargs: Keyword arguments passed to the wrapped function.

        Returns:
            object: The result of the wrapped function.

        Raises:
            RuntimeError: If WiFi is not connected.
        """
        view_manager = args[0]
        wifi = view_manager.wifi
        if not wifi.is_connected():
            raise RuntimeError(
                "%s requires WiFi, but it is not connected yet." % func.__name__
            )
        from picoware.applications.wifi.utils import connect_to_saved_wifi

        connect_to_saved_wifi(args[0])
        return func(*args, **kwargs)

    return wrapper
