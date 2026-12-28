"""WiFi - WiFi networking interface."""

from utime import ticks_ms, ticks_diff, sleep, sleep_ms
from ujson import loads
from micropython import const

WIFI_STATE_INACTIVE = const(-1)
WIFI_STATE_IDLE = const(0)
WIFI_STATE_CONNECTING = const(1)
WIFI_STATE_CONNECTED = const(2)
WIFI_STATE_ISSUE = const(3)
WIFI_STATE_TIMEOUT = const(4)


class _ConnectionGate:
    """Serialize connection changes and callbacks, allowing callback reentry."""

    def __init__(self):
        from _thread import allocate_lock, get_ident

        self._lock = allocate_lock()
        self._get_ident = get_ident
        self._owner = None
        self._depth = 0

    def __enter__(self):
        owner = self._get_ident()
        if self._owner != owner:
            self._lock.acquire()
            self._owner = owner
        self._depth += 1
        return self

    def __exit__(self, exc_type, exc, traceback):
        self._depth -= 1
        if self._depth == 0:
            self._owner = None
            self._lock.release()


class WiFi:
    """Class to manage WiFi functionality on a MicroPython device.

    Attributes:
        ssid (str): The SSID of the WiFi network.
        password (str): The password for the WiFi network.
        mode (int): The WiFi mode (STA_IF or AP_IF).
        wlan (network.WLAN): The WLAN object for managing WiFi connections.
        connection_start_time (int): The timestamp when the connection attempt started.
        connection_timeout (int): The timeout duration for WiFi connections in seconds.
        error (str): The last error message encountered during WiFi operations.
    """

    def __init__(self, view_manager, timeout: int = 10) -> None:
        """Initialize the WiFi class.

        Args:
            view_manager (ViewManager): The ViewManager instance for thread manager and UART instance.
            timeout (int): Connection timeout in seconds. Defaults to 10.
        """
        from picoware.system.boards import BOARD_FLIPPER_ZERO, BOARD_ID

        self._is_flipper = BOARD_ID == BOARD_FLIPPER_ZERO

        self._thread_lock = None
        self._connection_gate = None
        if not self._is_flipper:
            try:
                from _thread import allocate_lock

                self._connection_gate = _ConnectionGate()
                self._thread_lock = allocate_lock()
            except ImportError:
                pass

        self.ssid = ""
        self.password = ""
        self._wifi_uart = None
        self.wlan = None
        self.mode = 0
        if self._is_flipper:
            try:
                self._wifi_uart = WiFiUART(view_manager.uart, timeout * 1000)
            except Exception:
                self._wifi_uart = None
        else:
            from network import STA_IF, WLAN

            try:
                self.wlan = WLAN(self.mode)
                self.mode = STA_IF
            except Exception as e:
                self.wlan = None
                if view_manager is not None:
                    view_manager.log(str(e))
        self._state = WIFI_STATE_IDLE
        self.connection_start_time = None
        self.connection_timeout = timeout
        self.error = ""
        #
        self._thread = None
        self._thread_running = False
        self._thread_manager = view_manager.thread_manager
        self._current_task = None
        self._connection_attempt = 0
        #
        self._callback_connect: callable = None

    def __del__(self):
        """Destructor to clean up resources."""
        self.__deinit()

    def __close_thread_locked(self):
        """Stop the current task while holding the Wi-Fi lock."""
        if self._current_task:
            self._current_task.stop()
            self._current_task = None
        self._thread_running = False
        self._thread = None

    def __cancel_connection_locked(self):
        """Invalidate a queued or active attempt before releasing the lock."""
        self._connection_attempt += 1
        self.__close_thread_locked()
        self._state = WIFI_STATE_IDLE
        self.connection_start_time = None

    def __deinit(self):
        """Deinitialize the Wi-Fi interface."""
        if self._is_flipper and self._wifi_uart:
            self._wifi_uart.reset()
            del self._wifi_uart
            self._wifi_uart = None
            return
        # Stop queued or running work before releasing the interface.
        if self._thread_lock is not None:
            with self._connection_gate, self._thread_lock:
                self.__cancel_connection_locked()
                self.__reset_wlan_locked()
                self.wlan = None
                self._callback_connect = None
        else:
            self.__power_down_wlan()
            self.wlan = None

    def __power_down_wlan(self):
        if self.wlan is not None:
            # Preserve dev's disconnect-before-power-down and settling delay.
            try:
                self.wlan.disconnect()
                sleep_ms(100)
            except Exception:
                pass
            try:
                self.wlan.active(False)
            except Exception:
                pass

    def __reset_wlan_locked(self):
        self.__power_down_wlan()
        self.ssid = ""
        self.password = ""
        self.connection_timeout = 10
        self.error = ""

    def _should_continue(self) -> bool:
        """Check if the operation should continue running."""
        if self._is_flipper or self._thread_lock is None:
            return False

        with self._thread_lock:
            if self._thread_manager is not None and self._current_task is not None:
                return self._thread_running and not self._current_task.should_stop
            return self._thread_running

    @property
    def callback_connect(self) -> callable:
        """Get the connection callback function."""
        if self._is_flipper or self._thread_lock is None:
            return None

        with self._thread_lock:
            return self._callback_connect

    @callback_connect.setter
    def callback_connect(self, func: callable) -> None:
        """Set the connection callback function.

        The callback receives the Wi-Fi state and an error message (if any).

        Args:
            func (callable): The callback function to set.
        """
        if self._is_flipper or self._thread_lock is None:
            return

        with self._connection_gate, self._thread_lock:
            self._callback_connect = func

    @property
    def device_ip(self):
        """Get the current device IP address."""
        if self._is_flipper or self._thread_lock is None or not self.wlan:
            return ""

        with self._thread_lock:
            return self.wlan.ifconfig()[0] if self.wlan else ""

    @property
    def last_error(self) -> str:
        """Get the last connection error message."""
        if self._is_flipper:
            if not self._wifi_uart:
                return ""
            return self._wifi_uart.last_error

        if self._thread_lock is None or not self.wlan:
            return ""

        with self._thread_lock:
            return self.error

    @property
    def mac_address(self) -> str:
        """Get the MAC address of the Wi-Fi interface."""
        if self._is_flipper:
            if not self._wifi_uart:
                return ""
            return self._wifi_uart.mac_address

        if self._thread_lock is None or not self.wlan:
            return ""

        with self._thread_lock:
            mac = self.wlan.config("mac")
            return ":".join("{:02x}".format(b) for b in mac)

    @property
    def state(self) -> int:
        """Get the current Wi-Fi state."""
        if self._is_flipper:
            if not self._wifi_uart:
                return WIFI_STATE_INACTIVE
            return self._wifi_uart.state

        if self._thread_lock is None or not self.wlan:
            return WIFI_STATE_INACTIVE

        with self._thread_lock:
            return self._state

    @property
    def timeout(self) -> int:
        """Get the connection timeout in seconds."""
        if self._is_flipper:
            return self.connection_timeout

        if self._thread_lock is None or not self.wlan:
            return 0

        with self._thread_lock:
            return self.connection_timeout

    @timeout.setter
    def timeout(self, seconds: int) -> None:
        """Set the connection timeout in seconds.

        Args:
            seconds (int): The timeout in seconds.
        """
        if self._is_flipper:
            self.connection_timeout = seconds
            return

        if self._thread_lock is None or not self.wlan:
            return

        with self._thread_lock:
            self.connection_timeout = seconds

    def connect(self, ssid: str, password: str = "", sta_mode: bool = True) -> bool:
        """Connect to a Wi-Fi network.

        Args:
            ssid (str): SSID of the Wi-Fi network.
            password (str): Password for the Wi-Fi network. Defaults to "".
            sta_mode (bool): True for station mode (STA_IF), False for access point mode (AP_IF). Defaults to True.

        Returns:
            bool: True if the connection succeeded, False otherwise.
        """
        if self._is_flipper:
            if not self._wifi_uart:
                return False
            if self._wifi_uart.connect(ssid, password, sta_mode):
                self.ssid = ssid
                self.password = password
                self._state = WIFI_STATE_CONNECTED
                return True
            return False

        if self.wlan is None:
            return False

        from network import STA_IF, AP_IF

        _mode = STA_IF if sta_mode else AP_IF

        if _mode == STA_IF:
            if self._thread_lock is None:
                self.error = "Threading not available."
                self._state = WIFI_STATE_ISSUE
                return False
            with self._connection_gate, self._thread_lock:
                if self.wlan is None:
                    return False
                self.__cancel_connection_locked()
                attempt = self._connection_attempt
            return self.__connect_station(ssid, password, attempt)

        try:
            self.wlan.config(ssid=ssid, password=password)
            self.wlan.active(True)
            self.mode = _mode
            self.ssid = ssid
            self.password = password
            return True
        except Exception as e:
            self.error = "Failed to set up Access Point: %s" % str(e)
            return False

    def __same_station_locked(self, ssid, password):
        """Reuse only a verified, still-current station association."""
        if self._state != WIFI_STATE_CONNECTED or self.ssid != ssid or self.password != password:
            return False
        try:
            from network import STA_IF

            return self.mode == STA_IF and self.wlan.isconnected()
        except Exception:
            return False

    def __connect_station(self, ssid, password, attempt):
        """Run one station attempt; stale workers cannot change a new attempt."""
        callback = None
        state = WIFI_STATE_IDLE
        error = ""
        submitted = False
        try:
            with self._thread_lock:
                if attempt != self._connection_attempt or self.wlan is None:
                    return False
                if self._current_task is not None and self._current_task.should_stop:
                    self._state = WIFI_STATE_IDLE
                    return False
                self._thread_running = True
                self._state = WIFI_STATE_CONNECTING
                self.connection_start_time = ticks_ms()
                # A previous or still-disconnecting association must not be
                # mistaken for success on the requested network. Power down
                # before replacing an earlier request, even if not connected.
                self.wlan.active(False)
            while True:
                with self._thread_lock:
                    if attempt != self._connection_attempt or self.wlan is None:
                        return False
                    if not self._thread_running or (
                        self._current_task is not None and self._current_task.should_stop
                    ):
                        self._state = WIFI_STATE_IDLE
                        self.wlan.disconnect()
                        self.wlan.active(False)
                        break
                    connected = self.wlan.isconnected()
                    if not submitted and not connected:
                        self.wlan.active(True)
                        if self.wlan.isconnected():
                            self._state = WIFI_STATE_ISSUE
                            self.error = "Previous Wi-Fi association is still active."
                            break
                        self.wlan.connect(ssid, password)
                        submitted = True
                        connected = self.wlan.isconnected()
                    if submitted and connected:
                        from network import STA_IF

                        self.mode = STA_IF
                        self.ssid = ssid
                        self.password = password
                        self._state = WIFI_STATE_CONNECTED
                        self.error = ""
                        break
                    if ticks_diff(ticks_ms(), self.connection_start_time) > self.connection_timeout * 1000:
                        self._state = WIFI_STATE_TIMEOUT
                        self.wlan.disconnect()
                        self.error = "Connection timed out."
                        break
                sleep(0.1)
        except Exception as e:
            with self._thread_lock:
                if attempt != self._connection_attempt or self.wlan is None:
                    return False
                self._state = WIFI_STATE_ISSUE
                self.error = "Error: %s" % str(e)
        finally:
            with self._thread_lock:
                if attempt == self._connection_attempt:
                    self.connection_start_time = None
                    if self._state == WIFI_STATE_CONNECTING:
                        self._state = WIFI_STATE_IDLE
                    state = self._state
                    error = self.error
                    if state != WIFI_STATE_IDLE:
                        callback = self._callback_connect
                    self.__close_thread_locked()

        # Serialize delivery with cancellation, but release the WLAN lock so
        # callbacks can read state or initiate another connection themselves.
        # The reentrant gate prevents a different thread from invalidating
        # the selected result between validation and invocation.
        with self._connection_gate:
            with self._thread_lock:
                if attempt != self._connection_attempt or self.wlan is None:
                    return False
                if callback is not self._callback_connect:
                    callback = None
            if callback is not None:
                try:
                    callback(state, error)
                except Exception as e:
                    with self._thread_lock:
                        if attempt == self._connection_attempt:
                            self.error = "Error: %s" % str(e)
                    return False
            return state == WIFI_STATE_CONNECTED

    def connect_async(
        self, ssid: str, password: str = "", sta_mode: bool = True
    ) -> bool:
        """Connect to a Wi-Fi network asynchronously.

        Args:
            ssid (str): SSID of the Wi-Fi network.
            password (str): Password for the Wi-Fi network. Defaults to "".
            sta_mode (bool): True for station mode (STA_IF), False for access point mode (AP_IF). Defaults to True.

        Returns:
            bool: True if the connection was started.
        """
        if self._is_flipper:
            if not self._wifi_uart:
                return False
            if self._wifi_uart.connect(ssid, password, sta_mode):
                self.ssid = ssid
                self.password = password
                self._state = WIFI_STATE_CONNECTED
                return True
            return False
        if sta_mode and self._thread_lock is not None:
            with self._connection_gate, self._thread_lock:
                if self.wlan is None:
                    return False
                try:
                    if self.__same_station_locked(ssid, password):
                        return True
                    self.__cancel_connection_locked()
                    attempt = self._connection_attempt
                    self._state = WIFI_STATE_CONNECTING
                    if self._thread_manager:
                        from picoware.system.thread import ThreadTask

                        task = ThreadTask(
                            "WiFi",
                            function=self.__connect_station,
                            args=(ssid, password, attempt),
                        )
                        self._current_task = task
                        self._thread_manager.add_task(task)
                    else:
                        import _thread

                        self._thread = _thread.start_new_thread(
                            self.__connect_station, (ssid, password, attempt)
                        )
                    return True
                except Exception as e:
                    self.__cancel_connection_locked()
                    self._state = WIFI_STATE_ISSUE
                    self.error = "Failed to start WiFi connection thread: %s" % str(e)
                    return False

        if self.wlan is None:
            return False
        try:
            if self.wlan.isconnected() and ssid == self.ssid:
                self._state = WIFI_STATE_CONNECTED
                return True

            self._state = WIFI_STATE_CONNECTING
            if self._thread_manager:
                # Use ThreadManager
                from picoware.system.thread import ThreadTask

                task = ThreadTask(
                    "WiFi",
                    function=self.connect,
                    args=(ssid, password, sta_mode),
                )
                self._current_task = task
                self._thread_manager.add_task(task)
                return True

            if self._thread_lock is not None:
                import _thread

                # Start the request in a separate thread
                self._thread = _thread.start_new_thread(
                    self.connect,
                    (ssid, password, sta_mode),
                )
                return True

            self.error = "Threading not available."
            self._state = WIFI_STATE_ISSUE
            return False
        except Exception as e:
            self.error = "Failed to start WiFi connection thread: %s" % str(e)
            self._state = WIFI_STATE_ISSUE
            return False

    def csi(
        self, enable: bool, buffer_size: int = 32, callback: callable = None
    ) -> bool:
        """Enable or disable Channel State Information (CSI), which provides per-packet physical layer channel data derived from received Wi-Fi frames

        If the Wi-Fi driver does not support CSI, this returns False and records that reason in self.error.

        https://docs.micropython.org/en/v1.29.0/library/network.WLAN.html#csi-methods-esp32-only

        Args:
            enable (bool): True to enable CSI, False to disable.
            buffer_size (int, optional): Size of the buffer for CSI data. Defaults to 32.
            callback (callable, optional): Function to call with CSI data. It should accept two arguments: the CSI buffer and the number of dropped CSI packets. (disable and re-enable with higher buffer size if frequent drops occur)

        Returns:
            bool: True if the operation was successful.
        """
        if self._is_flipper or self.wlan is None:
            self.error = "CSI not supported on this device."
            return False
        if enable and not self.is_connected():
            self.error = "CSI can only be enabled when connected to a Wi-Fi network."
            return False

        try:
            if enable:
                self.wlan.csi_enable(buffer_size=buffer_size)
                if callback:
                    if self._thread_lock is None:
                        self.error = "Threading not available for CSI callback."
                        return False
                    from picoware.system.thread import ThreadTask

                    self._thread_running = True

                    def csi_callback():
                        csi_buffer = []
                        wlan = self.wlan
                        while self._thread_running:
                            csi_buffer = wlan.csi_read(csi_buffer)
                            if csi_buffer:
                                callback(
                                    csi_buffer, wlan.csi_available(), wlan.csi_dropped()
                                )

                    task = ThreadTask(
                        "CSI",
                        function=csi_callback,
                        args=(),
                    )
                    self._current_task = task
                    self._thread_manager.add_task(task)
                    return True

            else:
                self.wlan.csi_disable()
                if self._current_task:
                    self._current_task.stop()
                    self._current_task = None
                self._thread_running = False
            return True
        except Exception as e:
            error_message = str(e)
            # ESP_ERR_NOT_SUPPORTED falls through MicroPython's generic Wi-Fi error formatter.
            if error_message == "Wifi Unknown Error 0x0106":
                self.error = "CSI is not supported by this Wi-Fi driver."
            else:
                self.error = "Failed to configure CSI: %s" % error_message
            self._thread_running = False
            return False

    def disconnect(self):
        """Disconnect from the Wi-Fi network."""
        if self._is_flipper:
            if self._wifi_uart:
                self._wifi_uart.disconnect()
            return
        if self._thread_lock is None or self.wlan is None:
            return
        with self._connection_gate, self._thread_lock:
            if self.wlan is None:
                return
            connecting = self._state == WIFI_STATE_CONNECTING
            self.__cancel_connection_locked()
            self.error = ""
            self.wlan.disconnect()
            if connecting:
                self.wlan.active(False)

    def is_connected(self):
        """Check if the device is connected to a Wi-Fi network."""
        if self._is_flipper:
            if not self._wifi_uart:
                return False
            return self._wifi_uart.is_connected()
        if self._thread_lock is None or self.wlan is None:
            return False
        with self._thread_lock:
            return self.wlan is not None and self.wlan.isconnected()

    def scan(self) -> list:
        """Scan for available Wi-Fi networks."""
        if self._is_flipper:
            if not self._wifi_uart:
                return []
            ssids = self._wifi_uart.scan()
            if not ssids:
                return []
            return [(bytes(ssid, "utf-8"), 0, 0, 0, 0, 0) for ssid in ssids]
        if self.wlan is None:
            return []
        self.wlan.active(True)
        return self.wlan.scan()

    def status(self) -> int:
        """Get the current Wi-Fi connection status."""
        if self._is_flipper:
            if not self._wifi_uart:
                return WIFI_STATE_INACTIVE
            return self._wifi_uart.status()

        if self.wlan is None:
            return WIFI_STATE_INACTIVE

        from network import (
            STAT_IDLE,
            STAT_CONNECTING,
            STAT_GOT_IP,
            STAT_NO_AP_FOUND,
            STAT_WRONG_PASSWORD,
            STAT_CONNECT_FAIL,
        )

        if self._thread_lock is None:
            return WIFI_STATE_INACTIVE

        with self._thread_lock:
            status = self.wlan.status()
            if status == STAT_IDLE:
                return WIFI_STATE_IDLE
            if status == STAT_CONNECTING:
                return WIFI_STATE_CONNECTING
            if status == STAT_GOT_IP:
                return WIFI_STATE_CONNECTED
            if status == STAT_WRONG_PASSWORD:
                self.error = "Wrong password."
                return WIFI_STATE_ISSUE
            if status == STAT_NO_AP_FOUND:
                self.error = "No access point found."
                return WIFI_STATE_ISSUE
            if status == STAT_CONNECT_FAIL:
                self.error = "Failed to connect."
                return WIFI_STATE_ISSUE

            self.error = "Status not recognized so deemed inactive."

        return WIFI_STATE_INACTIVE

    def reset(self):
        """Reset the Wi-Fi configuration."""
        if self._is_flipper:
            if self._wifi_uart:
                self._wifi_uart.reset()
            return
        if self._thread_lock is None:
            return
        with self._connection_gate, self._thread_lock:
            self.__cancel_connection_locked()
            self.__reset_wlan_locked()


class WiFiUART:
    """Class to manage WiFi functionality on a MicroPython device.

    Attributes:
        uart: The UART object for communication with the WiFi module.
        error (str): The last error message encountered during WiFi operations.
        timeout_ms (int): The timeout for UART receiving
    """

    def __init__(self, uart=None, timeout_ms: int = 5000):
        """Initialize the WiFiUART instance.

        Args:
            uart: The UART object for communication with the WiFi module.
            timeout_ms (int): The timeout for UART receiving in milliseconds. Defaults to 5000.
        """
        self.uart = None
        if uart is None:
            from picoware.system.uart import UART

            self.uart = UART(timeout=timeout_ms)
        else:
            self.uart = uart
        if self.uart and not self.ping():
            print("FlipperHTTP board not connected...")
            self.uart = None
        self.error = ""
        self.timeout_ms = timeout_ms

    @property
    def device_ip(self):
        """Get the current device IP address."""
        if not self.uart:
            return ""
        return self.__send_and_wait("[IP/ADDRESS]")

    @property
    def last_error(self):
        """Get the last error message encountered during WiFi operations."""
        return self.error

    @property
    def mac_address(self):
        """Get the current device MAC address."""
        return ""

    @property
    def state(self):
        """Get the current WiFi state."""
        _status = self.__send_and_wait("[WIFI/STATUS]")
        if "true" in _status:
            return WIFI_STATE_CONNECTED
        return WIFI_STATE_IDLE

    def __send_and_wait(self, command: str) -> str:
        """Send a command to the UART and wait for a response.

        Args:
            command (str): The command to send.

        Returns:
            str: The response from the UART.
        """
        if not self.uart:
            return ""
        self.uart.println(command)
        while self.uart.is_sending:
            pass
        data = self.uart.read_line()
        if not data:
            return "[ERROR] No data returned"
        if "[ERROR]" in data:
            self.error = data
        return data

    def connect(self, ssid: str, password: str = "", sta_mode: bool = True) -> bool:
        """Connect to a Wi-Fi network.

        Args:
            ssid (str): SSID of the Wi-Fi network.
            password (str): Password for the Wi-Fi network. Defaults to "".
            sta_mode (bool): True for station mode (STA_IF), False for access point mode (AP_IF). Defaults to True.

        Returns:
            bool: True if the connection succeeded, False otherwise.
        """
        if not self.uart:
            return False
        if sta_mode:
            response = self.__send_and_wait(
                '[WIFI/SAVE]{"ssid":"%s","password":"%s"}' % (ssid, password)
            )
            return "[ERROR]" not in response
        response = self.__send_and_wait('[WIFI/AP]{"ssid":"%s"}' % ssid)
        return "[AP/CONNECTED]" in response

    def connect_async(
        self, ssid: str, password: str = "", sta_mode: bool = True
    ) -> bool:
        """Initiate an asynchronous connection to a Wi-Fi network.

        Args:
            ssid (str): SSID of the Wi-Fi network.
            password (str): Password for the Wi-Fi network. Defaults to "".
            sta_mode (bool): True for station mode (STA_IF), False for access point mode (AP_IF). Defaults to True.

        Returns:
            bool: True if the command to initiate the connection was sent successfully, False otherwise.
        """
        if not self.uart:
            return False
        # for now, this is mainly for Flipper, so leave as synch
        return self.connect(ssid, password, sta_mode)

    def disconnect(self) -> None:
        """Disconnect from the current Wi-Fi network.

        Returns:
            None
        """
        if not self.uart:
            return
        self.uart.println("[WIFI/DISCONNECT]")

    def is_connected(self) -> bool:
        """Check if the device is currently connected to a Wi-Fi network.

        Returns:
            bool: True if connected, False otherwise.
        """
        return self.state == WIFI_STATE_CONNECTED

    def ping(self) -> bool:
        """Check for pong response"""
        return "PONG" in self.__send_and_wait("[PING]")

    def scan(self) -> list:
        """Scan for available Wi-Fi networks."""
        if not "[GET/SUCCESS]" in self.__send_and_wait("[WIFI/SCAN]"):
            return []
        response = self.uart.read_line()
        if response:
            end = response.find("]}") + 2
            _res = response[:end]
            try:
                d = loads(_res)
                return d["networks"]
            except Exception as e:
                print("Failed to load response: %s" % str(e))
        return []

    def status(self) -> int:
        """Get the current Wi-Fi status.

        Returns:
            int: The current Wi-Fi status as one of the WIFI_STATE_* constants.
        """
        return self.state

    def reset(self) -> None:
        """Reset the Wi-Fi module.

        Returns:
            None
        """
        self.error = ""


class WiFiBLE:
    """Class to manage WiFi functionality on a MicroPython device.

    Attributes:
        bluetooth: The Bluetooth object for communication with the WiFi module.
        error (str): The last error message encountered during WiFi operations.
        timeout_ms (int): The timeout for BLE connecting in milliseconds. Defaults to 10000.
    """

    RECEIVER = 0
    SENDER = 1

    __slots__ = ("ble", "error", "timeout_ms", "_last_message", "_type")

    def __init__(self, bluetooth, timeout_ms: int = 10000, _type: int = RECEIVER):
        """Initialize the WiFiBLE instance.

        Args:
            bluetooth: The BLE object for communication with the WiFi module.
            timeout_ms (int): The timeout for BLE connecting in milliseconds. Defaults to 10000.
            _type (int): The type of BLE device, either RECEIVER (peripheral) or SENDER (central). Defaults to RECEIVER.
        """
        self.ble = bluetooth
        self.error = ""
        self.timeout_ms = timeout_ms  # for connecting
        self._last_message = None
        self._type = _type
        if self.ble is None or not self.ping():
            print("Bluetooth board not connected...")
            self.ble = None

    @property
    def device_ip(self):
        """Get the current device IP address."""
        if not self.ble:
            return ""
        return self.__send_and_wait("[IP/ADDRESS]")

    @property
    def last_error(self):
        """Get the last error message encountered during WiFi operations."""
        return self.error

    @property
    def mac_address(self):
        """Get the current device MAC address."""
        if not self.ble:
            return ""
        return self.__send_and_wait("[MAC/ADDRESS]")

    @property
    def state(self):
        """Get the current WiFi state."""
        _status = self.__send_and_wait("[WIFI/STATUS]")
        if "true" in _status:
            return WIFI_STATE_CONNECTED
        return WIFI_STATE_IDLE

    def __on_data_received(self, data) -> None:
        """Store an incoming chat message.

        Args:
            data (bytes): Raw data received over BLE.
        """
        if isinstance(data, str):
            text = data.strip()
        else:
            payload = bytes(data)
            try:
                text = payload.decode("utf-8").strip()
            except UnicodeError:
                text = payload.hex()
        if text:
            self._last_message = text

    def __send(self, command: str) -> bool:
        """Send a command to the UART without waiting for a response.

        Args:
            command (str): The command to send.
        """
        if not self.ble:
            return False
        if self._type == self.RECEIVER:
            return self.ble.send(command)
        return self.ble.write(command)

    def __send_and_wait(self, command: str) -> str:
        """Send a command to the UART and wait for a response.

        Args:
            command (str): The command to send.

        Returns:
            str: The response from the UART.
        """
        if not self.ble:
            return ""
        self.error = None
        self._last_message = None
        # A WiFiBLE and HTTPBLE may share one connection; route each reply
        # to the client currently making the synchronous request.
        if self._type == self.RECEIVER:
            self.ble.on_write(self.__on_data_received)
        else:
            self.ble.on_notify(self.__on_data_received)
        if not self.__send(command):
            self.error = "[ERROR] BLE send failed"
            return self.error
        started = ticks_ms()
        while self._last_message is None:
            if ticks_diff(ticks_ms(), started) >= self.timeout_ms:
                self.error = "[ERROR] BLE response timed out"
                return self.error
            sleep_ms(1)
        data = self._last_message
        if not data:
            return "[ERROR] No data returned"
        if "[ERROR]" in data:
            self.error = data
        return data

    def connect(self, ssid: str, password: str = "", sta_mode: bool = True) -> bool:
        """Connect to a Wi-Fi network.

        Args:
            ssid (str): SSID of the Wi-Fi network.
            password (str): Password for the Wi-Fi network. Defaults to "".
            sta_mode (bool): True for station mode (STA_IF), False for access point mode (AP_IF). Defaults to True.

        Returns:
            bool: True if the connection succeeded, False otherwise.
        """
        if not self.ble:
            return False
        if sta_mode:
            response = self.__send_and_wait(
                '[WIFI/SAVE]{"ssid":"%s","password":"%s"}' % (ssid, password)
            )
            return "[ERROR]" not in response
        response = self.__send_and_wait('[WIFI/AP]{"ssid":"%s"}' % ssid)
        return "[AP/CONNECTED]" in response

    def connect_async(
        self, ssid: str, password: str = "", sta_mode: bool = True
    ) -> bool:
        """Initiate an asynchronous connection to a Wi-Fi network.

        Args:
            ssid (str): SSID of the Wi-Fi network.
            password (str): Password for the Wi-Fi network. Defaults to "".
            sta_mode (bool): True for station mode (STA_IF), False for access point mode (AP_IF). Defaults to True.

        Returns:
            bool: True if the command to initiate the connection was sent successfully, False otherwise.
        """
        if not self.ble:
            return False
        # for now, this is mainly for Flipper, so leave as synch
        return self.connect(ssid, password, sta_mode)

    def disconnect(self) -> None:
        """Disconnect from the current Wi-Fi network.

        Returns:
            None
        """
        if not self.ble:
            return
        self.__send("[WIFI/DISCONNECT]")

    def is_connected(self) -> bool:
        """Check if the device is currently connected to a Wi-Fi network.

        Returns:
            bool: True if connected, False otherwise.
        """
        return self.state == WIFI_STATE_CONNECTED

    def ping(self) -> bool:
        """Check for pong response"""
        return "PONG" in self.__send_and_wait("[PING]")

    def scan(self) -> list:
        """Scan for available Wi-Fi networks."""
        if not "[GET/SUCCESS]" in self.__send_and_wait("[WIFI/SCAN]"):
            return []
        response = self._last_message
        if response:
            start = response.find("{")
            end = response.rfind("}") + 1
            _res = response[start:end]
            try:
                d = loads(_res)
                return d["networks"]
            except Exception as e:
                print("Failed to load response: %s" % str(e))
        return []

    def status(self) -> int:
        """Get the current Wi-Fi status.

        Returns:
            int: The current Wi-Fi status as one of the WIFI_STATE_* constants.
        """
        return self.state

    def reset(self) -> None:
        """Reset the Wi-Fi module.

        Returns:
            None
        """
        self.error = ""
