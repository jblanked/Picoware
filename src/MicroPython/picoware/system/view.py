"""View - Base class for managed views."""

import view


class View(view.View):
    """A view managed by the ViewManager.

    Args:
        name (str): The name of the view.
        run (callable): Function called every frame.
        start (callable): Function called when the view is created.
        stop (callable): Function called when the view is destroyed.
        device_id (int, optional): The device this View was created for.

    Attributes:
        name (str): The name of the view.
        run (callable): Function called every frame.
        start (callable): Function called when the view is created.
        stop (callable): Function called when the view is destroyed.
        active (bool): Whether the view is currently active.
    """

    __slots__ = ("name", "_run", "_start", "_stop", "active")

    def __init__(
        self,
        name: str,
        run: callable,
        start: callable,
        stop: callable,
        device_id: int = -1,
    ):
        """Initialize the view with its name and callbacks.

        Args:
            name (str): The name of the view.
            run (callable): Function called every frame.
            start (callable): Function called when the view is created.
            stop (callable): Function called when the view is destroyed.
            device_id (int, optional): The device this View was created for.
        """
        self._run = run
        self._start = start
        self._stop = stop
        super().__init__(name, self.__start, self.__run, self.__stop, device_id)

    def __setattr__(self, name, value):
        """Route attribute assignment through the underlying setters.

        Args:
            name (str): The attribute name being set (``"active"``).
            value (int or float): The new value for the attribute.
        """
        if name == "active":
            self.set_active(value)
        else:
            super().__setattr__(name, value)

    def __alert(self, exception, view_manager) -> None:
        """Display an alert message.

        Args:
            exception (Exception): The exception to display.
            view_manager (ViewManager): The manager to show the alert on.
        """
        import sys
        import io

        buf = io.StringIO()
        sys.print_exception(exception, buf)
        view_manager.alert(buf.getvalue(), False)

    def __start(self, view_manager) -> bool:
        """Start the view and mark it active.

        Args:
            view_manager (ViewManager): The manager that owns this view.

        Returns:
            bool: True if the view started successfully, False otherwise.
        """
        if self._start:
            try:
                if self._start(view_manager):
                    self.active = True
                    return True
            except Exception as e:
                self.__alert(e, view_manager)
                self.active = False
                return False
        return False

    def __stop(self, view_manager):
        """Stop the view and mark it inactive.

        Args:
            view_manager (ViewManager): The manager that owns this view.
        """
        if self._stop:
            try:
                self._stop(view_manager)
            except Exception as e:
                self.__alert(e, view_manager)
        self.active = False

    def __run(self, view_manager):
        """Run the view's per-frame callback.

        Args:
            view_manager (ViewManager): The manager that owns this view.
        """
        if self._run and self.active:
            try:
                self._run(view_manager)
            except Exception as e:
                self.__alert(e, view_manager)
                self.active = False
                view_manager.back()
