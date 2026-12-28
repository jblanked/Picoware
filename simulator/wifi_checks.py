"""Offline regression checks for safe station connections and cancellation."""

from time import sleep_ms, ticks_diff, ticks_ms


def check_wifi_cancellation():
    import network
    from picoware.system.boards import BOARD_ID, BOARD_FLIPPER_ZERO
    from picoware.system.thread import ThreadManager
    from picoware.system.wifi import (
        WiFi, WIFI_STATE_IDLE, WIFI_STATE_CONNECTED, WIFI_STATE_TIMEOUT,
    )

    if BOARD_ID == BOARD_FLIPPER_ZERO:
        print("[sim-check:skip] station Wi-Fi cancellation on Flipper UART")
        return

    class Context:
        def __init__(self):
            self.thread_manager = ThreadManager()

        def log(self, message):
            print(message)

    context = Context()
    manager = context.thread_manager
    wifi = WiFi(context)
    network.sim_reset()
    missing = "Picoware-Cancel-Test-Missing"
    saved = "Picoware-Sim"

    def wait_until(predicate):
        start = ticks_ms()
        while not predicate():
            manager.run()
            sleep_ms(10)
            assert ticks_diff(ticks_ms(), start) < 5000, "Wi-Fi worker did not settle"

    def assert_cancelled(task):
        assert task.should_stop
        assert wifi._current_task is None
        assert wifi.state == WIFI_STATE_IDLE
        assert wifi.connection_start_time is None
        assert not wifi._thread_running

    try:
        # A queued connection must not begin after the user disconnects.
        assert wifi.connect_async(missing)
        task = wifi._current_task
        wifi.disconnect()
        assert_cancelled(task)
        manager.run()
        assert task.run_count == 0 and manager.is_idle

        # A running connection must terminate and return to IDLE immediately.
        assert wifi.connect_async(missing)
        task = wifi._current_task
        wait_until(lambda: wifi.wlan.status() == network.STAT_NO_AP_FOUND)
        wifi.disconnect()
        assert_cancelled(task)
        wait_until(lambda: manager.is_idle)
        assert_cancelled(task)

        # Replace an active attempt before its worker exits. The old worker
        # must not clear or stop the replacement task.
        assert wifi.connect_async(missing)
        old = wifi._current_task
        wait_until(lambda: wifi.wlan.status() == network.STAT_NO_AP_FOUND)
        wifi.disconnect()
        assert wifi.connect_async(saved)
        replacement = wifi._current_task
        assert replacement is not old
        wait_until(lambda: manager.is_idle)
        assert old.should_stop
        assert wifi.state == WIFI_STATE_CONNECTED and wifi.is_connected()
        assert replacement.run_count == 1 and wifi._current_task is None

        # Simulate the dispatch race: scheduler selected an old task, but its
        # function enters after reset and a replacement has been queued.
        wifi.reset()
        assert wifi.connect_async(missing)
        old = wifi._current_task
        wifi.reset()
        assert wifi.connect_async(saved)
        replacement = wifi._current_task
        assert old.function(*old.args) is False
        assert wifi._current_task is replacement and not replacement.should_stop
        wait_until(lambda: manager.is_idle)
        assert wifi.state == WIFI_STATE_CONNECTED and wifi.is_connected()

        print("[sim-check:ok] Wi-Fi queued/active disconnect, immediate replacement, late cancelled worker")

        # Direct scheduler cancellation retains dev's radio power-down.
        wifi.reset()
        assert wifi.connect_async(missing)
        task = wifi._current_task
        wait_until(lambda: wifi.wlan.status() == network.STAT_NO_AP_FOUND)
        task.stop()
        wait_until(lambda: manager.is_idle)
        assert wifi.state == WIFI_STATE_IDLE and not wifi.wlan.active()
        assert wifi._current_task is None and wifi.connection_start_time is None
        print("[sim-check:ok] Wi-Fi scheduler stop powers down station")

        # Moving between two real simulator associations must update the
        # radio itself, not merely the WiFi object's SSID.
        second = "Picoware-Switch-Test"
        network.sim_add_ap(second, "test-password")
        assert wifi.connect(second, "test-password")
        assert wifi.wlan.config("ssid") == second and wifi.ssid == second
        assert wifi.connect_async(saved)
        wait_until(lambda: manager.is_idle)
        assert wifi.is_connected() and wifi.wlan.config("ssid") == saved

        # A failed switch cannot report the old usable association as new.
        wifi.timeout = 0
        assert not wifi.connect(second, "wrong-password")
        assert wifi.state == WIFI_STATE_TIMEOUT and not wifi.is_connected()
        assert wifi.connect(saved)

        class DelayedWLAN(network.WLAN):
            def __init__(self, mode):
                super().__init__(mode)
                self.stale_reads = 0
                self.delay = 3

            def active(self, state=None):
                was_connected = super().isconnected()
                result = super().active(state)
                if state is False and was_connected:
                    self.stale_reads = self.delay
                return result

            def isconnected(self):
                if self.stale_reads:
                    self.stale_reads -= 1
                    return True
                return super().isconnected()

            def connect(self, ssid, password=""):
                assert not self.stale_reads, "old association still visible"
                return super().connect(ssid, password)

        wifi.reset()
        wifi.wlan = DelayedWLAN(network.STA_IF)
        assert wifi.connect(saved)
        wifi.timeout = 2
        assert wifi.connect(second, "test-password")
        assert wifi.wlan.config("ssid") == second
        # A driver stuck reporting the prior association must time out,
        # without even submitting the new connection request.
        wifi.wlan.delay = 1000
        wifi.timeout = 0
        assert not wifi.connect(saved)
        assert wifi.state == WIFI_STATE_TIMEOUT
        assert wifi.wlan.config("ssid") == second
        wifi.wlan.stale_reads = 0
        wifi.reset()
        wifi.wlan = network.WLAN(network.STA_IF)
        print("[sim-check:ok] Wi-Fi synchronous/asynchronous network switch, bad password, delayed/stuck disassociation")

        # Dispatch a cancellation at the precise gap after cleanup and
        # before delivery of a successful connection's completion callback.
        events = []
        wifi.callback_connect = lambda state, error: events.append(state)
        original_lock = wifi._thread_lock

        class InterleaveLock:
            def __init__(self):
                self.armed = True

            def __enter__(self):
                original_lock.acquire()
                return self

            def __exit__(self, exc_type, exc, traceback):
                original_lock.release()
                if (
                    self.armed and wifi._state == WIFI_STATE_CONNECTED
                    and not wifi._thread_running and wifi._current_task is None
                ):
                    self.armed = False
                    wifi.disconnect()

        lock = InterleaveLock()
        wifi._thread_lock = lock
        try:
            assert not wifi.connect(saved)
            assert not lock.armed
            assert wifi.state == WIFI_STATE_IDLE and not events
        finally:
            wifi._thread_lock = original_lock

        # Callback delivery can itself queue a new attempt, without deadlock.
        def replace_on_timeout(state, error):
            events.append(state)
            if state == WIFI_STATE_TIMEOUT:
                wifi.timeout = 2
                assert wifi.connect_async(saved)

        wifi.callback_connect = replace_on_timeout
        wifi.timeout = 0
        assert wifi.connect_async(missing)
        wait_until(lambda: manager.is_idle)
        assert events == [WIFI_STATE_TIMEOUT, WIFI_STATE_CONNECTED], events
        assert wifi.is_connected()
        wifi.callback_connect = None
        print("[sim-check:ok] Wi-Fi stale completion suppressed and callback reentry preserved")

        # A queued worker from a sleeping instance must never wake its radio.
        # Exercise the same deinitializer that ViewManager uses for low power.
        for cycle in range(20):
            wifi.reset()
            assert wifi.connect_async(missing)
            old = wifi._current_task
            if cycle % 2:
                wait_until(lambda: wifi.wlan.status() == network.STAT_NO_AP_FOUND)
            deinit = getattr(wifi, "__deinit", None)
            if deinit is None:  # CPython's name mangling in host-only checks
                deinit = getattr(wifi, "_WiFi__deinit")
            deinit()
            assert wifi.wlan is None and old.should_stop
            assert wifi._current_task is None and not wifi._thread_running
            assert old.function(*old.args) is False
            wait_until(lambda: manager.is_idle)
            wifi = WiFi(context)
            assert wifi.connect(saved)
            assert wifi.is_connected()
        print("[sim-check:ok] Wi-Fi 20 queued/active deinit and new-instance reconnect cycles")

        # Ensure a driver error is terminal, clears bookkeeping, and can retry.
        class FaultWLAN(network.WLAN):
            def connect(self, ssid, password=""):
                raise OSError("injected driver failure")

        wifi.reset()
        wifi.wlan = FaultWLAN(network.STA_IF)
        from picoware.system.wifi import WIFI_STATE_ISSUE
        assert not wifi.connect(saved)
        assert wifi.state == WIFI_STATE_ISSUE
        assert wifi.connection_start_time is None and not wifi._thread_running
        wifi.wlan = network.WLAN(network.STA_IF)
        assert wifi.connect_async(saved)
        wait_until(lambda: manager.is_idle)
        assert wifi.is_connected()
        print("[sim-check:ok] Wi-Fi driver failure then asynchronous recovery")

        # Exercise real raw-thread fallback (no ThreadManager).
        wifi.reset()
        wifi._thread_manager = None
        for cycle in range(10):
            assert wifi.connect_async(missing)
            wait_until(lambda: wifi.wlan.status() == network.STAT_NO_AP_FOUND)
            wifi.disconnect()
            assert wifi.connect_async(saved)
            wait_until(lambda: wifi.state == WIFI_STATE_CONNECTED and not wifi._thread_running)
            assert wifi.is_connected()
            wifi.disconnect()
        wifi._thread_manager = manager
        print("[sim-check:ok] Wi-Fi 10 raw-thread cancel/reconnect cycles")

    finally:
        wifi.reset()
        wait_until(lambda: manager.is_idle)
        network.sim_reset()
