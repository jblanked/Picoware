from micropython import const

# states
STATE_VIEWING = const(0)
STATE_TYPING = const(1)
STATE_SENDING = const(2)

# global objects
_textbox = None
_uart = None
_loading = None
state = STATE_TYPING
message = ""
_received = False
_prev_callback = None


def __uart_callback(uart_instance):
    """Callback for UART events.

    Args:
        uart_instance: The UART instance that received data.
    """
    global _received, message
    _data = uart_instance.read()
    message = ""
    if not _data:
        return
    message = "Friend: %s\n" % _data.decode()
    _received = True


def __box_start(view_manager) -> None:
    """Start the textbox for server output.

    Args:
        view_manager: The view manager carrying the draw context.
    """
    from picoware.gui.textbox import TextBox

    global _textbox

    draw = view_manager.draw
    fg = view_manager.foreground_color
    height = draw.size.y
    bg = view_manager.background_color
    size = draw.size

    draw.fill_screen(bg)

    top = int(height * 0.0625)

    msg = "Listening on GPIO%s" % _uart.rx_pin
    display_x = int((size.x - len(msg) * draw.font_size.x) // 2)
    draw._text(
        display_x,
        top,
        msg,
        fg,
    )
    draw.swap()

    if _textbox is None:
        _textbox = TextBox(
            draw,
            top + int(top // 2),
            height - int(top + (top // 2)),
            fg,
            bg,
        )
    else:
        _textbox.refresh()


def __callback(result: str) -> None:
    """Callback for keyboard input.

    Args:
        result (str): The text entered by the user to send.
    """
    global state, _textbox
    _uart.println(result)
    _text = "%sYou: %s\n" % (_textbox.current_text, result)
    _textbox.set_text(_text)
    state = STATE_SENDING


def __loading_run(view_manager, text: str = "Sending...") -> None:
    """Start loading animation.

    Args:
        view_manager: The view manager carrying the draw context.
        text (str): The message shown by the loading animation. Defaults to "Sending...".
    """
    from picoware.gui.loading import Loading

    global _loading

    if not _loading:
        _loading = Loading(view_manager.draw)
        _loading.set_text(text)
    else:
        _loading.animate()


def __set_kb(view_manager, title: str) -> None:
    """Set up the keyboard.

    Args:
        view_manager: The view manager carrying the keyboard.
        title (str): The title shown above the keyboard.
    """
    kb = view_manager.keyboard
    kb.reset()
    kb.response = ""
    kb.callback = __callback
    kb.title = title
    kb.run(force=True)


def start(view_manager) -> bool:
    """Start the app.

    Args:
        view_manager: The view manager for the app.
    """
    from picoware.system.buttons import BUTTON_BACK
    from picoware.system.boards import (
        BOARD_HAS_PICOCALC,
        BOARD_ID,
        BOARD_PICOCALC_ESP32_P4,
    )

    global _textbox, _uart, state, _loading, _received, _prev_callback

    if _textbox is not None:
        del _textbox
        _textbox = None
    if _loading is not None:
        del _loading
        _loading = None

    state = STATE_TYPING
    _received = False

    view_manager.freq(True)  # set to lower frequency
    is_pico_calc = BOARD_HAS_PICOCALC == 1
    d = view_manager.draw
    if is_pico_calc and BOARD_ID != BOARD_PICOCALC_ESP32_P4 and d.mode != 1:
        view_manager.alert(
            "PicoCalc requires Heap mode. Change in: Settings -> LCD Mode -> Heap\nNote: This is really only possible on the Pico2/Pico2w/Pimoroni2w but may work on the Pico."
        )
        return False
    _uart = view_manager.uart
    _prev_callback = _uart.callback
    _uart.set_callback(__uart_callback)

    # first show info screen about connection
    fg = view_manager.foreground_color
    sixteen = d.font_size.y + 1
    d.erase()
    d._text(0, 0, "To connect to the device, use the following settings:", fg)
    d._text(0, sixteen, "Baudrate: 115200", fg)
    if not is_pico_calc:
        d._text(0, sixteen * 2, "TX Pin: GP%s" % (_uart.tx_pin if _uart else "N/A"), fg)
        d._text(0, sixteen * 3, "RX Pin: GP%s" % (_uart.rx_pin if _uart else "N/A"), fg)
    elif BOARD_ID == BOARD_PICOCALC_ESP32_P4:
        d._text(0, sixteen * 2, "TX Pin: GPIO29", fg)
        d._text(0, sixteen * 3, "RX Pin: GPIO28", fg)
    else:
        d._text(0, sixteen * 2, "TX Pin: GP4", fg)
        d._text(0, sixteen * 3, "RX Pin: GP5", fg)
    d._text(0, sixteen * 4, "Press the any button to continue...", fg)
    d.swap()
    inp = view_manager.input_manager
    view_manager.reset_input()
    while True:
        but = inp.button
        if but == BUTTON_BACK:
            view_manager.back()
            return False
        if but != -1:
            inp.reset()
            break

    __box_start(view_manager)
    __set_kb(view_manager, "Start the conversation")

    return True


def run(view_manager) -> None:
    """Run the app.

    Args:
        view_manager: The view manager for the app.
    """
    from picoware.system.buttons import BUTTON_BACK, BUTTON_CENTER

    button = view_manager.button

    global state, _loading

    if button == BUTTON_BACK:
        view_manager.back()
        return
    if button == BUTTON_CENTER and state == STATE_VIEWING:
        view_manager.reset_input()
        __set_kb(view_manager, "Send a message")
        state = STATE_TYPING

    if state == STATE_TYPING:
        kb = view_manager.keyboard
        if not kb.run():
            view_manager.back()
            return
    elif state == STATE_SENDING:
        if not _uart.is_sending:
            state = STATE_VIEWING
            kb = view_manager.keyboard
            kb.reset()
            del _loading
            _loading = None
            __box_start(view_manager)
        else:
            __loading_run(view_manager)
    elif state == STATE_VIEWING:
        global _received, message
        if _received:
            _text = "%s%s\n" % (_textbox.current_text, message)
            _textbox.set_text(_text)
            _textbox.refresh()
            _received = False
            message = ""


def stop(view_manager) -> None:
    """Stop the app.

    Args:
        view_manager: The view manager for the app.
    """
    from picoware.system.boards import BOARD_FLIPPER_ZERO
    from gc import collect

    global _textbox, _uart, _loading, state, message, _received, _prev_callback

    if _textbox is not None:
        del _textbox
        _textbox = None
    if _loading is not None:
        del _loading
        _loading = None
    if _uart is not None:
        _uart.set_callback(_prev_callback)
        _prev_callback = None
    if view_manager.board_id != BOARD_FLIPPER_ZERO:
        _uart = None  # close our reference
    state = STATE_TYPING
    message = ""
    _received = False

    view_manager.keyboard.reset()

    view_manager.freq()  # set back to higher frequency

    # cleanup
    collect()
