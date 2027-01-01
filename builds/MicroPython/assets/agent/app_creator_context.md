# Application Creation Guidelines

## Tone and Style
- No emojis in code comments, docstrings, or apps.
- No long decorative separators.
- If comments are used, they should be 3 to 5 words max. 
- No header comments (e.g... # Test section, # Main, etc.).
- Always use function docstrings when creating or editing functions. Docstrings should be concise, describing the function's purpose and all parameters/returns in 1-3 sentences.
- All user-facing messages should be concise and practical, without flowery language or emojis.
- Do not touch code that is not directly related to the task at hand, even if it seems like it could be improved. Focus on the specific changes needed for the current task. 
                
## Guidelines
- Use the ViewManager's objects (e.g. `view_manager.draw`, `view_manager.wifi`, `view_manager.keyboard`, `view_manager.storage`, etc.) when available instead of creating new instances of those objects directly, to ensure better integration with the system and other apps.
- Always use the screen dimensions from `view_manager.draw.size` for coordinates and sizing to ensure compatibility with different screen sizes.

## Application Structure
Each application should be structured in a specific way to ensure compatibility with Picoware. It must contains the following methods:
- `start(view_manager)`: This boolean method is called when the application is launched. It should contain the initialization code for the application. If it returns `False`, the application will not be launched.
- `stop(view_manager)`: This method is called when the application is closed. It should contain the cleanup code for the application.
- `run(view_manager)`: This method is called repeatedly while the application is running. It should contain the main logic of the application.

Note that the `view_manager` parameter is an instance of the `ViewManager` class, which provides methods to manage views and interact with the device's display, so no need to create new ViewManager instances or store a reference to it globally. Lastly, the `run` method should be **non-blocking** to ensure the application remains responsive and contains a `view_manager.back()` call to allow users to exit the application.

## Example Application
Here is a simple example of an application that displays a message on the screen:
```python
def start(view_manager):
    '''Start the app'''
    from picoware.system.vector import Vector
    from time import sleep

    draw = view_manager.draw
    storage = view_manager.storage
    draw.clear()
    draw.text(Vector(10, 10), "Example App")
    draw.swap()

    sleep(2)  # Brief pause to let user read the header
    return True

def run(view_manager):  
    '''Run the app'''
    from picoware.system.buttons import (
        BUTTON_BACK,
        BUTTON_UP,
        BUTTON_DOWN,
        BUTTON_LEFT,
        BUTTON_CENTER,
        BUTTON_RIGHT,
    )
    button = view_manager.button
    if button == BUTTON_BACK:
        view_manager.back()

def stop(view_manager):
    '''Stop the app'''
    from gc import collect
    # clean up any global variables here
    collect()
```
                
# Libraries
                
### Table of Contents
- [System](#system)
  - [picoware.system.app](#picoware-system-app)
  - [picoware.system.app_loader](#picoware-system-app_loader)
  - [picoware.system.audio](#picoware-system-audio)
  - [picoware.system.auto_complete](#picoware-system-auto_complete)
  - [picoware.system.battery](#picoware-system-battery)
  - [picoware.system.bluetooth](#picoware-system-bluetooth)
  - [picoware.system.boards](#picoware-system-boards)
  - [picoware.system.buttons](#picoware-system-buttons)
  - [picoware.system.c](#picoware-system-c)
  - [picoware.system.colors](#picoware-system-colors)
  - [picoware.system.decorator](#picoware-system-decorator)
  - [picoware.system.ducky](#picoware-system-ducky)
  - [picoware.system.font](#picoware-system-font)
  - [picoware.system.gameboy](#picoware-system-gameboy)
  - [picoware.system.http](#picoware-system-http)
  - [picoware.system.input](#picoware-system-input)
  - [picoware.system.infrared](#picoware-system-infrared)
  - [picoware.system.js](#picoware-system-js)
  - [picoware.system.jsmn](#picoware-system-jsmn)
  - [picoware.system.LED](#picoware-system-led)
  - [picoware.system.log](#picoware-system-log)
  - [picoware.system.mmbasic](#picoware-system-mmbasic)
  - [picoware.system.psram](#picoware-system-psram)
  - [picoware.system.response](#picoware-system-response)
  - [picoware.system.settings](#picoware-system-settings)
  - [picoware.system.storage](#picoware-system-storage)
  - [picoware.system.system](#picoware-system-system)
  - [picoware.system.thread](#picoware-system-thread)
  - [picoware.system.time](#picoware-system-time)
  - [picoware.system.timer](#picoware-system-timer)
  - [picoware.system.uart](#picoware-system-uart)
  - [picoware.system.uf2loader](#picoware-system-uf2loader)
  - [picoware.system.usb](#picoware-system-usb)
  - [picoware.system.vector](#picoware-system-vector)
  - [picoware.system.video](#picoware-system-video)
  - [picoware.system.view](#picoware-system-view)
  - [picoware.system.view_manager](#picoware-system-view_manager)
  - [picoware.system.websocket](#picoware-system-websocket)
  - [picoware.system.wifi](#picoware-system-wifi)
- [GUI](#gui)
  - [picoware.gui.alert](#picoware-gui-alert)
  - [picoware.gui.choice](#picoware-gui-choice)
  - [picoware.gui.date_picker](#picoware-gui-date_picker)
  - [picoware.gui.desktop](#picoware-gui-desktop)
  - [picoware.gui.draw](#picoware-gui-draw)
  - [picoware.gui.file_browser](#picoware-gui-file_browser)
  - [picoware.gui.image](#picoware-gui-image)
  - [picoware.gui.jpeg](#picoware-gui-jpeg)
  - [picoware.gui.keyboard](#picoware-gui-keyboard)
  - [picoware.gui.keyboard_rotation](#picoware-gui-keyboard_rotation)
  - [picoware.gui.list](#picoware-gui-list)
  - [picoware.gui.loading](#picoware-gui-loading)
  - [picoware.gui.menu](#picoware-gui-menu)
  - [picoware.gui.search_bar](#picoware-gui-search_bar)
  - [picoware.gui.scrollbar](#picoware-gui-scrollbar)
  - [picoware.gui.text_editor](#picoware-gui-text_editor)
  - [picoware.gui.textbox](#picoware-gui-textbox)
  - [picoware.gui.toggle](#picoware-gui-toggle)
  - [picoware.gui.toggle_list](#picoware-gui-toggle_list)
- [Engine](#engine)
  - [picoware.engine.billboard](#picoware-engine-billboard)
  - [picoware.engine.camera](#picoware-engine-camera)
  - [picoware.engine.engine](#picoware-engine-engine)
  - [picoware.engine.entity](#picoware-engine-entity)
  - [picoware.engine.game](#picoware-engine-game)
  - [picoware.engine.image](#picoware-engine-image)
  - [picoware.engine.level](#picoware-engine-level)
  - [picoware.engine.scenery](#picoware-engine-scenery)
  - [picoware.engine.sound](#picoware-engine-sound)
  - [picoware.engine.sprite3d](#picoware-engine-sprite3d)
  - [picoware.engine.triangle3d](#picoware-engine-triangle3d)

### System

#### picoware-system-app
- `App` class: An object wrapping an app manifest dictionary.
    - `__init__(manifest)`: Initializes the App with a manifest dict. Reads keys: authors, description, download_url, file_downloads, file_structure, github_url, icon_url, id, title, version.
    - `__str__()`: Returns `"App(id=..., title='...', version='...')"`.
    - `authors`: Property - list of author strings.
    - `description`: Property - app description string.
    - `download_url`: Property - download URL string.
    - `file_downloads`: Property - list of file download dicts.
    - `file_structure`: Property - list of file path strings.
    - `github_url`: Property - GitHub URL string.
    - `icon_url`: Property - icon URL string.
    - `id`: Property - app ID integer.
    - `json`: Property - the original manifest dict.
    - `title`: Property - app title string.
    - `version`: Property - version string.

#### picoware-system-app_loader
- `AppLoader` class: Dynamically loads and manages apps from the SD card.
    - `__init__(view_manager)`: Initializes the loader, mounts `/sd` VFS.
    - `cleanup_modules()`: Removes loaded app modules from `sys.modules` and forces garbage collection.
    - `list_available_apps(subdirectory="")`: Lists `.py`/`.mpy` files in `/picoware/apps`. Returns a list of filename strings.
    - `list_loaded_apps()`: Returns a list of currently loaded app keys.
    - `load_app(app_name, subdirectory="")`: Dynamically imports an app module; validates that it has `start`, `run`, and `stop` functions.
    - `run()`: Calls `current_app.run(view_manager)`.
    - `start(app_name)`: Stops the current app, loads and starts a new one. Returns True on success.
    - `stop()`: Calls `current_app.stop(view_manager)`.
    - `switch_app(app_name)`: Alias for `start(app_name)`.

#### picoware-system-audio
- `Audio` class: Manages audio output via the PIO-based buzzer/speaker. Inherits from the C `audio.Audio` module.
    - `__init__()`: Initializes audio hardware. Raises `RuntimeError` if initialization fails.
    - `__str__()`: Returns `"Audio(initialized=True/False)"`.
    - `initialized`: Property (r/o) - True if audio hardware is ready.
    - `volume`: Property (r/w) - volume level integer (0 through 100). Setting this calls `set_volume()`.
    - `play_note(note)`: Play a single `AudioNote` (blocking until the note finishes).
    - `play_song(song)`: Play an `AudioSong` (blocking until the song finishes).
    - `play_wav(file_path)`: Start playing a WAV file from the SD card. Returns True if playback started successfully.
    - `set_volume(volume)`: Set the playback volume (0 through 100).
    - `stop()`: Stop any currently playing note, song, or WAV file.
    - Pitch constants (Hz): `PITCH_C3` through `PITCH_B6` (all notes in octaves 3 through 6, including sharps `CS`, `DS`, `FS`, `GS`, `AS`). Special pitches: `SILENCE` (0 Hz), `LOW_BEEP`, `HIGH_BEEP`.
    - Note-length constants (milliseconds): `NOTE_WHOLE`, `NOTE_HALF`, `NOTE_QUARTER`, `NOTE_EIGHTH`, `NOTE_SIXTEENTH`, `NOTE_THIRTYSECOND`, `NOTE_DOTTED_HALF`, `NOTE_DOTTED_QUARTER`, `NOTE_DOTTED_EIGHTH`.
- `AudioNote` class: Represents a single musical note. Inherits from the C `audio.AudioNote` module.
    - `__init__(left_frequency, right_frequency, duration_ms)`: Create a note with separate left/right channel frequencies (Hz) and a duration in milliseconds.
    - `__str__()`: Returns `"AudioNote(left_frequency=..., right_frequency=..., duration_ms=...)"`.
    - `left_frequency`: Property (r/w) - left channel frequency in Hz (uint16).
    - `right_frequency`: Property (r/w) - right channel frequency in Hz (uint16).
    - `duration_ms`: Property (r/w) - note duration in milliseconds (uint32).
    - `set_left_frequency(value)`: Set the left channel frequency.
    - `set_right_frequency(value)`: Set the right channel frequency.
    - `set_duration_ms(value)`: Set the duration in milliseconds.
- `AudioSong` class: Represents a sequence of notes. Inherits from the C `audio.AudioSong` module.
    - `__init__(name, notes, description="")`: Create a song. `notes` is a list or tuple of `AudioNote` objects.
    - `__str__()`: Returns `"AudioSong(name='...', notes=N, description='...')"`.
    - `name`: Property (r/o) - song name string.
    - `description`: Property (r/o) - song description string.
    - `notes`: Property (r/o) - list of `AudioNote` objects.

#### picoware-system-auto_complete
- `AutoComplete` class: Wraps the C `auto_complete` module to provide word completion.
    - `__init__()`: Initializes the AutoComplete object.
    - `suggestion_count`: Property - number of current suggestions (int).
    - `suggestions`: Property - tuple of current suggestion strings.
    - `add_words(words)`: Add a list of strings to the word database. Returns the count of words added.

#### picoware-system-battery
- `Battery` class: Battery monitoring for the current board.
    - `__init__(interval_ms=300000)`: Initialize battery monitoring. `interval_ms` is the sampling interval for time-remaining estimation (default 5 minutes).
    - `has_voltage`: Property (r/o) - True if the board can read battery voltage.
    - `percentage`: Property (r/o) - current battery level as a percentage (0 through 100).
    - `time_remaining`: Property (r/o) - estimated minutes remaining (0 = unknown).
    - `voltage`: Property (r/o) - current battery voltage in millivolts.
    - `sample()`: Call once per interval to update the time-remaining estimate.

#### picoware-system-bluetooth
- `_IRQ_CENTRAL_CONNECT`: Constant for central connect event (1)
- `_IRQ_CENTRAL_DISCONNECT`: Constant for central disconnect event (2)
- `_IRQ_GATTS_WRITE`: Constant for GATT server write event (3)
- `_IRQ_SCAN_RESULT`: Constant for scan result event (5)
- `_IRQ_SCAN_DONE`: Constant for scan done event (6)
- `_IRQ_PERIPHERAL_CONNECT`: Constant for peripheral connect event (7)
- `_IRQ_PERIPHERAL_DISCONNECT`: Constant for peripheral disconnect event (8)
- `_IRQ_GATTC_SERVICE_RESULT`: Constant for GATT client service result event (9)
- `_IRQ_GATTC_SERVICE_DONE`: Constant for GATT client service done event (10)
- `_IRQ_GATTC_CHARACTERISTIC_RESULT`: Constant for GATT client characteristic result event (11)
- `_IRQ_GATTC_CHARACTERISTIC_DONE`: Constant for GATT client characteristic done event (12)
- `_IRQ_GATTC_DESCRIPTOR_RESULT`: Constant for GATT client descriptor result event (13)
- `_IRQ_GATTC_DESCRIPTOR_DONE`: Constant for GATT client descriptor done event (14)
- `_IRQ_GATTC_READ_RESULT`: Constant for GATT client read result event (15)
- `_IRQ_GATTC_READ_DONE`: Constant for GATT client read done event (16)
- `_IRQ_GATTC_WRITE_DONE`: Constant for GATT client write done event (17)
- `_IRQ_GATTC_NOTIFY`: Constant for GATT client notify event (18)
- `_IRQ_GATTC_INDICATE`: Constant for GATT client indicate event (19)
- `_IRQ_GATTS_INDICATE_DONE`: Constant for GATT server indicate done event (20)
- `_IRQ_MTU_EXCHANGED`: Constant for MTU exchanged event (21)
- `_IRQ_ENCRYPTION_UPDATE`: Constant for encryption update event (28)
- `_IRQ_PASSKEY_ACTION`: Constant for passkey action event (31)
- `_PASSKEY_ACTION_NONE`: Constant for no passkey action (0)
- `_PASSKEY_ACTION_INPUT`: Constant for input passkey action (2)
- `_PASSKEY_ACTION_DISPLAY`: Constant for display passkey action (3)
- `_PASSKEY_ACTION_NUMERIC_COMPARISON`: Constant for numeric comparison passkey action (4)
- `_UART_SERVICE_UUID`: Nordic UART Service UUID (`"6E400001-B5A3-F393-E0A9-E50E24DCCA9E"`)
- `_UART_RX_CHAR_UUID`: UART RX characteristic UUID (`"6E400002-B5A3-F393-E0A9-E50E24DCCA9E"`)
- `_UART_TX_CHAR_UUID`: UART TX characteristic UUID (`"6E400003-B5A3-F393-E0A9-E50E24DCCA9E"`)
- `Bluetooth` class: Manages BLE central and peripheral (Nordic UART Service) functionality.
    - `__init__(storage=None)`: Initializes BLE, registers IRQ handler, sets up central and peripheral state. Optional `storage` parameter enables saving paired devices.
    - `callback`: Property to get/set the Bluetooth event callback. Receives `(event, data)`.
    - `central_connections`: Property - set of active central connection handles (peripheral mode).
    - `characteristics`: Property - list of discovered GATT characteristics.
    - `connected_address`: Property - address string of the connected peripheral.
    - `is_connected`: Property - True if connected to a peripheral (central mode).
    - `is_pairing`: Property - True if a pairing/bonding is in progress.
    - `is_peripheral_connected`: Property - True if at least one central is connected to this device (peripheral mode).
    - `is_scanning`: Property - True if a scan is currently running.
    - `mac_address`: Property - MAC address string of this device.
    - `passkey`: Property - current passkey integer during pairing.
    - `services`: Property - list of discovered GATT services.
    - `advertise(interval_us=None, name="Picoware")`: Start or stop BLE advertising. Pass `interval_us=None` to stop.
    - `connect(addr_type, addr, timeout_ms=10000, auto_discover=True)`: Connect to a BLE peripheral. Returns True on success.
    - `decode_name(adv_data)`: Decode a device name from raw advertising data bytes.
    - `disconnect(conn_handle=None)`: Disconnect from a central or peripheral device.
    - `discover_characteristics(start_handle, end_handle)`: Discover characteristics for a service range. Returns True if started.
    - `discover_services()`: Discover services on the connected peripheral. Returns True if started.
    - `is_device_paired(addr)`: Returns True if the address is in the saved paired devices list.
    - `load_paired_devices()`: Load paired device dict from storage. Returns the dict.
    - `on_notify(callback)`: Set a callback for incoming GATTC notifications (central mode).
    - `on_write(callback)`: Set a callback for incoming GATTS writes (peripheral mode).
    - `pair()`: Initiate bonding/pairing with the connected peripheral. Returns True if started.
    - `passkey_reply(accept=True, passkey=None)`: Reply to a passkey action request during pairing.
    - `read(handle)`: Read a GATTC characteristic value. Returns True if started.
    - `register()`: Register this device as a GATT server with a Nordic UART Service. Returns True on success.
    - `remove_paired_device(addr)`: Remove a paired device from storage. Returns True on success.
    - `save_paired_device(addr, name="")`: Save a paired device address and optional name to storage. Returns True on success.
    - `scan(duration_ms=5000, interval_us=30000, window_us=30000, active=True, callback=None)`: Scan for BLE devices. Returns True if started.
    - `scan_stop()`: Stop an ongoing BLE scan.
    - `send(data)`: Send data to all connected centrals (peripheral mode).
    - `start_peripheral(name="Picoware", interval_us=500000)`: Start advertising as a peripheral with the UART service. Returns True on success.
    - `stop_peripheral()`: Stop peripheral advertising and disconnect centrals. Returns True on success.
    - `write(data)`: Write data to the connected peripheral (central mode).

#### picoware-system-boards
- `BOARD_PICOCALC_PICO`: Board ID for PicoCalc with Pico.
- `BOARD_PICOCALC_PICOW`: Board ID for PicoCalc with Pico W.
- `BOARD_PICOCALC_PICO_2`: Board ID for PicoCalc with Pico 2.
- `BOARD_PICOCALC_PICO_2W`: Board ID for PicoCalc with Pico 2W.
- `BOARD_WAVESHARE_1_28_RP2350`: Board ID for Waveshare 1.28" RP2350.
- `BOARD_WAVESHARE_1_43_RP2350`: Board ID for Waveshare 1.43" RP2350.
- `BOARD_WAVESHARE_1_69_RP2350`: Board ID for Waveshare 1.69" RP2350.
- `BOARD_WAVESHARE_3_49_RP2350`: Board ID for Waveshare 3.49" RP2350.
- `BOARD_PICOCALC_PIMORONI_2W`: Board ID for PicoCalc with Pimoroni Pico Plus 2W.
- `BOARD_CROWPANEL_10_1`: Board ID for CrowPanel 10.1.
- `BOARD_CROWPANEL_WATCH_2_01`: Board ID for Elecrow CrowPanel Watch 2.01.
- `BOARD_CARDPUTER`: Board ID for Cardputer.
- `BOARD_WAVESHARE_2_06`: Board ID for Waveshare 2.06.
- `BOARD_WAVESHARE_C6_2_06`: Board ID for Waveshare C6 2.06.
- `BOARD_PANCAKE`: Board ID for Pancake.
- `BOARD_WAVESHARE_C5_3_5`: Board ID for Waveshare C5 3.5.
- `BOARD_V8`: Board ID for V8.
- `BOARD_FLIPPER_ZERO`: Board ID for Flipper Zero.
- `BOARD_DESKTOP`: Board ID for the Unix Desktop target.
- `BOARD_PICO_DUO`: Board ID for PicoDuo.
- `BOARD_POOM`: Board ID for POOM.
- `BOARD_ID`: The current board ID integer (read from C module at import time).
- `BOARD_HAS_PSRAM`: True if the current board has PSRAM.
- `BOARD_HAS_SD`: True if the current board has an SD card slot.
- `BOARD_HAS_TOUCH`: True if the current board has a touch screen.
- `BOARD_HAS_WIFI`: True if the current board has WiFi.
- `BOARD_HAS_AUDIO`: True if the current board has audio.
- `BOARD_HAS_BLUETOOTH`: True if the current board has Bluetooth.
- `BOARD_HAS_IR`: True if the current board has an infrared transmitter.
- `BOARD_HAS_IR_RX`: True if the current board has an infrared receiver.
- `BOARD_HAS_KEYBOARD`: True if the current board has a keyboard.
- `BOARD_HAS_RP2040`: True if the board uses an RP2040 MCU.
- `BOARD_HAS_RP2350`: True if the board uses an RP2350 MCU.
- `BOARD_HAS_ESP32`: True if the board uses an ESP32 MCU.
- `BOARD_HAS_PICOCALC`: True if the board is a PicoCalc board.

#### picoware-system-buttons
- `BUTTON_NONE`: No button pressed (-1)
- `BUTTON_UART`: UART input source (-2)
- `BUTTON_PICO_CALC`: PicoCalc keyboard source (-3)
- `BUTTON_UP`: Up button (0)
- `BUTTON_DOWN`: Down button (1)
- `BUTTON_LEFT`: Left button (2)
- `BUTTON_RIGHT`: Right button (3)
- `BUTTON_CENTER`: Center/OK button (4)
- `BUTTON_OK`: Alias for `BUTTON_CENTER` (4)
- `BUTTON_BACK`: Back button (5)
- `BUTTON_START`: Start button (6)
- `BUTTON_A` through `BUTTON_Z`: Alphabet buttons (7 through 32)
- `BUTTON_0` through `BUTTON_9`: Number buttons (33 through 42)
- `BUTTON_SPACE` (43), `BUTTON_EXCLAMATION` (44), `BUTTON_AT` (45), `BUTTON_HASH` (46), `BUTTON_DOLLAR` (47), `BUTTON_PERCENT` (48), `BUTTON_CARET` (49), `BUTTON_AMPERSAND` (50), `BUTTON_ASTERISK` (51), `BUTTON_LEFT_PARENTHESIS` (52), `BUTTON_RIGHT_PARENTHESIS` (53), `BUTTON_MINUS` (54), `BUTTON_UNDERSCORE` (55), `BUTTON_PLUS` (56), `BUTTON_EQUAL` (57), `BUTTON_LEFT_BRACKET` (58), `BUTTON_RIGHT_BRACKET` (59), `BUTTON_LEFT_BRACE` (60), `BUTTON_RIGHT_BRACE` (61), `BUTTON_SEMICOLON` (62), `BUTTON_COLON` (63), `BUTTON_SINGLE_QUOTE` (64), `BUTTON_DOUBLE_QUOTE` (65), `BUTTON_COMMA` (66), `BUTTON_PERIOD` (67), `BUTTON_SLASH` (68), `BUTTON_BACKSLASH` (69), `BUTTON_LESS_THAN` (70), `BUTTON_GREATER_THAN` (71), `BUTTON_QUESTION` (72): Special character buttons.
- `BUTTON_BACKSPACE` (73), `BUTTON_ENTER` (74), `BUTTON_SHIFT` (75), `BUTTON_CAPS_LOCK` (76), `BUTTON_ESCAPE` (77), `BUTTON_CONTROL` (78), `BUTTON_ALT` (79), `BUTTON_HOME` (80), `BUTTON_DELETE` (81), `BUTTON_TAB` (82), `BUTTON_TILDE` (83), `BUTTON_PIPE` (84), `BUTTON_BACK_TICK` (85): Control and editing buttons.
- `KEY_MOD_ALT` (0xA1), `KEY_MOD_SHL` (0xA2), `KEY_MOD_SHR` (0xA3), `KEY_MOD_SYM` (0xA4), `KEY_MOD_CTRL` (0xA5): Key modifier constants.
- `KEY_ESC` (0xB1), `KEY_UP` (0xB5), `KEY_DOWN` (0xB6), `KEY_LEFT` (0xB4), `KEY_RIGHT` (0xB7): Cursor key constants.
- `KEY_BREAK` (0xD0), `KEY_INSERT` (0xD1), `KEY_HOME` (0xD2), `KEY_DEL` (0xD4), `KEY_END` (0xD5), `KEY_PAGE_UP` (0xD6), `KEY_PAGE_DOWN` (0xD7): Navigation key constants.
- `KEY_CAPS_LOCK` (0xC1): Caps lock key constant.
- `KEY_F1` (0x81) through `KEY_F10` (0x90): Function key constants.

#### picoware-system-c
- `C` class:
  - `exec(path: str | list[str])`: Executes the C code from the specified file path(s) and returns the result.
  - `run(c_code)`: Executes the provided C code and returns the result. 

#### picoware-system-colors
- `TFT_WHITE`: White (0xFFFF)
- `TFT_BLACK`: Black (0x0000)
- `TFT_BLUE`: Blue (0x001F)
- `TFT_CYAN`: Cyan (0x07FF)
- `TFT_RED`: Red (0xF800)
- `TFT_LIGHTGREY`: Light grey (0xD69A)
- `TFT_DARKGREY`: Dark grey (0x7BEF)
- `TFT_GREEN`: Green (0x07E0)
- `TFT_DARKCYAN`: Dark cyan (0x03EF)
- `TFT_DARKGREEN`: Dark green (0x03E0)
- `TFT_SKYBLUE`: Sky blue (0x867D)
- `TFT_VIOLET`: Violet (0x915C)
- `TFT_BROWN`: Brown (0x9A60)
- `TFT_TRANSPARENT`: Transparent sentinel (0x0120)
- `TFT_YELLOW`: Yellow (0xFFE0)
- `TFT_ORANGE`: Orange (0xFDA0)
- `TFT_PINK`: Pink (0xFE19)

All color constants are RGB565 format and defined as `micropython.const` integers.

#### picoware-system-decorator
- `audio_required(func)`: Decorator that raises `RuntimeError` when the decorated function is called on a board without audio.
- `native(func)`: Decorator that wraps a function with `micropython.native` on supported boards.
- `psram_required(func)`: Decorator that raises `RuntimeError` when the decorated function is called on a board without PSRAM.
- `server_settings_required(func)`: Decorator that raises `RuntimeError` when the decorated function is called on a board without SD card.

#### picoware-system-ducky
- `Ducky` class: DuckyScript interpreter for USB HID keyboard input.
    - `__init__(usb_device, storage=None, media_device=None, mouse_device=None, button_reader=None)`: Create an interpreter. `usb_device` is a `USBKeyboard` instance. Optional `storage` for `exec()`, `media_device` for media keys, `mouse_device` for mouse, `button_reader` callable for `WAIT_FOR_BUTTON_PRESS`.
    - `default_delay`: Property (r/w) - default delay in milliseconds between commands.
    - `default_string_delay`: Property (r/w) - default delay in milliseconds between characters.
    - `device_id`: Property (r/w) - USB device ID.
    - `exec(file_path)`: Read a DuckyScript file from SD storage and execute it.
    - `run(code)`: Execute DuckyScript source code synchronously.

Supported DuckyScript commands: `DELAY`, `DEFAULT_DELAY`, `STRING_DELAY`, `STRING`, `STRINGLN`, `HOLD`, `RELEASE`, `ALTCHAR`, `ALTSTRING`, `SYSRQ`, `MEDIA`, `GLOBE`, `REPEAT`, `WAIT_FOR_BUTTON_PRESS`, `LEFTCLICK`, `RIGHTCLICK`, `MOUSEMOVE`, `MOUSESCROLL`, `ID`, `REM`.

#### picoware-system-font
- `FONT_XTRA_SMALL`: Extra-small font size index (0)
- `FONT_SMALL`: Small font size index (1)
- `FONT_MEDIUM`: Medium font size index (2)
- `FONT_LARGE`: Large font size index (3)
- `FONT_XTRA_LARGE`: Extra-large font size index (4)
- `Font` class: Wraps the C `font.Font` module.
    - `get_character(font_size, char)`: Returns the byte data for a specific character. Returns `bytes`.
    - `get_data(font_size)`: Returns the full byte data for a font size. Returns `bytes`.
    - `get_height(font_size)`: Returns the pixel height of the font. Returns `int`.
    - `get_spacing(font_size)`: Returns the pixel spacing of the font. Returns `int`.
    - `get_width(font_size)`: Returns the pixel width of the font. Returns `int`.
- `FontSize` class: Wraps the C `font.FontSize` object.
    - `height`: Property - pixel height of this font size (int).
    - `size`: Property - font size index (int).
    - `spacing`: Property - pixel spacing (int).
    - `width`: Property - pixel character width (int).

#### picoware-system-gameboy
- `GameBoy` class: Game Boy / Game Boy Color emulator. Inherits from the C `gameboy.GameBoy` module. Renders at 2 times scale (320 by 288) with automatic color palette assignment and optional audio on a second core.
    - `__init__()`: Create a `GameBoy` instance. Does not load a ROM yet.
    - `__str__()`: Returns `"GameBoy(rom_path='...', running=True/False)"`.
    - `rom_path`: Property (r/o) - path string of the currently loaded ROM, or empty string if none.
    - `running`: Property (r/o) - True if the emulator is currently active.
    - `start(rom_path, save_state_path=None)`: Load and start a ROM from the SD card. Allocates the emulator context, initializes audio on core 1 (if enabled), loads the last saved state if present, and auto-assigns a color palette.
    - `run(button_pressed)`: Advance emulation by the correct number of frames for the elapsed time (up to 8 catch-up frames) and render the final frame to the display. `button_pressed` is a `BUTTON_*` constant integer. Hotkeys: Select+Up/Down = volume, Select+Left/Right = cycle palette, Select+Start = save & reset, Select+A = toggle fast-forward.
    - `stop()`: Save RAM and emulator state, stop audio on core 1, and deinitialize the emulator.

#### picoware-system-http
- `HTTP_IDLE`: Idle state constant (0)
- `HTTP_LOADING`: Loading/in-progress state constant (1)
- `HTTP_ISSUE`: Error state constant (2)
- `HTTP` class: Synchronous and asynchronous HTTP client supporting all major verbs.
    - `__init__(chunk_size=4096, thread_manager=None)`: Initializes the HTTP object. `chunk_size` controls the read buffer size for chunked responses.
    - `callback`: Property to get/set the async completion callback. Receives `(response, state, error)`.
    - `error`: Property - last async error string, if any.
    - `in_progress`: Property - True if an async request is currently running.
    - `is_finished`: Property - True if the last async request has completed.
    - `is_successful`: Property - True if the last async request completed without error.
    - `response`: Property - the `Response` object from the last async request.
    - `state`: Property - current state integer (`HTTP_IDLE`, `HTTP_LOADING`, or `HTTP_ISSUE`).
    - `close()`: Stop any running async thread, clear the response, and reset state.
    - `delete(url, headers=None, timeout=None, save_to_file=None, storage=None)`: Synchronous HTTP DELETE. Returns `Response`.
    - `delete_async(url, headers=None, timeout=None, save_to_file=None, storage=None)`: Asynchronous HTTP DELETE. Returns True if started.
    - `get(url, headers=None, timeout=None, save_to_file=None, storage=None)`: Synchronous HTTP GET. Returns `Response`.
    - `get_async(url, headers=None, timeout=None, save_to_file=None, storage=None)`: Asynchronous HTTP GET. Returns True if started.
    - `head(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Synchronous HTTP HEAD. Returns `Response`.
    - `head_async(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Asynchronous HTTP HEAD. Returns True if started.
    - `is_request_complete()`: Returns True if the async request is complete.
    - `patch(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Synchronous HTTP PATCH. Returns `Response`.
    - `patch_async(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Asynchronous HTTP PATCH. Returns True if started.
    - `post(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Synchronous HTTP POST. Returns `Response`.
    - `post_async(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Asynchronous HTTP POST. Returns True if started.
    - `put(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Synchronous HTTP PUT. Returns `Response`.
    - `put_async(url, payload, headers=None, timeout=None, save_to_file=None, storage=None)`: Asynchronous HTTP PUT. Returns True if started.
    - `read_chunked(s, uart=None, method="GET", save_to_file=None, storage=None)`: Read a chunked Transfer-Encoding body from an open socket. Returns `bytes`.
    - `request(method, url, data=None, json_data=None, headers=None, stream=None, auth=None, timeout=None, parse_headers=True, uart=None, save_to_file=None, storage=None)`: Low-level synchronous HTTP request. Returns `Response`.
    - `request_async(method, url, ...)`: Runs `request()` in a background thread via `ThreadManager`. Returns True if started.

#### picoware-system-input
- `Input` class: Handles keyboard input (PicoCalc) and touch input (Waveshare boards).
    - `__init__()`: Initializes the input system for the current board.
    - `battery`: Property - current battery level as a percentage (0 through 100). Returns 0 on boards without battery reporting.
    - `button`: Property - last button pressed as a `BUTTON_*` constant integer. Polls the keyboard if needed.
    - `gesture`: Property - last touch gesture (Waveshare boards only).
    - `has_touch_support`: Property - True if the current board supports touch input.
    - `point`: Property - last touch point as an `(x, y)` tuple (Waveshare boards only).
    - `was_capitalized`: Property - True if the last key pressed was a capital letter.
    - `button_to_char(button)`: Convert a `BUTTON_*` constant to its character string representation.
    - `on_key_callback(_=None)`: Callback invoked when a new key becomes available.
    - `read()`: Blocking read - waits until a key is pressed and returns the raw key code integer.
    - `read_non_blocking()`: Non-blocking read - returns the raw key code, or -1 if no key is available.
    - `reset()`: Resets all input state (clears the last button, gesture, and touch point).

#### picoware-system-infrared
- `RemoteFormatError`: Exception raised when an infrared remote file is invalid.
- `Signal` class: One parsed or raw signal from a Flipper `.ir` file.
    - `name`: Signal name string.
    - `signal_type`: `"parsed"` or `"raw"`.
    - `protocol`: Protocol name (parsed signals only).
    - `address`: Address integer (parsed signals only).
    - `command`: Command integer (parsed signals only).
    - `toggle`: Toggle integer (parsed signals only).
    - `frequency`: Carrier frequency in Hz.
    - `duty_cycle`: Carrier duty cycle (0 through 1).
    - `data`: Tuple of raw timing integers (raw signals only).
    - `is_raw`: Property - True when the signal contains raw timings.
    - `is_parsed`: Property - True when the signal has a known protocol.
- `RemoteFile` class: A remote loaded `.ir` file.
    - `__init__(path, text=None, storage=None, file_size=None)`: Load a `.ir` file from text or SD storage.
    - `path`: File path string.
    - `signals`: Property - tuple of `Signal` objects.
- `parse_ir(text)`: Parse a Flipper `.ir` remote text and return a tuple of `Signal` objects.

#### picoware-system-js
- `JS` class: MicroPython wrapper for the MJS JavaScript engine. Inherits from `mjs.MJS`.
    - `__init__()`: Create a JS engine instance.
    - `exec(path)`: Execute JavaScript code from a file on the SD card. Returns the result.
    - `run(js_code)`: Execute the provided JavaScript code string. Returns the result.

#### picoware-system-jsmn
- `value(key, json_string)`: Get the value for a key from a JSON string. Returns the value as a string, or `None` if the key is not found.
- `array_value(key, index, json_string)`: Get the value at a specific index from a JSON array for a key. Returns the value as a string, or `None` if the key or index is not found.

#### picoware-system-LED
- `LED` class: Controls the onboard LED.
    - `__init__(pin=-1)`: Initializes the LED. If `pin` is -1 (default), uses the standard `"LED"` pin. Otherwise uses the specified GPIO pin number.
    - `blink(duration=0.5)`: Turns the LED on, sleeps for `duration` seconds, then turns it off and sleeps again.
    - `off()`: Turns the LED off.
    - `on()`: Turns the LED on.
    - `toggle()`: Toggles the LED state.

#### picoware-system-log
- `LOG_MODE_REPL`: Log to REPL only (0)
- `LOG_MODE_STORAGE`: Log to file only (1)
- `LOG_MODE_ALL`: Log to both REPL and file (2)
- `LOG_TYPE_NONE`: No log type (-1)
- `LOG_TYPE_INFO`: Info log type (0)
- `LOG_TYPE_WARN`: Warning log type (1)
- `LOG_TYPE_ERROR`: Error log type (2)
- `LOG_TYPE_DEBUG`: Debug log type (3)
- `Log` class: Wraps the C `log.Log` module.
    - `__init__(mode=LOG_MODE_REPL, file_path="picoware/log.txt", reset=False)`: Initializes the logger. If `reset=True`, clears the log file on init.
    - `mode`: Property (r/w) - current log mode integer.
    - `logs`: Property (read-only) - list of all log entries.
    - `log(message, log_type=LOG_TYPE_NONE)`: Append a log entry.
    - `reset()`: Clear all log entries and the log file.

#### picoware-system-mmbasic
- `MMBasic` class: MMBasic interpreter for Picoware. Inherits from the C `mmbasic.MMBasic` module.
    - `__init__(view_manager, present_ticks=20)`: Initialize the interpreter. `present_ticks` controls the interval between graphics screen updates.
    - `is_over`: Property (r/o) - True when the program has reached a terminal state (END/STOP).
    - `run()`: Poll buttons, tick the interpreter, and redraw the console/graphics. Returns False when the program is over or the user pressed BACK.

#### picoware-system-psram
- `PSRAMObject` class: Wraps a C `picoware_psram.Object` - a reference to an allocated PSRAM block.
    - `__str__()`: Returns a string description of the object.
    - `__del__()`: Frees the object when garbage collected.
    - `value()`: Returns the stored data.
    - `length()`: Returns the size in bytes.
    - `addr()`: Returns the PSRAM address.
- `PSRAM` class: Wraps the C `picoware_psram.PSRAM` module.
    - `free_heap_size`: Property - free bytes remaining in PSRAM heap.
    - `is_ready`: Property - True if PSRAM hardware is initialized and working.
    - `next_free_addr`: Property - address of the next free PSRAM location.
    - `total_heap_size`: Property - total PSRAM heap size in bytes.
    - `used_heap_size`: Property - bytes currently allocated from PSRAM heap.
    - `from_file(storage, addr, file_path, chunk_size=2048)`: Load a file from SD into PSRAM at `addr`. Returns number of bytes loaded.
    - `malloc(data)`: Alias for `alloc_object(data)` - allocate and store data. Returns a `PSRAMObject`.
    - `memcpy(dest_addr, src_addr, length)`: Alias for `copy()` - copy bytes within PSRAM.
    - `memset(addr, value, length)`: Alias for `fill()` - fill a region with a byte value.

#### picoware-system-response
- `Response` class: Wraps an HTTP response.
    - `__init__(body)`: Initializes with raw body bytes. Sets `content` (bytes) and `text` (str).
    - `close()`: Resets all fields.
    - `json()`: Parses `content` as JSON and returns a dict.
    - `content`: Attribute - raw response body bytes.
    - `text`: Attribute - response body decoded as UTF-8 string.
    - `status_code`: Attribute - HTTP status code integer.
    - `headers`: Attribute - dict of response headers.

#### picoware-system-settings
- `Settings` class: Persistent device settings stored in `picoware/settings/picoware.json` on the SD card.
    - `__init__(storage)`: Initialize settings, loading from storage if present.
    - `anthropic_api_key`: Property (r/w) - Anthropic API key string.
    - `dark_mode`: Property (r/w) - True if dark mode is enabled.
    - `deepseek_api_key`: Property (r/w) - DeepSeek API key string.
    - `debug`: Property (r/w) - True if debug mode is enabled.
    - `exit_button`: Property (r/w) - exit button preference (`BUTTON_*` constant).
    - `gemini_api_key`: Property (r/w) - Gemini API key string.
    - `gmt_offset`: Property (r/w) - GMT timezone offset in hours.
    - `jblanked_api_key`: Property (r/w) - JBlanked API key string.
    - `lcd_mode`: Property (r/w) - LCD rendering mode integer.
    - `local_url`: Property (r/w) - local LLM server URL string.
    - `lvgl_mode`: Property (r/w) - True if LVGL rendering is enabled.
    - `mcp_servers`: Property (r/w) - list of MCP server configs.
    - `onscreen_keyboard`: Property (r/w) - True if on-screen keyboard is enabled.
    - `openai_api_key`: Property (r/w) - OpenAI API key string.
    - `screen_brightness`: Property (r/w) - screen brightness percentage (0 through 100).
    - `server_username`: Property (r/w) - server username string.
    - `server_password`: Property (r/w) - server password string.
    - `theme_color`: Property (r/w) - UI theme color integer.
    - `usb_stream`: Property (r/w) - True if USB streaming is enabled.
    - `wifi_ssid`: Property (r/w) - WiFi SSID string.
    - `wifi_password`: Property (r/w) - WiFi password string.
    - `xai_api_key`: Property (r/w) - xAI API key string.

#### picoware-system-storage
- `FAT32File` class: Wraps a C `sd_mp.fat32_file` handle (available when `sd_mp` module is present).
    - Properties (from C): `is_open`, `last_entry_read`, `attributes`, `start_cluster`, `current_cluster`, `file_size`, `position`, `dir_entry_sector`, `dir_entry_offset`.
- `Storage` class: SD card file storage using the `sd_mp` / `vfs_mp` C modules.
    - `__init__()`: Initializes the storage and calls `sd_mp.init()`.
    - `active`: Property - True if the SD card is mounted and accessible.
    - `vfs_mounted`: Property - True if the VFS is mounted (enables Python `open()`, `__import__`, etc.).
    - `copy(source_path, destination_path, bytes_per_chunk=2048)`: Copy a file. Returns True on success.
    - `serialize(json_dict, file_path)`: Write a Python dict as JSON to a file.
    - `execute_script(file_path="/")`: Compile and execute a Python script from the SD card.
    - `exists(path)`: Returns True if the file or directory exists.
    - `file_close(file_obj)`: Close an open `FAT32File`.
    - `file_copy(source_file, destination_path, bytes_per_chunk=2048)`: Copy an open file to a new path. Returns True on success.
    - `file_move(source_file, destination_path, bytes_per_chunk=2048)`: Move an open file to a new path. Returns True on success.
    - `file_open(file_path)`: Open a file and return a `FAT32File` handle.
    - `file_read(file_obj, index=0, count=0, decode=True)`: Read from an open file. Returns str or bytes.
    - `file_readinto(file_obj, buffer)`: Read from an open file into a `bytearray`. Returns bytes read.
    - `file_seek(file_obj, position)`: Seek to a byte position in an open file. Returns True on success.
    - `file_write(file_obj, data, mode="w")`: Write data to an open file. Returns True on success.
    - `is_directory(path)`: Returns True if the path is a directory.
    - `listdir(path="")`: Returns a list of filename strings in the directory.
    - `mkdir(path)`: Creates a directory. Returns True on success.
    - `mount()`: Mount the SD card. Returns True on success.
    - `mount_vfs(mount_point="/sd")`: Mount the SD card as a VFS at `mount_point`. Returns True on success.
    - `move(source_path, destination_path)`: Move/rename a file or directory. Returns True on success.
    - `read(file_path, mode="r", index=0, count=0)`: Read a file and return its contents as str or bytes.
    - `read_chunked(file_path, start=0, chunk_size=1024)`: Read a portion of a file without loading all of it. Returns bytes.
    - `read_directory(path="")`: Returns a list of dicts, each with keys: `filename`, `size`, `date`, `time`, `attributes`, `is_directory`.
    - `readinto(file_path, buffer)`: Read a file into a `bytearray`. Returns bytes read.
    - `remove(file_path)`: Delete a file. Returns True on success.
    - `rename(old_path, new_path)`: Rename a file or directory. Returns True on success.
    - `rmdir(path)`: Remove a directory. Returns True on success.
    - `deserialize(file_path)`: Read a file and parse its contents as JSON. Returns a dict.
    - `size(file_path)`: Returns the file size in bytes.
    - `unmount()`: Unmount the SD card. Returns True on success.
    - `unmount_vfs(mount_point="/sd")`: Unmount the VFS. Returns True on success.
    - `write(file_path, data, mode="w")`: Write data to a file, creating or overwriting as needed. Returns True on success.

#### picoware-system-system
- `System` class: Provides device information and system control operations.
    - `__init__()`: No-op initializer.
    - `board_id`: Property - current board ID integer (matches a `BOARD_*` constant).
    - `board_name`: Property - board name string (e.g. `"Pico W"`).
    - `device_name`: Property - device name string (e.g. `"PicoCalc"`).
    - `free_flash`: Property - free flash memory in bytes.
    - `free_heap`: Property - free heap RAM in bytes.
    - `free_psram`: Property - free PSRAM in bytes (0 if no PSRAM).
    - `has_psram`: Property - True if the board has PSRAM.
    - `has_sd_card`: Property - True if the board has an SD card slot.
    - `has_touch`: Property - True if the board has a touch screen.
    - `has_wifi`: Property - True if the board has WiFi.
    - `is_circular`: Property - True if the display is circular.
    - `total_flash`: Property - total flash memory in bytes.
    - `total_heap`: Property - total heap RAM in bytes.
    - `total_psram`: Property - total PSRAM in bytes.
    - `used_flash`: Property - used flash memory in bytes.
    - `used_heap`: Property - used heap RAM in bytes.
    - `used_psram`: Property - used PSRAM in bytes.
    - `version`: Property - Picoware firmware version string (e.g. `"1.7.2"`).
    - `bootloader_mode()`: Reboots the device into the UF2 bootloader.
    - `hard_reset()`: Performs a hard reset (`machine.reset()`).
    - `shutdown_device(view_manager=None)`: Powers off the device (requires southbridge support).
    - `soft_reset()`: Performs a soft reset (`machine.soft_reset()`).

#### picoware-system-thread
- `Thread` class: Wraps a single background thread using `_thread`.
    - `__init__(function, args=(), stack_size=0)`: Stores the function, arguments, and optional stack size in bytes.
    - `error`: Property - the exception from the last run, if any.
    - `is_running`: Property - True if the thread is currently active.
    - `should_stop`: Property - True if `stop()` has been called.
    - `run()`: Starts the function in a new background thread. Returns True if started.
    - `stop()`: Requests the thread to stop by setting the stop flag.
- `ThreadTask` class: A named task for use with `ThreadManager`.
    - `__init__(name, function, args=(), timeout=0, stack_size=0, passive=False, interval=0, delay=0, repeat=0, threaded=True)`: Defines a task. `timeout` is the timeout in milliseconds, `stack_size` is the thread stack in bytes, `passive` allows the task to run alongside other tasks, `interval` is the milliseconds between runs (0 means run once), `delay` is the milliseconds before the first run, `repeat` is the total number of runs for interval tasks (0 means unlimited), and `threaded` runs the task on a thread (True) or inline inside `ThreadManager.run()` (False).
    - `id`: Property (r/w) - unique integer task ID.
    - `paused`: Property (r/w) - True while the task is paused.
    - `stop()`: Sets the `should_stop` flag for this task.
    - Slots: `args`, `delay`, `error`, `function`, `_id`, `interval`, `limited`, `name`, `next_run`, `passive`, `paused`, `remaining`, `result`, `run_count`, `should_stop`, `stack_size`, `start_time`, `threaded`, `timeout`.
- `ThreadManager` class: Schedules and runs `ThreadTask` objects, executing one threaded task at a time.
    - `__init__()`: Initializes the scheduler and task queue.
    - `is_idle`: Property - True when no task is scheduled, queued, or active.
    - `pending_count`: Property - number of scheduled or queued tasks, excluding the active task.
    - `task`: Property - the currently active `ThreadTask`.
    - `thread`: Property - the currently active `Thread` object.
    - `once(name="", function=None, delay=0, args=(), task=None, **kwargs)`: Schedule a task to run once after `delay` milliseconds. Pass either `name`/`function` or an existing task via `task`. `kwargs` are extra `ThreadTask` options. Returns the task ID.
    - `every(name, function, interval, args=(), run_immediately=False, repeat=0, **kwargs)`: Schedule a task to run repeatedly every `interval` milliseconds. `repeat` limits the total number of runs (0 means unlimited). `kwargs` are extra `ThreadTask` options. Returns the task ID.
    - `add_task(task)`: Add a `ThreadTask` and run it as soon as the thread slot is free. Returns the task ID.
    - `get_task(task_id)`: Get a scheduled, queued, or active task by ID. Returns the task, or None if not found.
    - `has_task(task_id)`: Returns True if a task with this ID is scheduled, queued, or active.
    - `pause_task(task_id)`: Pause a scheduled task so it stops becoming due. Returns True if paused.
    - `resume_task(task_id)`: Resume a paused task. Its next run is one interval from now. Returns True if resumed.
    - `remove_task(task_id)`: Stop and remove a scheduled or queued task by ID. Running tasks are not interrupted; for repeating tasks this prevents further runs. Returns True when removed.
    - `run()`: Promote due scheduled tasks, then run queued tasks one at a time, waiting for each to complete. Returns a log string.

#### picoware-system-time
- `Time` class: Manages the device RTC and optional NTP time synchronization.
    - `__init__(thread_manager=None)`: Creates a `machine.RTC()` instance. Accepts an optional `ThreadManager` for async NTP fetch.
    - `date`: Property - current date as a `"M/D/Y"` formatted string.
    - `is_fetching`: Property - True if an NTP sync is currently in progress.
    - `is_set`: Property - True if the time has been set (manually or via NTP).
    - `rtc`: Property - the underlying `machine.RTC` object.
    - `time`: Property - current time as an `"H:MM:SS"` formatted string.
    - `fetch(offset=0)`: Synchronize the RTC with NTP (`pool.ntp.org`). `offset` is the UTC offset in hours. Uses `ThreadManager` if available. Returns True if started/successful.
    - `set(year, month, day, hour, minute, second)`: Manually set the RTC time.

#### picoware-system-timer
- `Timer` class: Hardware/virtual timer with a Python callback.
    - `ONE_SHOT`: One-shot mode constant (0).
    - `PERIODIC`: Periodic mode constant (1).
    - `__init__(mode=PERIODIC, callback=None, interval_ms=1000)`: Create a timer. `mode` is `ONE_SHOT` or `PERIODIC`, `callback` takes one argument (the `machine.Timer` object), `interval_ms` is the period in milliseconds.
    - `callback`: Property (r/w) - the callback function.
    - `interval`: Property (r/w) - the interval in milliseconds.
    - `mode`: Property (r/w) - the timer mode integer.
    - `timer`: Property (r/o) - the underlying `machine.Timer` object.
    - `start()`: Start the timer with the configured mode and interval.
    - `stop()`: Stop the timer.

#### picoware-system-uart
- `UART` class: Wraps `machine.UART` for serial communication.
    - `__init__(uart_id=0, tx_pin=0, rx_pin=1, baud_rate=115200, timeout=2000)`: Initializes UART with specified parameters.
    - `baud_rate`: Property - configured baud rate.
    - `has_data`: Property - True if data is available to read.
    - `is_sending`: Property - True if a send is in progress.
    - `rx_pin`: Property - RX GPIO pin number.
    - `timeout`: Property (r/w) - read timeout in milliseconds.
    - `tx_pin`: Property - TX GPIO pin number.
    - `uart`: Property - the underlying `machine.UART` object.
    - `clear()`: Flush the read buffer.
    - `flush()`: Flush the UART output.
    - `println(message)`: Write a string followed by a newline.
    - `read_into(buffer)`: Read available data into a `bytearray`. Returns bytes read.
    - `read_line()`: Blocking read with timeout - returns a line string.
    - `read_serial_line()`: Non-blocking read - returns available data as a string.
    - `set_callback(callback)`: Set a UART IRQ callback function.
    - `write(message)`: Write raw bytes to the UART.

#### picoware-system-uf2loader
- `UF2Loader` class: Flash UF2 firmware files to the device.
    - `flash(filename)`: Flash a UF2 firmware file to the device. `filename` is the path to the UF2 file.

#### picoware-system-usb
- `USBKeyboard` class: Composite CDC + HID keyboard USB device. Presents both the REPL serial port and a HID keyboard to the host simultaneously.
    - Modifier constants: `MOD_LCTRL` (0x01), `MOD_LSHIFT` (0x02), `MOD_LALT` (0x04), `MOD_LGUI` (0x08), `MOD_RCTRL` (0x10), `MOD_RSHIFT` (0x20), `MOD_RALT` (0x40), `MOD_RGUI` (0x80).
    - Special key constants: `KEY_ENTER` (0x28), `KEY_ESC` (0x29), `KEY_TAB` (0x2B), `KEY_SPACE` (0x2C), `KEY_DELETE` (0x4C), `KEY_UP` (0x52), `KEY_DOWN` (0x51), `KEY_LEFT` (0x50), `KEY_RIGHT` (0x4F), `KEY_F1` through `KEY_F12` (0x3A through 0x45).
    - `KEYMAP`: Dict mapping printable characters (including shifted variants) to HID usage IDs.
    - `SHIFT_CHARS`: Set of characters that require the left-shift modifier.
    - `__init__(manufacturer="MicroPython", product="Picoware Keyboard", serial="000000")`: Create a `USBKeyboard` instance with optional USB descriptor strings.
    - `init()`: Activate the composite CDC + HID device. Must be called once before sending keys.
    - `send_key(modifier=0, keycode=0)`: Send a key-down report without releasing.
    - `release()`: Send an all-zeros report to release all keys.
    - `press(modifier=0, keycode=0)`: Press and immediately release a key.
    - `shortcut(modifier, keycode, delay_ms=100)`: Press a key combination and wait `delay_ms` ms after releasing.
    - `type_string(s, delay_ms=50)`: Type a string character by character. Shift is applied automatically for uppercase and symbol characters.
- `USBMedia` class: Composite CDC + HID Consumer Control USB device for media key input.
    - Consumer Control usage constants: `USAGE_PLAY_PAUSE` (0x00CD), `USAGE_NEXT_TRACK` (0x00B5), `USAGE_PREV_TRACK` (0x00B6), `USAGE_STOP` (0x00B7), `USAGE_VOL_UP` (0x00E9), `USAGE_VOL_DOWN` (0x00EA), `USAGE_MUTE` (0x00E2).
    - `__init__(manufacturer="MicroPython", product="Pico Media", serial="000002")`: Create a `USBMedia` instance.
    - `init()`: Activate the composite CDC + HID Consumer Control device. Must be called once before sending media keys.
    - `press(usage)`: Send a Consumer Control key press and immediately release it. Pass a `USAGE_*` constant.

#### picoware-system-vector
- `Vector` class: A 3D vector wrapping the C `vector.Vector` module.
    - `__init__(x=0, y=0, z=0)`: Initializes the vector. Accepts individual coordinates or, if `x` is a tuple, unpacks it.
    - `from_val(value)`: Class method - ensures a value is a `Vector`, converting from a tuple if needed.
    - `__add__(other)`: Returns the sum of two vectors as a new `Vector`.
    - `__mul__(scalar)`: Returns this vector scaled by a scalar as a new `Vector`.
    - `__rmul__(scalar)`: Right scalar multiplication (same as `__mul__`).
    - `__eq__(other)`: Returns True if both vectors have equal x, y, z components.
    - `x`: Property - x component (from C base).
    - `y`: Property - y component (from C base).
    - `z`: Property - z component (from C base).

#### picoware-system-wifi
- `WIFI_STATE_INACTIVE`: WiFi inactive / not initialized (-1)
- `WIFI_STATE_IDLE`: WiFi idle, not connecting (0)
- `WIFI_STATE_CONNECTING`: WiFi actively connecting (1)
- `WIFI_STATE_CONNECTED`: WiFi connected (2)
- `WIFI_STATE_ISSUE`: WiFi connection error (3)
- `WIFI_STATE_TIMEOUT`: WiFi connection timed out (4)
- `WiFi` class: Manages WiFi connections in STA (station) or AP (access point) mode.
    - `__init__(thread_manager=None, timeout=10)`: Creates a `network.WLAN(STA_IF)` instance. Accepts optional `ThreadManager` for async connect.
    - `callback_connect`: Property (r/w) - callable invoked when async connection state changes. Receives `(state, error)`.
    - `device_ip`: Property - current device IP address string.
    - `last_error`: Property - last connection error message string.
    - `mac_address`: Property - MAC address string.
    - `state`: Property - current WiFi state integer (`WIFI_STATE_*`).
    - `timeout`: Property (r/w) - connection timeout in seconds.
    - `connect(ssid, password, sta_mode=True)`: Synchronous connect to a WiFi network (STA or AP). Returns True on success.
    - `connect_async(ssid, password, sta_mode=True)`: Start an async WiFi connection via `ThreadManager` or `_thread`. Returns True if started.
    - `disconnect()`: Disconnect from the network.
    - `is_connected()`: Returns True if currently connected.
    - `reset()`: Deactivate WLAN and reset all state.
    - `scan()`: Scan for available networks. Returns a list of scan result tuples.
    - `status()`: Returns the current WiFi state as a `WIFI_STATE_*` constant.

#### picoware-system-video
- `Video` class: Video output for Picoware. Inherits from the C `video.Video` module.
    - `__init__(path, x=0, y=0, scale=1.0)`: Create a video player. `path` is the video file path, `x`/`y` are the display position, `scale` is the scale factor.
    - `path`: Property (r/o) - path to the video file.
    - `active`: Property (r/o) - True if video is currently active.
    - `width`: Property (r/o) - width of the video display.
    - `height`: Property (r/o) - height of the video display.
    - `frames`: Property (r/o) - total number of frames.
    - `frame`: Property (r/o) - current frame index.
    - `fps`: Property (r/o) - frames per second.
    - `play()`: Blocking video playback.
    - `start()`: Start video playback asynchronously.
    - `run()`: Run one video playback frame.

#### picoware-system-view
- `View` class: Represents a named view with start/run/stop lifecycle callbacks.
    - `__init__(name, run, start, stop)`: Stores the name and three callables. Sets `active=False` and `should_stop=False`.
    - `active`: Attribute - True while the view is active.
    - `should_stop`: Attribute - set to True when `stop()` is called.
    - `start(view_manager)`: Calls the `start` callback and sets `active=True`. Returns True.
    - `stop(view_manager)`: Calls the `stop` callback, sets `active=False` and `should_stop=True`.
    - `run(view_manager)`: Calls the `run` callback if active. If `should_stop` is set, calls `stop()`. Shows a traceback alert on unhandled exceptions.

#### picoware-system-view_manager
- `MAX_VIEWS`: Maximum number of registered views (10).
- `MAX_STACK_SIZE`: Maximum navigation stack depth (10).
- `FREQ_DEFAULT` / `FREQ_RP2040`: Default CPU frequency for RP2040 boards (200 MHz).
- `FREQ_RP2350`: Default CPU frequency for RP2350 boards (230 MHz).
- `FREQ_PIMORONI`: Default CPU frequency for Pimoroni boards (210 MHz).
- `ViewManager` class: Central orchestrator that manages views, hardware subsystems, navigation, and settings.
    - `__init__()`: Initializes `Draw`, `Input`, `Keyboard`, `Storage`, `WiFi`, `Time`, `ThreadManager`, and `Log`. Loads settings from SD card (dark_mode, onscreen_keyboard, lvgl_mode, theme_color, debug, gmt_offset).
    - `background_color`: Property (r/w) - background color; also propagates to `draw.background` and `keyboard.background_color`.
    - `board_id`: Property (r/o) - current board ID integer.
    - `board_name`: Property (r/o) - board name string.
    - `current_view`: Property (r/o) - the active `View` object.
    - `draw`: Property (r/o) - the `Draw` instance.
    - `foreground_color`: Property (r/w) - foreground color; also propagates to draw and keyboard.
    - `gmt_offset`: Property (r/o) - configured GMT offset in hours.
    - `has_psram`: Property (r/o) - True if the board has PSRAM.
    - `has_sd_card`: Property (r/o) - True if the board has an SD card.
    - `has_touch`: Property (r/o) - True if the board has touch support.
    - `has_wifi`: Property (r/o) - True if the board has WiFi.
    - `input_manager`: Property (r/o) - the `Input` instance.
    - `keyboard`: Property (r/o) - the `Keyboard` instance.
    - `logs`: Property (r/o) - list of log entries.
    - `screen_size`: Property (r/o) - screen dimensions as a `Vector` (from `draw.size`).
    - `selected_color`: Property (r/w) - selection/highlight color; also propagates to keyboard.
    - `storage`: Property (r/o) - the `Storage` instance.
    - `thread_manager`: Property (r/o) - the `ThreadManager` instance.
    - `time`: Property (r/o) - the `Time` instance.
    - `view_count`: Property (r/o) - number of registered views.
    - `wifi`: Property (r/o) - the `WiFi` instance.
    - `add(view)`: Register a `View`. Returns True if successful (max `MAX_VIEWS`).
    - `alert(message, back=False)`: Display an `Alert` widget and block until `BUTTON_BACK` is pressed.
    - `back(remove_current_view=True, should_clear=True, should_start=True)`: Navigate to the previous view in the stack.
    - `clear()`: Fill the screen with the background color and swap.
    - `clear_stack()`: Empty the navigation stack.
    - `collect()`: Trigger garbage collection.
    - `freq(use_default=False, frequency=None)`: Set the CPU clock frequency. Uses board-appropriate defaults if no value is given. Returns the set frequency.
    - `get_view(view_name)`: Returns the `View` with the given name, or None.
    - `log(message, log_type=3)`: Append a message to the log. Returns True on success.
    - `push_view(view_name)`: Push the named view onto the navigation stack.
    - `remove(view_name)`: Remove a view by name and clean it from the stack.
    - `run()`: Main loop tick - handle HOME button, run `ThreadManager`, run the current view.
    - `set(view_name)`: Set the active view by name and clear the navigation stack.
    - `switch_to(view_name, clear_stack=False, push_view=True)`: Switch to a view with optional stack management.

#### picoware-system-websocket
- `WS_OP_CONT` (0x0), `WS_OP_TEXT` (0x1), `WS_OP_BYTES` (0x2), `WS_OP_CLOSE` (0x8), `WS_OP_PING` (0x9), `WS_OP_PONG` (0xA): WebSocket opcode constants.
- `WS_CLOSE_OK` (1000), `WS_CLOSE_GOING_AWAY` (1001), `WS_CLOSE_PROTOCOL_ERROR` (1002), `WS_CLOSE_DATA_NOT_SUPPORTED` (1003), `WS_CLOSE_BAD_DATA` (1007), `WS_CLOSE_POLICY_VIOLATION` (1008), `WS_CLOSE_TOO_BIG` (1009), `WS_CLOSE_MISSING_EXTN` (1010), `WS_CLOSE_BAD_CONDITION` (1011): WebSocket close code constants.
- `WebSocketError`: Exception class for WebSocket-specific errors.
- `NoDataException`: Exception raised when a non-blocking read returns no data.
- `ConnectionClosed`: Exception raised when the connection has been closed.
- `WebSocket` class: RFC 6455 WebSocket client supporting `ws://` and `wss://` (TLS) connections.
    - `__init__(sock, underlying_sock=None)`: Low-level constructor. Use `WebSocket.connect()` instead.
    - `connect(uri, headers=None, timeout=10.0)`: Class method - connect to a WebSocket server. Returns a `WebSocket` instance. Handles `ws://` and `wss://` with SSL.
    - `error`: Property - last error string.
    - `is_blocking`: Property (r/w) - whether socket reads block. Setting this calls `setblocking()`.
    - `is_connected`: Property - True if the socket is open and connected.
    - `is_open`: Property - True if the connection is open.
    - `close(code=WS_CLOSE_OK, reason="")`: Send a close frame and shut down the connection.
    - `ping(data=b"")`: Send a WebSocket ping frame. Returns True on success.
    - `pong(data=b"")`: Send a WebSocket pong frame. Returns True on success.
    - `recv()`: Receive a message. Returns `str` (text), `bytes` (binary), `""` (no data available), or `None` (connection closed).
    - `send(data)`: Send a text or binary message. Returns True on success.
- `WebSocketAsync` class: Threaded (async) WebSocket client running in a background thread.
    - `__init__(uri, headers=None, timeout=10.0, on_receive=None, thread_manager=None, stack_size=32768, on_start=None, on_tick=None, on_close=None)`: Create an async WebSocket. `on_receive(data)` is called with each received message (and with exceptions); `on_start()` fires on connect, `on_tick(ws)` fires periodically during the receive loop, `on_close()` fires on `ConnectionClosed`. `thread_manager` is an optional `ThreadManager`; a raw `_thread` is used when omitted. `stack_size` is the thread stack in bytes (default 32768).
    - `error`: Property (r/o) - last error string from the underlying `WebSocket`.
    - `is_connected`: Property (r/o) - True if connected.
    - `is_running`: Property (r/o) - True while the receive thread is running.
    - `last_received`: Property (r/o) - last received message.
    - `clear()`: Clear the last received message.
    - `close()`: Close the connection and stop the receive thread.
    - `connect()`: Start the connection in a background thread. Returns True if started.
    - `ping(data=b"")`: Send a ping. Returns True on success.
    - `pong(data=b"")`: Send a pong. Returns True on success.
    - `send(data)`: Queue a text or binary message to send from the thread. Returns True if queued.

### GUI

#### picoware-gui-alert
- `Alert` class: A modal alert dialog for displaying a message to the user.
    - `__init__(draw, text, text_color=0xFFFF, background_color=0x0000)`: Initialize with drawing context and text. Supports both native and LVGL rendering.
    - `clear()`: Fill the display with the background color.
    - `draw(title)`: Render the alert with `title` as the header and the constructor `text` as body (word-wrapped). Handles circular displays and LVGL.

#### picoware-gui-choice
- `Choice` class: A labeled choice/dropdown selector widget.
    - `__init__(draw, position, size, title, options, initial_state=0, foreground_color=0xFFFF, background_color=0x0000)`: Initialize with position, size, title, a list of option strings, and optional styling.
    - `state`: Property (r/w) - current selected index integer.
    - `clear()`: Clear the widget area.
    - `close()`: Close the dropdown (LVGL mode only).
    - `draw()`: Render the options with a selection highlight.

#### picoware-gui-date_picker
- `DatePicker` class: A 6-field date and time picker using a drum-roll style interface.
    - `__init__(view_manager, position, size, time=None)`: Initialize. `time` is an optional initial RTC tuple `(year, month, dom, weekday, hour, min, sec, sub)`.
    - `time`: Property (read-only) - current selected tuple `(year, month, dom, weekday, hour, min, sec, sub)`.
    - `run()`: Handle one frame of input. Returns True to keep running, False when the user confirms or cancels (CENTER or BACK).

#### picoware-gui-desktop
- `Desktop` class: Manages the desktop environment header bar (WiFi icon, battery, time).
    - `__init__(draw, text_color, background_color)`: Initializes with drawing context and colors.
    - `clear()`: Clear the display with the background color.
    - `draw(animation_frame, animation_size, position)`: Draw the desktop background with a BMP image from disk.
    - `draw_header()`: Draw the header bar with the board name and WiFi status icon.
    - `set_battery(battery_level)`: Update the battery level shown in the header.
    - `set_time(time_str)`: Update the time string shown in the header.

#### picoware-gui-draw
- `Draw` class: Main graphics drawing class, inherits from the C `lcd.LCD` module.
    - `__init__(foreground=0xFFFF, background=0x0000, scale_x=1.0, scale_y=1.0, scale_position=False)`: Initialize with colors and optional display scaling.
    - `background`: Property (r/w) - background color integer.
    - `font`: Property (r/w) - current font size index.
    - `font_size`: Property (r/o) - current font dimensions as a `Vector`.
    - `foreground`: Property (r/w) - foreground color integer.
    - `size`: Property (r/o) - display dimensions as a `Vector`.
    - `use_lvgl`: Property (r/w) - whether LVGL rendering is enabled.
    - `char(position, char, color=None, font_size=-1)`: Draw a single character.
    - `circle(position, radius, color=None)`: Draw a circle outline.
    - `clear(position=Vector(0,0), size=Vector(320,320), color=None)`: Fill a rectangular area with a color (or the background color).
    - `erase()`: Fill the entire screen with the background color.
    - `fill_circle(position, radius, color=None)`: Draw a filled circle.
    - `fill_rectangle(position, size, color=None)`: Draw a filled rectangle.
    - `fill_round_rectangle(position, size, radius, color=None)`: Draw a filled rounded rectangle.
    - `fill_screen(color=None)`: Fill the entire screen.
    - `fill_triangle(point1, point2, point3, color=None)`: Draw a filled triangle.
    - `get_font(font_size=0)`: Returns a `FontSize` object for the given font size index.
    - `image(position, img)`: Draw an `Image` object pixel by pixel onto the back buffer.
    - `image_bmp(position, path)`: Draw a 24-bit BMP file. Accepts a plain file path.
    - `image_bytearray(position, size, byte_data, invert=False)`: Draw from 8-bit pixel data (one byte per pixel).
    - `image_bytearray_1bit(position, size, byte_data)`: Draw from 1-bit packed bitmap data.
    - `image_bytearray_path(position, size, path, storage=None, seek=0, chunk_size=0, buffer=None)`: Draw pixel data loaded from a file.
    - `image_jpeg(position, path, storage=None)`: Decode and draw a Baseline JPEG file. Returns True on success.
    - `image_jpeg_buffer(position, buf)`: Decode and draw a JPEG from a bytes buffer. Returns True on success.
    - `len(text, font_size=0)`: Returns the pixel width of a text string at the given font size.
    - `line(position, size, color=None)`: Draw a horizontal line.
    - `line_custom(point_1, point_2, color=None)`: Draw a line between two arbitrary points.
    - `pixel(position, color=None)`: Draw a single pixel.
    - `psram(position, size, addr)`: Draw pixel data directly from a PSRAM address.
    - `rect(position, size, color=None)`: Draw a rectangle outline.
    - `screenshot(file_path)`: Take a screenshot of the current display and save it as a 24-bit BMP to the SD card at `file_path` (inherited from C `lcd.LCD`).
    - `scale(position_x, position_y)`: Get a scaled value (inherited from C).
    - `scale_vector(position)`: Get a scaled `Vector` value (inherited from C).
    - `scale_x(value)`: Get a scaled X value (inherited from C).
    - `scale_y(value)`: Get a scaled Y value (inherited from C).
    - `set_brightness(level)`: Set the display brightness (inherited from C).
    - `set_mode(mode)`: Set the LCD rendering mode (inherited from C).
    - `set_scaling(scale_x, scale_y, scale_position=False)`: Set the display scaling factors (inherited from C).
    - `swap()`: Push the back buffer to the display (inherited from C).
    - `text(position, text, color=None, font_size=-1)`: Draw a text string.
    - `triangle(point1, point2, point3, color=None)`: Draw a triangle outline.

#### picoware-gui-file_browser
- `FILE_BROWSER_VIEWER`: Mode constant - view files only (0)
- `FILE_BROWSER_MANAGER`: Mode constant - full file manager (1)
- `FILE_BROWSER_SELECTOR`: Mode constant - file picker (returns selected path) (2)
- `FileBrowser` class: A dual-pane file browser/manager/selector with image viewer and text editor.
    - `__init__(view_manager, mode=FILE_BROWSER_SELECTOR, start_directory="")`: Initialize the browser. `mode` controls available operations.
    - `directory`: Property - active pane's current directory path (SD-prefix stripped).
    - `path`: Property - full path to the currently selected item.
    - `stats`: Property - dict with keys: `directory`, `path`, `size`, `type`.
    - `run()`: Main event loop. In `FILE_BROWSER_SELECTOR` mode, returns the selected path string when done. Returns None otherwise.

#### picoware-gui-image
- `Image` class: Holds RGB565 pixel data for a small image.
    - `__init__()`: Initializes an empty Image (`size=Vector(0,0)`, `_raw=None`).
    - `size`: Attribute - image dimensions as a `Vector`.
    - `is_8bit`: Attribute - True if the data is 8-bit (one byte per pixel).
    - `from_path(path)`: Load a 16-bit BMP from disk into the `_raw` attribute. Returns True on success.
    - `from_byte_array(data, size, is_8bit=True)`: Create an image from raw bytes/bytearray/memoryview. Returns True on success.
    - `from_string(image_str)`: Create an image from an ASCII art string (`.`=black, `1`=white, color codes `2` through `9`, `a` through `e`).
    - `get_pixel(x, y)`: Returns the RGB565 color value at `(x, y)`.

#### picoware-gui-jpeg
- `JPEG` class: Decodes JPEG images to the display. Wraps the C `jpegdec.JPEGDecoder` module.
    - `__init__(screen_width=320, screen_height=320, buffer_size=8192, buffer_num=2)`: Initialize the decoder.
    - `draw(x, y, file_path, storage=None)`: Decode a JPEG file and render it at `(x, y)`. Returns True on success.
    - `draw_buffer(x, y, buf)`: Decode a JPEG from a `bytes` buffer and render at `(x, y)`. Returns True on success.

#### picoware-gui-keyboard
- `KeyLayout` class: Defines the layout for one key on the on-screen keyboard.
    - `__init__(normal, shifted, width=1)`: Stores the normal character, shifted character, and key width multiplier.
- `Keyboard` class: On-screen keyboard with auto-complete support.
    - Class variables: `ROW1` through `ROW5` - lists of `KeyLayout` objects defining each row. `ROWS` - list of all rows. `ROW_SIZES` - row widths. `NUM_ROWS=5`. `KEY_WIDTH=22`, `KEY_HEIGHT=35`, `KEY_SPACING=1`, `TEXTBOX_HEIGHT=45`.
    - `__init__(draw, input_manager, text_color=0xFFFF, background_color=0x0000, selected_color=0x001F, on_save_callback=None)`: Initialize the keyboard.
    - `auto_complete_words`: Property (r/w) - list of strings to use for auto-complete suggestions.
    - `callback`: Property (r/w) - callable invoked when the user saves/submits text.
    - `is_finished`: Property (r/o) - True if the user has finished input (saved or cancelled).
    - `keyboard_width`: Property (r/o) - total pixel width of the keyboard.
    - `response`: Property (r/w) - the current input text string.
    - `show_keyboard`: Property (r/w) - whether the keyboard is visible.
    - `title`: Property (r/w) - label shown above the text input field.
    - `reset()`: Reset all keyboard state.
    - `run(swap=True, force=False)`: Process one input frame and redraw if needed. Returns False when input is complete.
    - `set_save_callback(callback)`: Set the function to call when text is submitted.

#### picoware-gui-keyboard_rotation
- `KeyboardRotation` class: Drawing coordinates for a keyboard dialog rotated counterclockwise.
    - `__init__(draw)`: Initialize with a `Draw` instance. Swaps the X/Y axes for rotated rendering.
    - `size`: Attribute - swapped display dimensions as a `Vector`.
    - `scale_x(value, screen_width=320)`: Scale a horizontal value along the rotated display width.
    - `scale_y(value, screen_height=320)`: Scale a vertical value along the rotated display height.
    - `touch_point(x, y)`: Map a physical touch point back into the landscape dialog.
    - All other `Draw` methods are proxied through `__getattr__` with coordinates automatically rotated.

#### picoware-gui-list
- `List` class: A scrollable list widget with optional LVGL rendering.
    - `__init__(draw, y, height, text_color=0xFFFF, background_color=0x0000, selected_color=0x001F, border_color=0xFFFF, border_width=2)`: Initialize the list with position, size, and styling.
    - `current_item`: Property - the currently selected item string.
    - `item_count`: Property - number of items in the list.
    - `list_height`: Property - pixel height of the visible list area.
    - `selected_index`: Property - index of the currently selected item.
    - `add_item(item)`: Add a string item to the list.
    - `clear()`: Clear all items and the display.
    - `draw()`: Render the list with navigation arrows and dot position indicators.
    - `get_item(index)`: Returns the item string at the given index.
    - `item_exists(item)`: Returns True if the string exists in the list.
    - `remove_item(index)`: Remove the item at the given index.
    - `scroll_down()`: Scroll down one item.
    - `scroll_up()`: Scroll up one item.
    - `set_selected(index)`: Set the selected item by index.

#### picoware-gui-loading
- `Loading` class: A spinner loading animation widget with optional LVGL rendering.
    - `__init__(draw, spinner_color=0xFFFF, background_color=0x0000)`: Initialize the spinner.
    - `text`: Property (r/w) - text displayed below the spinner. Setting this updates the centered position.
    - `animate(swap=True)`: Draw one frame of the spinner arc with fading colors and an elapsed-time counter.
    - `fade_color(color, opacity)`: Fast RGB565 color fading utility. Returns faded color integer.
    - `set_text(text)`: Set the loading message.
    - `stop()`: Stop the animation and clean up.

#### picoware-gui-menu
- `Menu` class: A titled list widget for menus.
    - `__init__(draw, title, y, height, text_color=0xFFFF, background_color=0x0000, selected_color=0x001F, border_color=0xFFFF, border_width=2)`: Initialize with a title and layout. Reserves space for the title in native mode.
    - `current_item`: Property - the currently selected item string.
    - `item_count`: Property - number of items.
    - `list_height`: Property - pixel height of the list area.
    - `selected_index`: Property - index of the selected item.
    - `title`: Property (r/w) - menu title string.
    - `add_item(item)`: Add an item string.
    - `clear()`: Clear all items and the display.
    - `draw()`: Draw the title then the list.
    - `draw_title()`: Draw the title text and underline (native mode only).
    - `get_item(index)`: Returns the item at the given index.
    - `item_exists(item)`: Returns True if the item exists.
    - `refresh()`: Redraw the title and re-render the list selection.
    - `remove_item(index)`: Remove the item at the given index.
    - `scroll_down()`: Scroll down one item.
    - `scroll_up()`: Scroll up one item.
    - `set_selected(index)`: Set the selected item.

#### picoware-gui-search_bar
- `SearchBar` class: A search bar widget with text input and live item filtering.
    - `__init__(view_manager, items, size=None, text_color=0xFFFF, background_color=0x0000, selected_color=0x001F)`: Initialize with a view manager, the list of items to search, and optional styling. `size` defaults to the screen size.
    - `is_finished`: Property (r/o) - True once an item has been selected.
    - `results`: Property (r/o) - list of items matching the current search text.
    - `selected_item`: Property (r/o) - the currently highlighted (or clicked) item, or None.
    - `text`: Property (r/o) - the current search text string.
    - `reset()`: Reset the search text and selection state.
    - `run(swap=True, force=False)`: Process one input frame and redraw if needed. Returns False when input is complete (item selected or back pressed).

#### picoware-gui-scrollbar
- `ScrollBar` class: A simple scrollbar indicator widget.
    - `__init__(draw, position, size, outline_color=0x0000, fill_color=0xFFFFFF, is_horizontal=False)`: Initialize with position, size, colors, and orientation.
    - `clear()`: Fill the scrollbar area with the fill color.
    - `draw()`: Draw the scrollbar outline and the filled inner indicator.
    - `set_all(position, size, outline_color, fill_color, is_horizontal=False, should_draw=True, should_clear=True)`: Update all scrollbar properties and optionally redraw.

#### picoware-gui-textbox
- `TextBox` class: A multi-line scrollable text display. Wraps the C `textbox.TextBox` module with optional LVGL rendering.
    - `__init__(draw, y, height, foreground_color=0xFFFF, background_color=0x0000, show_scrollbar=True)`: Initialize the text box.
    - `current_text`: Property (r/w) - the displayed text string.
    - `text_height`: Property (r/o) - height of the text content in pixels.
    - `clear()`: Clear all text and the display area.
    - `refresh()`: Re-render the current text and scrollbar.
    - `scroll_down()`: Scroll down one line.
    - `scroll_up()`: Scroll up one line.
    - `load_file(file_path)`: Load the contents of a file into the text box.
    - `set_current_line(line)`: Scroll the view to the specified line number.
    - `set_text(text)`: Set the text content and refresh the display.

#### picoware-gui-text_editor
- `TextEditor` class: A full-screen interactive text editor. Inherits from the C `textbox.TextBox` module and is driven by a `ViewManager`.
    - `TYPE_ADD` (0), `TYPE_DELETE` (1): Constants passed as the first argument to the change callback.
    - `__init__(view_manager, callback=None)`: Initialize the editor. `callback(action_type, char, cursor_pos)` is called on every character insertion or deletion - `action_type` is `TYPE_ADD` or `TYPE_DELETE`, `char` is the inserted character (or `None` on delete), and `cursor_pos` is the cursor position at the time of the change.
    - `callback`: Property (r/w) - the change callback function.
    - `current_text`: Property (r/w) - the full text content of the editor.
    - `cursor`: Property (r/w) - current cursor position integer.
    - `current_line`: Property (r/w) - current line number.
    - `refresh()`: Redraw the editor display.
    - `run()`: Process one input frame. Returns `False` when the user presses BACK, `True` otherwise. Handles UP/DOWN/LEFT/RIGHT cursor movement and character input including backspace.
    - `set_text(text)`: Set the editor text content.

#### picoware-gui-toggle
- `Toggle` class: A labeled toggle switch widget with optional LVGL rendering.
    - `__init__(draw, position, size, text, initial_state=False, foreground_color=0xFFFF, background_color=0x0000, on_color=0x001F, border_color=0xFFFF, border_width=1, should_clear=True, use_lvgl=True)`: Initialize the toggle.
    - `state`: Property (r/w) - current boolean state. Setting this redraws the widget.
    - `text`: Property (r/w) - label string. Setting this redraws the widget.
    - `clear()`: Fill the toggle area with the background color.
    - `draw(swap=True, clear=True, selected=False)`: Render the toggle switch with its label.

#### picoware-gui-toggle_list
- `ToggleList` class: A vertical list of `Toggle` switches with keyboard navigation.
    - `__init__(view_manager, foreground_color=0xFFFF, background_color=0x0000, on_color=0x001F, border_color=0xFFFF, border_width=1, callback=None)`: Initialize. `callback` is called with `(index, state)` when a toggle is changed.
    - `current_item`: Property - the currently focused `Toggle` object.
    - `current_state`: Property - boolean state of the currently focused toggle.
    - `current_text`: Property - label string of the currently focused toggle.
    - `item_count`: Property - number of toggles in the list.
    - `list_height`: Property - total pixel height of all toggles.
    - `selected_index`: Property - index of the currently focused item.
    - `add_toggle(text, initial_state=False)`: Add a new `Toggle` to the list.
    - `clear()`: Reset the list and clear the display.
    - `remove_toggle(index)`: Remove the toggle at the given index. Returns True on success.
    - `run()`: Handle one frame of input (UP/DOWN/CENTER/BACK). Returns False to signal exit.
    - `update_toggle(index, text, state)`: Update the text and state of a toggle. Returns True on success.

### Engine
The engine module provides classes and functions for managing 3D game logic, rendering, and camera control. Class initializers take positional arguments; `Camera`, `Image`, `Sprite3D`, and `Triangle3D` also accept keyword arguments. The engine’s first-person render path requiring a level entity marked `is_player`; it also interprets the camera’s ground plane as X/Z, with height stored separately in the `height` attribute.

#### picoware-engine-billboard
- `Billboard(dirs=8, poses=1)`: Store directional and pose images. Both counts must be from 1 through 8.
- `set_counts(dirs, poses)`: Change the direction and pose counts.
- `set_direction_pose(direction, pose, image)`: Assign an `Image` or pass `None` to clear the slot. Images must have RGB332 pixel data with dimensions from 1 through 1024 pixels; image data is copied.
- `set_direction_pose_data(direction, pose, width, height, pixels, mask)`: Assign raw pixel and mask buffers. Returns a success boolean.

#### picoware-engine-camera
- `CAMERA_FIRST_PERSON` (0), `CAMERA_THIRD_PERSON` (1): Camera perspectives; exposed on the `Camera` class.
- `Camera(position=Vector(0, 0, 0), direction=Vector(1, 0, 0), plane=Vector(0, 0.66, 0), height=1.6, distance=2.0, perspective=CAMERA_FIRST_PERSON)`: 3D camera parameters.
- Writable attributes: `position`, `direction`, `plane`, `height`, `distance`, `perspective`.
- Methods: `set_position`, `set_direction`, `set_plane`, `set_height`, `set_distance`, `set_perspective`; `position_set`, `direction_set`, and `plane_set` accept `x, y, [z, integer]`.

#### picoware-engine-engine
- `GameEngine(game, fps, clamp=False)`: Run a `Game` at the target frame rate, optionally clamping rendering.
- `game`: The managed `Game`, read-only.
- `input`: Write-only property; assigning sets the game input, same as `update_game_input(input)`.
- `render()`: Render the current game frame.
- `run()`: Run the blocking update/render loop until the game stops, then call `stop()` and release the native game context.
- `run_async(should_delay=False, should_render=True)`: Run one update/render tick and optionally delay for the frame rate.
- `set_clamp(clamp)`: Set render clamping.
- `update_game_input(input)`: Set input while the game is active.
- `stop()`: Stop the game, clear the screen, and release the native game context.

#### picoware-engine-entity
- Module state constants: `ENTITY_STATE_IDLE`=0, `ENTITY_STATE_MOVING`=1, `ENTITY_STATE_MOVING_TO_START`=2, `ENTITY_STATE_MOVING_TO_END`=3, `ENTITY_STATE_ATTACKING`=4, `ENTITY_STATE_ATTACKED`=5, `ENTITY_STATE_DEAD`=6.
- Module entity-type constants: `ENTITY_TYPE_PLAYER`=0, `ENTITY_TYPE_ENEMY`=1, `ENTITY_TYPE_ICON`=2, `ENTITY_TYPE_NPC`=3, `ENTITY_TYPE_3D_SPRITE`=4.
- Module 3D-sprite constants: `SPRITE_3D_NONE`=0, `SPRITE_3D_HUMANOID`=1, `SPRITE_3D_TREE`=2, `SPRITE_3D_HOUSE`=3, `SPRITE_3D_PILLAR`=4, `SPRITE_3D_CUSTOM`=5.
- `Entity(name, type, position, size, sprite_data=None, sprite_left=None, sprite_right=None, start=None, stop=None, update=None, render=None, collision=None, is_8bit_sprite=False, sprite_3d_type=SPRITE_3D_NONE, sprite_3d_color=0x0000)`: Create an entity. The native class also exposes shorter constants such as `ENTITY_PLAYER` and `ENTITY_IDLE`.
- Writable attributes: `name`, `type`, `position`, `old_position`, `size`, `is_8bit`, `is_active`, `is_visible`, `is_player`, `direction`, `plane`, `state`, `start_position`, `end_position`, `move_timer`, `elapsed_move_timer`, `radius`, `speed`, `attack_timer`, `elapsed_attack_timer`, `strength`, `health`, `max_health`, `level`, `xp`, `health_regen`, `elapsed_health_regen`, `sprite_3d_type`, `sprite_rotation`, `sprite_scale`, `sprite_3d`, `sprite`, `sprite_left`, `sprite_right`, and `billboard_pose`.
- Methods: `has_3d_sprite()`, `has_changed_position()`, `update_3d_sprite_position()`, `set_3d_sprite_rotation(rotation)`, `set_3d_sprite_scale(scale)`, and `set_billboard(billboard, height=1.8)`.
- Setters are exposed for the writable attributes: `set_name`, `set_type`, `set_position`, `set_old_position`, `set_size`, `set_is_8bit`, `set_is_active`, `set_is_visible`, `set_is_player`, `set_direction`, `set_plane`, `set_state`, `set_start_position`, `set_end_position`, `set_move_timer`, `set_elapsed_move_timer`, `set_radius`, `set_speed`, `set_attack_timer`, `set_elapsed_attack_timer`, `set_strength`, `set_health`, `set_max_health`, `set_level`, `set_xp`, `set_health_regen`, `set_elapsed_health_regen`, `set_sprite_rotation`, `set_sprite_scale`, `set_sprite3d_type`, `set_sprite3d`, `set_sprite`, `set_sprite_left`, `set_sprite_right`, and `set_billboard_pose`. `position_set`, `direction_set`, and `plane_set` also accept `x, y, [z, integer]`.
- The constructor callbacks are not callable entity methods: bound `start`/`stop`/`update` methods receive `game`; plain functions receive `(entity, game)`. Bound `render` methods receive `(draw, game)` and plain functions receive `(entity, draw, game)`. Bound `collision` methods receive `(other, game)` and plain functions receive `(entity, other, game)`.

#### picoware-engine-game
- `Game(name, size, foreground_color=0xFFFF, background_color=0x0000, camera_context=None, start=None, stop=None, update=None, draw=None)`: Create a game. `camera_context` is an optional `Camera`; when omitted, the wrapper creates one. `draw` is an optional `Draw` instance, exposed via the read-only `draw` attribute.
- Writable attributes: `name`, `position`, `size`, `is_active`, `should_stop`, `foreground_color`, `background_color`, `camera`, `input`, and `current_level`; `draw` is read-only. `camera` is a `Camera`, while `camera_context` is only a constructor argument.
- Methods: `set_camera`, `set_input`, `level_add`, `level_remove` (removes and deletes the native level), `level_switch(index_or_name)`, `set_name`, `set_position`, `set_size`, `set_is_active`, `set_should_stop`, `set_foreground_color`, `set_background_color`, `set_current_level(level_or_none)`, and `level_exists(name)`. 
- Other: `MAX_LEVELS` is 10 and represents the maximum number of levels a game can have. `sound` is a `Sound` instance associated with the game (see `picoware-engine-sound`).
- Optional `start`, `stop`, and `update` callbacks are supported; bound methods receive no arguments and plain functions receive the `Game`. Starting, updating, rendering, and stopping are driven by `GameEngine`, not exposed as direct `Game` methods.

#### picoware-engine-level
- `Level(name, size, game, start=None, stop=None)`: Create a level associated with a `Game`. Bound `start`/`stop` callbacks receive no arguments; plain functions receive the `Level`.
- Writable attributes: `name`, `size`, and `clear_allowed`; `entity_count` and `scenery` are read-only. `scenery` returns the level's `Scenery` object. There is no exposed `entities` list.
- `entity_add(entity)`: Add and start an entity; the level marks it active.
- `entity_remove(entity)`: Stop and remove an entity. Non-player entities are deleted; player entities are managed externally.
- `clear()`: Stop all entities and delete non-player entities.
- Other methods: `get_entity(index)` (raises `ValueError` for an invalid index), `set_name`, `set_size`, `set_clear_allowed`, `set_light_direction(x, y, z)`, and `set_shadow_color(color)`.
- `render_3d_sprite(path or Sprite3D, player_pos (Vector), player_dir (Vector), view_height (float), clamp=False, wireframe=False, drawShadow=False)`: Render a file-backed or in-memory 3D sprite using the first player entity's position and direction.

#### picoware-engine-image
- `Image(size, is_8bit, data=None, path="", mask=None, psram_address=None, psram_mask_address=None)`: Store image dimensions, optional pixel data/path, and optional mask or PSRAM addresses. Pixel data, masks, and paths are copied into native-owned storage.
- Writable attribute: `size`; `set_size(size)` changes it, except for masked images whose size is fixed. 
- Methods: `open_storage(path, buffer_size=2048, buffer=None)` to set the image path for streaming from storage. Returns True on success.

#### picoware-engine-scenery
- `Scenery()`: Create an empty scenery container of (x, y) positions; no arguments. Items render automatically during level rendering, interleaved with entities by depth relative to the camera. Reach one via `level.scenery`.
- Attributes: `count` (read-only) - items currently added; 0 once freed or released.
- `add(x, y)`: Add a scenery item at (x, y). Returns True on success, False if the container is full or freed. Call `reserve` first to size the buffer.
- `reserve(count)`: Grow capacity to `count` items, preserving existing items. Returns True on success. Items live in PSRAM when PSRAM is enabled.
- `clear()`: Remove all items; capacity is preserved.
- `release()`: Free the backing storage and reset capacity and count.
- `set_draw(callback)`: Set the per-item draw callback; returns True. Bound methods receive `(index, draw, game, camera)`; plain functions receive `(scenery, index, draw, game, camera)`. Without a callback, items draw nothing.

#### picoware-engine-sound
- `Sound()`: Create a sound manager instance; no arguments.
- Methods: `play_wav(filename: str)`, `play_note(left_frequency: int, right_frequency: int, duration_ms: int)`, and `stop()`.
- `__del__()`: Release the native sound resources.

#### picoware-engine-sprite3d
- `SPRITE_HUMANOID` (0), `SPRITE_TREE` (1), `SPRITE_HOUSE` (2), `SPRITE_PILLAR` (3), `SPRITE_CUSTOM` (4): Constants for 3D sprite template types.
- `Sprite3D(psramAllowed=True, useStorage=False)`: Create an empty triangle mesh; this is not a billboard image. `psramAllowed` defaults to true when PSRAM is enabled. `useStorage` determines whether the sprite will be streamed from storage.
- Attributes: writable `position`, `rotation_y`, `scale_factor`, and `active`; read-only `type`, `triangle_count`, `has_texture`, `depth_sort_enabled`, and `MAX_TRIANGLES_PER_SPRITE`.
- Mesh methods: `add_triangle(x1, y1, z1, x2, y2, z2, x3, y3, z3, color=0x0000, wireframe=False)`, `get_triangle(index)`, `update_triangle(index, x1, y1, z1, x2, y2, z2, x3, y3, z3, color=0x0000, wireframe=False)`, `clear()`, `clear_triangles()`, and `reserve_triangles(count)`.
- Shape helpers: `create_humanoid`, `create_tree`, `create_house`, `create_pillar`, `create_wall`, `create_cube`, `create_cylinder`, `create_sphere`, and `create_triangular_prism`; `initialize_as_house`, `initialize_as_humanoid`, `initialize_as_pillar`, and `initialize_as_tree` initialize a template at a position.
- Other methods: `open_storage(path, buffer_size=2048, buffer=None)`, `set_depth_sort_enabled`, `set_position(position: Vector)`, `position_set(x, y, z)`, `set_rotation_y`, `set_scale`, `set_active`, `set_wireframe`, `share_storage_file(source)`, `share_texture(source)`, `from_path(path, wireframe=False)`, `from_uv_path(path)`, `from_texture_path(path, width, height)`, `get_texture(buffer)`, `get_triangle_uvs(index)`, `to_path(path)`, and `bake_transform()`.

#### picoware-engine-triangle3d
- `Triangle3D(x1=0.0, y1=0.0, z1=0.0, x2=0.0, y2=0.0, z2=0.0, x3=0.0, y3=0.0, z3=0.0, color=0x0000, wireframe=False)`: Create a triangle from three scalar-coordinate vertices.
- Writable attributes: `x1`, `y1`, `z1`, `x2`, `y2`, `z2`, `x3`, `y3`, `z3`, `color`, and `wireframe`.
- Methods: `get_center()` returns a `Vector`; `is_facing_camera(camera_pos)` checks orientation; `set_x1`, `set_y1`, `set_z1`, `set_x2`, `set_y2`, `set_z2`, `set_x3`, `set_y3`, `set_z3`, `set_color`, and `set_wireframe` update fields.

## Multiplayer
Picoware multiplayer service

HTTP API base: /picoware/api/<game>/
Each game name creates a separate lobby namespace.

GET /<game>/lobbies/<max_players>/<max_lobbies>/
  Lists open lobbies for that game. max_players must be positive; it filters to lobbies whose configured capacity is no greater than this value. Results are limited to max_lobbies; 0 returns an empty list.
  Response: {"lobbies": [lobby, ...]}

GET /<game>/lobby/get/<lobby_id>/
  Gets one lobby for that game.
  Returns 404 if it does not exist.

POST /<game>/lobby/create/
  JSON body: {"max_players": 2, "data": {}}
  max_players is required and must be a positive integer. data is optional and must be a JSON object if supplied.
  The service generates lobby_id. New lobbies start with no players; the creator must call join if they should count as a player.
  Returns 201 and the lobby object.

POST /<game>/lobby/join/
  JSON body: {"lobby_id": "<id>", "player_id": "<player>"}
  Both values must be non-empty strings (up to 100 characters).
  Joining the same player twice is idempotent. Returns 409 if the lobby is full, or 404 if it does not exist.

POST /<game>/lobby/remove/
  JSON body: {"lobby_id": "<id>", "player_id": "<player>"}
  Removes that player and returns the updated lobby. Removing an absent player is harmless. Empty lobbies remain available.

Lobby object:
  {
    "lobby_id": "...",
    "game": "...",
    "max_players": 2,
    "player_count": 1,
    "player_list": ["player-1"],
    "data": {}
  }

WebSocket relay:
  Connect to /ws/picoware/<game>/<lobby_id>/
  Clients with the same game and lobby_id share a room. Text and binary messages are forwarded unchanged to the other connections; the sender does not receive its own message. The relay does not interpret or persist messages, and it does not check whether an HTTP lobby exists.

Lobbies and player lists are stored in the server-side database. There is no lobby expiration, delete, or lobby-data update endpoint.
                
# Brief Examples

## Menu
```
_menu = None

def start(view_manager) -> bool:
    '''Start the App'''
    from picoware.gui.menu import Menu

    global _menu

    if not _menu:
        draw = view_manager.draw
        # set menu
        _menu = Menu(
            draw,  # draw instance
            "Menu Simple",  # title
            0,  # y position
            draw.size.y,  # height
            view_manager.foreground_color,  # text color
            view_manager.background_color,  # background color
            view_manager.selected_color,    # selected item color
            view_manager.foreground_color,  # border color
        )

        # add items
        _menu.add_item("First Item")
        _menu.add_item("Second Item")
        _menu.add_item("Third Item")

        # quick add 4-19
        for i in range(4, 20):
            _menu.add_item(f"Item {i}")

        _menu.set_selected(0)

    return True


def run(view_manager) -> None:
    '''Run the App'''
    from picoware.system.buttons import BUTTON_UP, BUTTON_DOWN, BUTTON_BACK

    button = view_manager.button

    if button == BUTTON_UP:
        _menu.scroll_up()
    elif button == BUTTON_DOWN:
        _menu.scroll_down()
    elif button == BUTTON_BACK:
        view_manager.back()


def stop(view_manager) -> None:
    '''Stop the App'''
    from gc import collect

    global _menu

    if _menu:
        del _menu
        _menu = None

    collect()
```    

## TextBox
```
_textbox = None


def start(view_manager):
    '''Start the app'''
    from picoware.gui.textbox import TextBox

    global _textbox

    if _textbox is None:
        draw = view_manager.draw
        _textbox = TextBox(draw, 0, draw.size.y)

        _textbox.set_text(
            "This is a textbox app example with word wrapping so that you can see how it works. It even has scrolling too! Enjoy using Picoware!"
        )

    return True


def run(view_manager):
    '''Run the app'''
    from picoware.system.buttons import BUTTON_UP, BUTTON_DOWN, BUTTON_BACK

    button = view_manager.button

    if button == BUTTON_UP:
        _textbox.scroll_up()
    elif button == BUTTON_DOWN:
        _textbox.scroll_down()
    elif button == BUTTON_BACK:
        view_manager.back()


def stop(view_manager):
    '''Stop the app'''
    from gc import collect

    global _textbox

    if _textbox:
        del _textbox
        _textbox = None

    collect()
```

## Keyboard
```
# picoware/apps/keyboard-simple.py


def __callback(result: str):
    '''Optional callback'''

    # do something with the result
    print(result)


def start(view_manager) -> bool:
    '''Start the app'''

    view_manager.input_manager.reset()  # reset input manager to clear any previous input state

    kb = view_manager.keyboard

    # optional set a callback
    kb.set_save_callback(__callback)

    # optionally set the initial text/response
    kb.response = ""

    # usually it waits to draw until input
    # so we force draw it first
    return kb.run(force=True)


def run(view_manager) -> None:
    '''Run the app'''
    from picoware.system.buttons import BUTTON_BACK

    button = view_manager.button
    kb = view_manager.keyboard

    if button == BUTTON_BACK or not kb.run():
        view_manager.back()
    elif kb.is_finished:
        result: str = kb.response
        print("Final result:", result)
        view_manager.back()


def stop(view_manager) -> None:
    '''Stop the app'''

    from gc import collect

    kb = view_manager.keyboard

    # reset for next use
    kb.reset()

    collect()
```

                
# JavaScript (MJS) Guide
[MJS](https://github.com/cesanta/mjs) is an embedded JavaScript engine which implements a strict subset of ES6 (JavaScript version 6). It is used in Picoware to allow users to execute JavaScript code/scripts on the device. It has known limitations, such as no `var`, only `let`, and others described [here](https://github.com/cesanta/mjs#restrictions).

Picoware users can write scripts and add them to the SD card (in `picoware/scripts/`) and they will appear in `Library` -> `Scripts`, and when clicked, they will be executed. The scripts can also be run from Python using the `JS` class (`picoware.system.js`) in a custom python app or the REPL. Unlike our python apps, these scripts do not have to have lifetime methods (`start()`, `run()`, `stop()`), and are executed in a single run. The scripts can use the built-in libraries (see below) to access the device's hardware and features.

## Globals

These functions and objects are available without any import.

### `log(message)`

Print a message to the debug console.

```javascript
log('Hello World');
```

### `JSON`

Standard JSON stringify/parse  --  see `tests/js-json.py`.

```javascript
JSON.stringify({name: 'test', value: 42});
JSON.parse('{"name":"test","value":42}');
```

## Libraries

All libraries are loaded via `import('name')`. The returned object
provides methods and properties for that library.

---

### time

`import('time')`  --  millisecond timing.

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `ticksMs()` | number | Milliseconds since boot |
| `ticksDiff(t1, t2)` | number | Difference between two tick values |
| `sleepMs(ms)` | void | Block for N milliseconds |

**Example** (`tests/js-time.py`):

```javascript
let time = import('time');
let ticks = time.ticksMs();
```

---

### math

`import('math')`  --  basic math functions.

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `floor(x)` | number | Round down |
| `ceil(x)` | number | Round up |
| `sqrt(x)` | number | Square root |
| `pow(x, y)` | number | Power |
| `sin(x)` | number | Sine (radians) |
| `cos(x)` | number | Cosine (radians) |
| `random()` | number | Random float [0, 1) |

**Example** (`tests/js-math.py`):

```javascript
let math = import('math');
let a = math.floor(3.7);
let b = math.ceil(3.2);
let c = math.sqrt(144);
let d = math.pow(2, 8);
let e = math.sin(0);
let f = math.cos(0);
```

---

### system

`import('system')`  --  board and runtime information.

**Properties** (read-only)

| Name | Type | Description |
|------|------|-------------|
| `boardId` | string | Board identifier |
| `boardName` | string | Board display name |
| `deviceName` | string | Device hostname |
| `freePsram` | number | Free PSRAM bytes |
| `freeHeap` | number | Free heap bytes |
| `freq` | number | CPU frequency (MHz) |
| `hasAudio` | boolean | Audio hardware present |
| `hasPsram` | boolean | PSRAM present |
| `hasSdCard` | boolean | SD card present |
| `hasTouch` | boolean | Touch screen present |
| `hasWifi` | boolean | WiFi hardware present |
| `isCircular` | boolean | Circular display |
| `freeFlash` | number | Free flash bytes |
| `totalFlash` | number | Total flash bytes |
| `totalHeap` | number | Total heap bytes |
| `totalPsram` | number | Total PSRAM bytes |
| `usedHeap` | number | Used heap bytes |
| `usedPsram` | number | Used PSRAM bytes |
| `version` | string | Firmware version |

**Methods**

| Name | Description |
|------|-------------|
| `softReset()` | Soft reset the device |
| `hardReset()` | Hard reset the device |
| `bootloaderMode()` | Reboot into bootloader |

**Example** (`tests/js-system.py`):

```javascript
let system = import('system');
log('Board: ' + system.boardName);
log('Free RAM: ' + system.freeHeap);
log('Has WiFi: ' + system.hasWifi);
```

---

### pin

`import('pin', pinNumber, direction, pull)`  --  GPIO pin control.

The `direction` is a string: `'IN'`, `'OUT'`, or `'OPEN_DRAIN'`.
The `pull` is a string: `'PULL_UP'` or `'PULL_DOWN'`.

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `on()` | void | Set pin high |
| `off()` | void | Set pin low |
| `high()` | void | Set pin high |
| `low()` | void | Set pin low |
| `toggle()` | void | Toggle pin state |
| `value([v])` | number | Get or set pin value |

**Example** (`tests/js-pin.py`):

```javascript
let time = import('time');
let pin = import('pin', 28, 'OUT');

pin.on();
time.sleepMs(100);
pin.value(); // 1

pin.off();
time.sleepMs(100);
pin.value(); // 0

pin.toggle();
pin.value(); // 1

pin.value(0);
pin.value(); // 0
```

---

### input

`import('input')`  --  button and keyboard input.

**Properties** (read-only)

| Name | Type | Description |
|------|------|-------------|
| `button` | number | Current button code |
| `battery` | number | Battery level |
| `wasCapitalized` | boolean | Shift was active |

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `buttonToChar(code)` | string | Map button code to character |
| `read()` | number | Blocking key read |
| `readNonBlocking()` | number | Non-blocking key read (-1 if none) |
| `reset()` | void | Reset input state |

**Example** (`tests/js-input.py`):

```javascript
let input = import('input');
let code = input.button;
let char = input.buttonToChar(code);
input.reset();
```

---

### storage

`import('storage')`  --  SD card file operations.

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `read(path)` | string | Read entire file |
| `readChunk(path, offset, size)` | string | Read file chunk |
| `size(path)` | number | File size in bytes |
| `write(path, data)` | boolean | Write data (string or ArrayBuffer) |

**Example** (`tests/js-storage.py`):

```javascript
let storage = import('storage');
let success = storage.write("test.txt", "Hello World");
let data = "";
if(success) {
    data = storage.read("test.txt");
}
```

---

### wifi

`import('wifi')`  --  WiFi connectivity.

**Properties** (read-only except `timeout`)

| Name | Type | Description |
|------|------|-------------|
| `deviceIp` | string | Assigned IP address |
| `lastError` | string | Last error message |
| `macAddress` | string | MAC address |
| `state` | number | 0=idle, 1=connecting, 2=connected, 3=issue, 4=timeout |
| `timeout` | number | Connection timeout (seconds), read/write |

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `connect(ssid, pass, staMode)` | boolean | Sync connect (blocks until done) |
| `connectAsync(ssid, pass, staMode)` | boolean | Start async connect in background thread |
| `disconnect()` | void | Disconnect from network |
| `isConnected()` | boolean | Check connection status |
| `reset()` | void | Reset WiFi configuration |
| `scan()` | array | Scan for networks |

**Sync connect** (`tests/js-wifi-connect.py`):

```javascript
let wifi = import('wifi');

if (wifi.connect('my-ssid', 'my-pass') && wifi.isConnected()) {
    log(' WiFi connected, mac address: ' + JSON.stringify(wifi.macAddress) + ', device_ip: ' + JSON.stringify(wifi.deviceIp));
}
else {
    if(wifi.state === 0) {
        log('Failed to connect to my-ssid, state is idle..');
    }
    else {
        log('Failed to connect to my-ssid, state: ' + JSON.stringify(wifi.state) + ', error: ' + JSON.stringify(wifi.lastError));
    }
    wifi.reset();
}
```

**Async connect** (`tests/js-wifi-connect-async.py`):

```javascript
// In start():
let wifi = import('wifi');
if (!wifi.connectAsync('my-ssid', 'my-pass')) {
    log('Failed to start wifi connection');
}
```

```javascript
// In run() (poll each frame):
let state = wifi.state;
if (state === 1) {
    // WIFI_STATE_CONNECTING
} else if (state === 2) {
    // WIFI_STATE_CONNECTED
    let info = JSON.stringify({ip: wifi.deviceIp, mac: wifi.macAddress});
    log('WiFi connected: ' + info);
} else if (state === 0) {
    // WIFI_STATE_IDLE
    log('Connection failed  --  state is idle');
} else {
    // WIFI_STATE_ISSUE (3) or WIFI_STATE_TIMEOUT (4)
    let info = JSON.stringify({state: wifi.state, error: wifi.lastError});
    log('Connection failed: ' + info);
}
```

---

### uart

`import('uart', uartId, txPin, rxPin, baudRate, timeout)`  --  serial
communication. All parameters are optional with defaults (id=0, tx=0,
rx=1, baud=115000, timeout=2000ms).

**Properties** (read-only)

| Name | Type | Description |
|------|------|-------------|
| `txPin` | number | TX pin number |
| `rxPin` | number | RX pin number |
| `baudRate` | number | Baud rate |
| `timeout` | number | Read timeout (ms) |
| `isSending` | boolean | Transmit in progress |
| `hasData` | boolean | Data available to read |

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `clear()` | void | Clear buffers |
| `flush()` | void | Wait for transmit completion |
| `println(data)` | void | Write string with newline |
| `write(data)` | void | Write raw data |
| `readLine()` | string | Read line |
| `readSerialLine()` | string | Read serial line |
| `readInto(buffer, length)` | number | Read bytes into array |

**Example** (`tests/js-uart.py`):

```javascript
let uart = import('uart');

// Properties
uart.txPin;
uart.rxPin;
uart.baudRate;
uart.timeout;

uart.clear();
uart.flush();

uart.println("Hello World");
uart.write("Bye\n");

if(uart.isSending) {
    log("Sending data..");
}

if(uart.hasData) {
    log(uart.readLine);
}

let arr = [];
let readCount = uart.readInto(arr, 2048);

for(let i = 0; i < readCount; i++) {
    log(JSON.stringify(arr[i]));
}
```

---

### draw

`import('draw')`  --  display drawing primitives.

Color values must be hex strings (`'#FF0000'`) or raw numbers. Default color is white (0xFFFF), default
background is black (0x0000).

Font sizes (optional last parameter): use `1` or omit for default.

**Methods**

| Name | Description |
|------|-------------|
| `clear([color])` | Clear screen |
| `pixel(x, y, [color])` | Draw a pixel |
| `line(x1, y1, x2, y2, [color])` | Draw a line |
| `rectangle(x, y, w, h, [color])` | Draw rectangle outline |
| `fillRectangle(x, y, w, h, [color])` | Draw filled rectangle |
| `fillRoundRectangle(x, y, w, h, r, [color])` | Rounded filled rect |
| `circle(cx, cy, r, [color])` | Draw circle outline |
| `fillCircle(cx, cy, r, [color])` | Draw filled circle |
| `triangle(x1, y1, x2, y2, x3, y3, [color])` | Draw triangle outline |
| `fillTriangle(x1, y1, x2, y2, x3, y3, [color])` | Draw filled triangle |
| `char(x, y, c, [color, fontSize])` | Draw a single character |
| `text(x, y, str, [color, fontSize])` | Draw a text string |
| `swap()` | Swap display buffers |

**Example** (`tests/js-app.py`):

```javascript
let draw = import('draw');
let time = import('time');
let math = import('math');

draw.clear();
draw.text(10, 10, 'JS Frame Rate Test');
draw.swap();
let frame = 0;
let lastTime = time.ticksMs();
function frameUpdate() {
    let t = time.ticksMs();
    let dt = time.ticksDiff(t, lastTime);
    lastTime = t;
    frame++;
    draw.clear();
    draw.text(10, 10, 'Frame: ' + JSON.stringify(frame));
    draw.text(10, 30, 'Time: ' + JSON.stringify(t));
    let fps = dt > 0 ? math.floor(1000 / dt) : 0;
    draw.text(10, 50, 'FPS: ' + JSON.stringify(fps));
    draw.swap();
}
```

---

### http

`import('http')`  --  HTTP client.

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `request(url, method, headers, payload, bufSize)` | string | Sync HTTP request |
| `requestStart(url, method, headers, payload)` | boolean | Start async request |
| `isFinished()` | boolean | Async request done |
| `getResponse(bufSize)` | string | Get async response |

**Sync request** (`tests/js-http-get.py`):

```javascript
let http = import('http'); let response = http.request("https://catfact.ninja/fact", "GET");
```

---

### audio

`import('audio')`  --  audio playback (MP3, WAV, and tone generation).

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `isPlaying()` | boolean | Whether audio is currently playing |
| `playMP3(filename)` | boolean | Play an MP3 file from SD card |
| `playWAV(filename)` | boolean | Play a WAV file from SD card |
| `playSound(soundObj)` | void | Play a tone (blocking) |
| `stop()` | void | Stop audio playback |

**Tone example** (`tests/js-audio.py`):

```javascript
let audio = import('audio');

if (audio.isPlaying()) {
    audio.stop();
}
audio.playSound({
    leftFrequency: "165",
    rightFrequency: "165",
    duration: "500"
});
```

**MP3 example** (`tests/js-audio-mp3.py`):

```javascript
let audio = import('audio');

if (audio.isPlaying()) {
    audio.stop();
}
if (audio.playMP3('test.mp3')) {
    let time = import("time");

    // check if interval has elapsed and fire callback
    function timerUpdate(timer) {
        let now = time.ticksMs();
        if (now - timer.lastFire >= timer.ms) {
            timer.callback(timer.index);
            timer.index++;
            timer.lastFire = now;
        }
    }

    function createTimer(ms, callback) {
        return {
            lastFire: time.ticksMs(),
            index: 0,
            ms: ms,
            callback: callback
        };
    }

    let Timer = {};
    Timer.setInterval = createTimer;

    let pollTimer = Timer.setInterval(1000, function(i) {
        if (audio.isPlaying()) {
            log("Audio is playing, index: " + JSON.stringify(i) + "\n");
        }
    });

    let start = time.ticksMs();
    while (time.ticksMs() - start < 10000) {
        timerUpdate(pollTimer);
    }

    audio.stop();
}
```

---

### bluetooth

`import('bluetooth')`  --  BLE central and peripheral operations.

**Properties** (read-only)

| Name | Type | Description |
|------|------|-------------|
| `macAddress` | string | Local MAC address |
| `connectedAddress` | string | Connected peer address |
| `isPairing` | boolean | Pairing in progress |
| `isScanning` | boolean | Scan in progress |
| `isConnected` | boolean | Connected as central |
| `isPeripheralConnected` | boolean | Connected as peripheral |
| `passkey` | number | Current passkey |
| `services` | array | Discovered services |
| `characteristics` | array | Discovered characteristics |

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `advertise(duration, [name])` | void | Start/stop advertising |
| `connect(type, addr, [timeout], [autoReconnect])` | boolean | Connect to a device |
| `decodeName(data)` | string | Decode device name from raw data |
| `decodeServices(data)` | array | Decode services from raw data |
| `disconnect([addr])` | void | Disconnect from a device |
| `discoverCharacteristics(connHandle, startHandle)` | void | Discover characteristics |
| `discoverServices()` | void | Discover services |
| `isDevicePaired(addr)` | boolean | Check if a device is paired |
| `isUartReady()` | boolean | UART service ready |
| `loadPairedDevices()` | void | Load paired device list |
| `onNotify(callback)` | void | Register notify callback |
| `onScan(callback)` | void | Register scan result callback |
| `onWrite(callback)` | void | Register write callback |
| `pair()` | void | Start pairing |
| `passkeyReply(accept, [passkey])` | void | Reply to passkey request |
| `read(connHandle)` | string | Read data from connection |
| `register()` | void | Register BLE service |
| `removePairedDevice(addr)` | void | Remove a paired device |
| `savePairedDevice(addr, [name])` | void | Save a paired device |
| `scan([duration], [interval], [window], [active])` | void | Start BLE scan |
| `scanForUartDevices([callback], [timeout])` | void | Scan for UART devices |
| `scanStop()` | void | Stop scanning |
| `send(data)` | void | Send data over UART |
| `startPeripheral([name], [interval])` | void | Start peripheral mode |
| `stopPeripheral()` | void | Stop peripheral mode |
| `subscribe(connHandle, [enable])` | void | Subscribe to notifications |
| `write(data, [connHandle], [response])` | void | Write data to connection |

**Example** (`tests/js-bluetooth.py`):

```javascript
let bt = import('bluetooth');

// Properties
bt.macAddress;
bt.connectedAddress;
bt.isPairing;
bt.isScanning;
bt.isConnected;
bt.isPeripheralConnected;
bt.passkey;
bt.services;
bt.characteristics;

// Methods
bt.register();
bt.isUartReady();
bt.stopPeripheral();
bt.scanStop();

// Start peripheral
bt.startPeripheral();

// Send test data
bt.send('hello');

// Advertise
bt.advertise(500000);
bt.advertise(null);

// Pairing
bt.loadPairedDevices();
bt.isDevicePaired('00:00:00:00:00:00');
bt.savePairedDevice('AA:BB:CC:DD:EE:FF', 'TestDevice');
bt.removePairedDevice('AA:BB:CC:DD:EE:FF');

// Callbacks
bt.onWrite(function(data) { log('Received: ' + data); });
bt.onNotify(function(data) { log('Notified: ' + data); });
bt.onScan(function(addrType, addr, name, rssi) { log('Found: ' + name); });

bt.scan(2000);
```

---

### buttons

`import('buttons')`  --  button code constants. Use these constants to identify
buttons from `input.button`.

**Properties** (read-only constants)

| Name | Value | Description |
|------|-------|-------------|
| `BUTTON_NONE` | -1 | No button pressed |
| `BUTTON_UART` | -2 | UART input |
| `BUTTON_PICO_CALC` | -3 | PicoCalc keyboard |
| `BUTTON_UP` | 0 | D-pad up |
| `BUTTON_DOWN` | 1 | D-pad down |
| `BUTTON_RIGHT` | 2 | D-pad right |
| `BUTTON_LEFT` | 3 | D-pad left |
| `BUTTON_CENTER` / `BUTTON_OK` | 4 | Center/OK |
| `BUTTON_BACK` | 5 | Back |
| `BUTTON_START` | 6 | Start |
| `BUTTON_A` - `BUTTON_Z` | 7-32 | Letter keys |
| `BUTTON_0` - `BUTTON_9` | 33-42 | Number keys |
| `BUTTON_SPACE` | 43 | Space |
| `BUTTON_ENTER` | 74 | Enter |
| `BUTTON_BACKSPACE` | 73 | Backspace |
| `BUTTON_SHIFT` | 75 | Shift |
| `BUTTON_ESCAPE` | 77 | Escape |
| `BUTTON_TAB` | 82 | Tab |
| `BUTTON_F1` - `BUTTON_F10` | 87-96 | Function keys |

Also includes symbols (`BUTTON_EXCLAMATION`, `BUTTON_AT`, `BUTTON_HASH`, etc.),
modifiers (`BUTTON_CONTROL`, `BUTTON_ALT`, `BUTTON_CAPS_LOCK`, `BUTTON_DELETE`,
`BUTTON_HOME`, `BUTTON_END`), and keyboard modifiers (`KEY_MOD_ALT`,
`KEY_MOD_SHL`, `KEY_MOD_SHR`, `KEY_MOD_SYM`).

**Example**:

```javascript
let btns = import('buttons');
let input = import('input');

if (input.button === btns.BUTTON_A) {
    log('A pressed');
}
if (input.button === btns.BUTTON_ENTER) {
    log('Enter pressed');
}
```

---

### psram

`import('psram')`  --  PSRAM (pseudo-static RAM) direct memory access.

**Properties** (read-only)

| Name | Type | Description |
|------|------|-------------|
| `freeHeapSize` | number | Free heap bytes |
| `nextFreeAddr` | number | Next free address |
| `totalHeapSize` | number | Total heap bytes |
| `usedHeapSize` | number | Used heap bytes |

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `isReady()` | boolean | PSRAM initialized |
| `size()` | number | PSRAM size in bytes |
| `test()` | boolean | Run self-test |
| `read8(addr)` | number | Read 8-bit value |
| `read16(addr)` | number | Read 16-bit value |
| `read32(addr)` | number | Read 32-bit value |
| `read(addr, length)` | string | Read bytes |
| `read32Bulk(addr, buffer)` | number | Bulk read 32-bit values |
| `write8(addr, value)` | void | Write 8-bit value |
| `write16(addr, value)` | void | Write 16-bit value |
| `write32(addr, value)` | void | Write 32-bit value |
| `write(addr, data)` | void | Write string or binary data |
| `write32Bulk(addr, data)` | number | Bulk write 32-bit values |
| `fill(addr, value, length)` | void | Fill memory region |
| `memset(addr, value, length)` | void | Alias for fill |
| `copy(src, dst, length)` | void | Copy within PSRAM |
| `memcpy(dst, src, length)` | void | Alias for copy |
| `malloc(data)` | object | Allocate and store data |
| `allocObject(data)` | object | Allocate and store an object |
| `collect()` | void | Garbage collect |
| `getNextFree()` | number | Get next free address |
| `memFree()` | void | Free all allocations |

Addresses and values accept hex strings (`'0x00'`, `'0x42'`) or numbers.

**Example** (`tests/js-psram.py`):

```javascript
let psram = import('psram');

// Properties
psram.freeHeapSize;
psram.nextFreeAddr;
psram.totalHeapSize;
psram.usedHeapSize;

// Status
psram.isReady();
psram.size();
psram.test();

// Read/write 8-bit
psram.write8('0x00', '0x42');
psram.read8("0x00");

// Read/write 16-bit
psram.write16('0x04', '0x1234');
psram.read16("0x04");

// Read/write 32-bit
psram.write32('0x08', '0xDEADBEEF');
psram.read32("0x08");

// Fill
psram.fill('0x64', '0xFF', '0x10');
psram.read8("0x64");

// Memset
psram.memset('0xC8', '0xAA', '0x08');
psram.read8("0xC8");

// Copy within PSRAM
psram.write32('0x12C', '0xCAFEBABE');
psram.copy('0x12C', '0x190', '0x04');
psram.read32("0x190");

// Memcpy
psram.write32('0x1F4', '0x12345678');
psram.memcpy('0x258', '0x1F4', '0x04');
psram.read32("0x258");

// Memory management
psram.memFree();
psram.getNextFree();

// String write/read
psram.write('0x3E8', 'Hello PSRAM');
psram.read("0x3E8", 11);

// Allocate objects
psram.malloc('test data');
psram.allocObject(42);

psram.collect();
```

---

### settings

`import('settings')`  --  read device settings from `picoware/settings/picoware.json`
on the SD card.

**Properties** (read-only)

| Name | Type | Description |
|------|------|-------------|
| `darkMode` | boolean | Dark mode enabled |
| `debug` | boolean | Debug mode enabled |
| `deepseekApiKey` | string | DeepSeek API key |
| `exitButton` | string | Exit button preference |
| `gmtOffset` | number | GMT timezone offset |
| `lvglMode` | boolean | LVGL rendering mode |
| `onscreenKeyboard` | boolean | On-screen keyboard enabled |
| `openaiApiKey` | string | OpenAI API key |
| `serverSettings` | object | Server config (`{username, password}`) |
| `themeColor` | string | UI theme color |
| `usbStream` | boolean | USB streaming enabled |
| `wifiSettings` | object | WiFi config (`{ssid, password}`) |

**Example** (`tests/js-settings.py`):

```javascript
let settings = import('settings');

log('Dark mode: ' + settings.darkMode);
log('Theme color: ' + settings.themeColor);

let wifi = settings.wifiSettings;
log('SSID: ' + wifi.ssid);

let server = settings.serverSettings;
log('Server user: ' + server.username);
```

---

### websocket

`import('websocket')`  --  WebSocket client.

**Methods**

| Name | Returns | Description |
|------|---------|-------------|
| `start(url, port)` | boolean | Open WebSocket connection |
| `stop()` | boolean | Close connection |
| `isConnected()` | boolean | Connection status |
| `send(message)` | boolean | Send a text message |
| `getResponse([bufSize])` | string | Receive a message (null if none) |

**Example** (`tests/js-websocket.py`):

```javascript
let time = import('time');
let websocket = import('websocket');
let draw = import('draw');

let timeout = 5000;
let now = time.ticksMs();
let received = false;

if(!websocket.start('wss://echo.websocket.org', 443)) {
    draw.clear();
    draw.text(0, 10, 'Failed to start websocket connection.');
    draw.swap();
} else {
    while(!websocket.isConnected() && time.ticksMs() - now < timeout) {
        draw.clear();
        draw.text(0, 10, 'Connecting to websocket..');
        draw.swap();
    }

    if(websocket.isConnected()) {
        draw.clear();
        draw.text(0, 10, 'Connected');
        draw.text(0, 20, 'Sending hello..');
        draw.swap();

        if(websocket.send('Hello, WebSocket!')) {
            draw.clear();
            draw.text(0, 10, 'Sent hello');
            draw.swap();

            now = time.ticksMs();
            while(time.ticksMs() - now < timeout) {
                let resp = websocket.getResponse(64);
                if(resp !== null) {
                    draw.clear();
                    draw.text(0, 10, 'Received: ' + JSON.stringify(resp));
                    draw.swap();
                    received = true;
                    break;
                }
                draw.clear();
                draw.text(0, 10, 'Waiting for response..');
                draw.swap();
            }

            if(!received) {
                draw.clear();
                draw.text(0, 10, 'Failed to receive response');
                draw.swap();
            }
        } else {
            draw.clear();
            draw.text(0, 10, 'Failed to send websocket message');
            draw.swap();
        }
    } else {
        draw.clear();
        draw.text(0, 10, 'Connection timed out.. failed to connect.');
        draw.swap();
    }

    websocket.stop();
}
```

---

### Array and String

Arrays and strings are native MJS types with standard methods.

**Array**

| Method | Description |
|--------|-------------|
| `push(...items)` | Append items, returns new length |
| `splice(start, count)` | Remove and return items |
| `length` | Array length (property) |

**Example** (`tests/js-array.py`):

```javascript
let arr = [1, 2, 3];
let len = arr.push(4, 5);
let first = arr[0];
let third = arr[2];
let spliced = arr.splice(1, 2);
```

**String**

| Method | Description |
|--------|-------------|
| `length` | String length (property) |
| `slice(start, end)` | Extract substring |
| `indexOf(substr)` | Find substring position |
| `charCodeAt(pos)` | Get character code |

**Example** (`tests/js-string.py`):

```javascript
let s = 'Hello World';
let len = s.length;
let sl = s.slice(0, 5);
let idx = s.indexOf('World');
let code = s.charCodeAt(0);
let char = s[6];
```

---

## Running JavaScript

### From Python (test files)

Use the `JS` class from `picoware.system.js`:

```python
from picoware.system.js import JS

js = JS()
result = js.run("let math = import('math'); math.sqrt(144);")
print(result)  # 12.0

del js
```

### From a file on SD card

Use `js.exec()` instead of `js.run()`:

```python
js = JS()
result = js.exec('scripts/test.js')
del js
```

The file loader is only available on boards with SD card support.