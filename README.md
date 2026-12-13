## Picoware
Open-source custom firmware for PicoCalc, Cardputer ADV, Flipper Zero, POOM, and other ESP32/Raspberry Pi Pico devices.

![Picoware Demo](./images/desktop-animation.gif)

### Features
- [Desktop Companion App](./app/README.md) with USB Video Stream and App Store
- [Desktop Simulator](./guides/Simulator.md) (runs Picoware on Mac/Linux with SDL2 and native Picoware C modules)
- [Pico Scene Studio](./guides/SceneStudio.md) (create and package 2D and 3D games on Linux, macOS and Windows)
- On-Device Code Editor (PicoIDE)
- On-Device REPL
- On-Device App Store for installing community built apps and scripts
- File Manager
- OTA Updates
- UF2 Bootloader (PicoCalc only)
- MP3/WAV Player
- JPEG/BMP Viewer
- WiFi (scanning, captive portal, and more)
- Email support (sending and receiving emails)
- Bluetooth (scanning, BLE operations, and more)
- Gameboy Emulator (GameBoy and GameBoy Color)
- Games (2048, Tetris, Pico Bomber, and more) and multiplayer support (Ghouls, Free Roam, FlipWorld, and more)
- [Game Engine](https://github.com/pico-game-engine/pico-game-engine/tree/dev) with 3D graphics support (PicoCity, RacingV1, and more)
- Screensavers (Yin-Yang, Floating Orbs, Nostromo, Matrix Rain, and more)
- Social Media Network (FlipSocial)
- On-Device AI Agent with MCP Support
- Desktop animations
- AutoComplete for keyboard input
- Multi-core support
- PSRAM support
- Javascript interpreter for running custom JavaScript code
- MMBasic interpreter for running BASIC programs
- DuckyScript Interpreter for automated keyboard input
- Infrared (IR) transmission and reception
- C interpreter for running C code
- Video Player (MJPEG)
- [Extended UART support](./guides/FlipperZero.md) (WiFi and WebSocket access through UART)
- ZipFile support (read/compress/decompress archives)

### Resources
- [API Documentation](https://www.jblanked.com/picoware/api-docs/)
- [Online Flasher](https://www.jblanked.com/picoware/flash/)
- [Installation Guide](./guides/Installation.md)
- [Contributing Guide](./guides/CONTRIBUTING.md)
- [App Guide](./guides/Apps.md)

## Connect Online
- Discord: https://discord.gg/vhSRPdvvc9
- YouTube: https://www.youtube.com/@jblanked
- Instagram: https://www.instagram.com/jblanked
- Other: https://www.jblanked.com/social/

### Supported boards
- [PicoCalc Kit](https://www.clockworkpi.com/product-page/picocalc)
- [M5Stack Cardputer ADV](https://shop.m5stack.com/products/m5stack-cardputer-adv-version-esp32-s3)
- [Flipper Zero](https://flipper.net/products/flipper-zero)
- [Waveshare RP2350 1.28inch Round Touch LCD](https://www.waveshare.com/rp2350-touch-lcd-1.28.htm?sku=29075)
- [Waveshare RP2350 1.43inch AMOLED Display Development Board](https://www.waveshare.com/rp2350-touch-amoled-1.43.htm?sku=30737)
- [Waveshare RP2350 1.69inch Touch LCD](https://www.waveshare.com/rp2350-touch-lcd-1.69.htm)
- [Waveshare RP2350 3.49inch Touch LCD](https://www.waveshare.com/rp2350-touch-lcd-3.49.htm?sku=32775)
- [Elecrow CrowPanel 10.1 inch](https://www.elecrow.com/crowpanel-advanced-10-1inch-esp32-p4-hmi-ai-display-1024x600-ips-touch-screen-wifi-6.html?idd=5)
- [Marauder Pancake (ESP32-C5)](https://github.com/jblanked/Picoware/tree/main/guides/Pancake.md)
- [Waveshare ESP32-C5 3.5inch Touch LCD](https://github.com/jblanked/Picoware/tree/main/guides/WaveshareC5.md)
- [Waveshare ESP32 2.06inch Touch Watch](https://www.waveshare.com/esp32-s3-touch-amoled-2.06.htm)
- [Waveshare ESP32-C6 2.06inch Touch Watch](https://www.waveshare.com/esp32-c6-touch-amoled-2.06.htm)
- [PicoDuo](https://github.com/jblanked/PicoDuo)
- [POOM](https://poom.stellar-iot.com)

### Related Videos
- JBlanked (PicoCalc Playlist): [https://www.youtube.com/playlist?list=PLSRet1BCVgXhDNONa1T-1OIDoSibsF_ey](https://www.youtube.com/playlist?list=PLSRet1BCVgXhDNONa1T-1OIDoSibsF_ey)
- A collection of video tutorials for Picoware: https://github.com/jblanked/Picoware/tree/main/guides/Tutorials.md

## Screenshots

These screens were captured in the [Picoware simulator](./guides/Simulator.md). Wireless scans use virtual devices. Networked apps use offline examples, including sample aircraft positions, weather, and social posts.

### Interface

| Desktop | Library menu |
| --- | --- |
| ![The Picoware wordmark inside an animated circle beneath the status bar](./images/screenshots/desktop.png)<br>The home screen animates the Picoware logo beneath the battery and wireless indicators. | ![Library with Applications highlighted above Bluetooth, Infrared, and Settings](./images/screenshots/menu.png)<br>The Library groups apps and system tools into categories you can open with the keyboard. |

| Loading | Alert |
| --- | --- |
| ![Circular spinner beneath the word Scanning with elapsed time at the bottom](./images/screenshots/loading.png)<br>A spinner and elapsed timer show that a scan is in progress. | ![Dialog asking the user to select a .gb or .gbc file](./images/screenshots/alert.png)<br>The Game Boy file prompt tells you which ROM extensions the emulator accepts. |

### Utilities

| PicoIDE | File Browser |
| --- | --- |
| ![Python code in the editor with syntax highlighting and the file name on the status line](./images/screenshots/picoide.png)<br>PicoIDE highlights Python syntax while you edit a script on the SD card. | ![Two directory panes listing game folders, scripts, and file sizes](./images/screenshots/files.png)<br>The File Browser shows two folders side by side so you can select, copy, or move files. |

| Wi-Fi scanner | Bluetooth LE scanner |
| --- | --- |
| ![Picoware-Sim and Guest access points listed with signal levels](./images/screenshots/wifi.png)<br>The Wi-Fi scanner lists nearby networks and their signal strengths. | ![BLE scan results with Picoware-Chat highlighted](./images/screenshots/bluetooth.png)<br>The Bluetooth LE scanner displays advertised device names and received signal strength. |

| FlipSocial | Infrared |
| --- | --- |
| ![Sample feed post from demo with flip and comment controls](./images/screenshots/flipsocial.png)<br>FlipSocial shows a sample post with controls to flip it or read its comments. | <img src="./images/screenshots/infrared.png" alt="Flipper Zero display prompting the user to point a remote and press a key" width="256"><br>The infrared receiver on the Flipper Zero waits for a remote button press and counts down the capture window. |

### Games and screensavers

| Tetris | PicoGTA |
| --- | --- |
| ![Falling red piece above a stack of colored blocks with a next-piece preview](./images/screenshots/tetris.png)<br>Tetris shows the next piece while you rotate and stack blocks to clear lines. | ![Third-person view of a car at a road junction with traffic and a minimap](./images/screenshots/picogta.png)<br>PicoGTA puts you behind the wheel with traffic on the road and a minimap in the corner. |

| Floating Orbs | Nostromo |
| --- | --- |
| ![Colored circles and highlights scattered across a black background](./images/screenshots/orbs.png)<br>Floating Orbs fills the screen with drifting, multicolored bubbles. | ![Retro spacecraft terminal showing a system bootstrap sequence](./images/screenshots/nostromo.png)<br>Nostromo cycles through spacecraft terminal displays, including this system bootstrap sequence. |

### App catalog

Expand a category to see the rest of the built-in views, SD apps, games, screensavers, and bundled programs.

<details>
<summary>Launchers and built-in apps (11)</summary>

| Picoware Agent | App Store |
| --- | --- |
| ![Picoware Agent screen](./images/screenshots/apps/builtin-applications-agent.png)<br>The Agent opens with Chat selected and shortcuts to saved sessions, the app creator, and device management. | ![App Store screen](./images/screenshots/apps/builtin-applications-app-store.png)<br>The App Store lets you browse by language, update installed apps, or submit an app. |

| Applications | C launcher |
| --- | --- |
| ![Applications screen](./images/screenshots/apps/builtin-applications-applications.png)<br>The Applications menu groups built-in tools, games, and launchers for SD card programs. | ![C launcher screen](./images/screenshots/apps/builtin-applications-c.png)<br>The C launcher lists the hello and storage examples on the SD card. |

| Custom apps | Game Boy |
| --- | --- |
| ![Custom apps screen](./images/screenshots/apps/builtin-applications-custom.png)<br>The Custom menu lists Python apps installed on the SD card. | ![Game Boy screen](./images/screenshots/apps/builtin-applications-games-gameboy.png)<br>The emulator lists the keys mapped to Game Boy controls before you choose a ROM. |

| Games launcher | Ghouls |
| --- | --- |
| ![Games launcher screen](./images/screenshots/apps/builtin-applications-games-games.png)<br>The Games menu combines built-in games with titles installed on the SD card. | ![Ghouls screen](./images/screenshots/apps/builtin-applications-games-ghouls.png)<br>Ghouls opens with a welcome prompt over its game world. |

| JavaScript launcher | MMBasic launcher |
| --- | --- |
| ![JavaScript launcher screen](./images/screenshots/apps/builtin-applications-javascript.png)<br>The JavaScript launcher lists the four bundled scripts. | ![MMBasic launcher screen](./images/screenshots/apps/builtin-applications-mmbasic.png)<br>The MMBasic launcher offers the clock program on the SD card. |

| Screensaver launcher |
| --- |
| ![Screensaver launcher screen](./images/screenshots/apps/builtin-applications-screensavers.png)<br>The Screensavers menu lists the installed animations in alphabetical order. |

</details>

<details>
<summary>Bluetooth (6)</summary>

| BLE Advertise | BLE Beacon |
| --- | --- |
| ![BLE Advertise screen](./images/screenshots/apps/builtin-bluetooth-advertise.png)<br>BLE Advertise shows the peripheral name, broadcast status, and a connected virtual peer. | ![BLE Beacon screen](./images/screenshots/apps/builtin-bluetooth-beacon.png)<br>The beacon view shows its advertising interval and counts the beacons it sends. |

| Bluetooth | BLE Pair |
| --- | --- |
| ![Bluetooth screen](./images/screenshots/apps/builtin-bluetooth-bluetooth.png)<br>The Bluetooth menu groups discovery, pairing, chat, and signal monitoring. | ![BLE Pair screen](./images/screenshots/apps/builtin-bluetooth-pair.png)<br>Pair Device lists virtual peripherals and their signal strengths so you can select a peer. |

| BLE RSSI Monitor | BLE UART Chat |
| --- | --- |
| ![BLE RSSI Monitor screen](./images/screenshots/apps/builtin-bluetooth-rssi-monitor.png)<br>The RSSI monitor compares the signal levels of three virtual Bluetooth devices. | ![BLE UART Chat screen](./images/screenshots/apps/builtin-bluetooth-uart-chat.png)<br>UART Chat lets you choose whether to connect to a peer or wait for one. |

</details>

<details>
<summary>Settings and system (6)</summary>

| Notifications | Settings |
| --- | --- |
| ![Notifications screen](./images/screenshots/apps/builtin-notifications.png)<br>Notification cards collect notices, social activity, weather, and email status on one screen. | ![Settings screen](./images/screenshots/apps/builtin-settings.png)<br>Settings lists display preferences, button assignments, and service configuration. |

| About | System |
| --- | --- |
| ![About screen](./images/screenshots/apps/builtin-system-about.png)<br>About identifies the firmware version and credits the project. | ![System screen](./images/screenshots/apps/builtin-system-system.png)<br>The System menu groups updates, board information, and power controls. |

| System Info | Firmware Update |
| --- | --- |
| ![System Info screen](./images/screenshots/apps/builtin-system-system-info.png)<br>System Info reports the board, clock frequency, memory usage, and battery level. | ![Firmware Update screen](./images/screenshots/apps/builtin-system-update.png)<br>The update screen reports the installed firmware version after checking the simulator’s update data. |

</details>

<details>
<summary>USB (5)</summary>

| USB Keyboard | USB Media Keys |
| --- | --- |
| ![USB Keyboard screen](./images/screenshots/apps/builtin-usb-keyboard.png)<br>USB Keyboard waits for a keypress. | ![USB Media Keys screen](./images/screenshots/apps/builtin-usb-media-keys.png)<br>Media Keys maps the directional buttons to volume and track controls. |

| USB Numpad | USB Payload |
| --- | --- |
| ![USB Numpad screen](./images/screenshots/apps/builtin-usb-numpad.png)<br>The numpad shows the keys for entering digits and arithmetic operators. | ![USB Payload screen](./images/screenshots/apps/builtin-usb-payload.png)<br>The USB Payload file picker opens the SD card directory for saved scripts. |

| USB |
| --- |
| ![USB screen](./images/screenshots/apps/builtin-usb-usb.png)<br>The USB menu offers keyboard, numpad, media key, and script modes. |

</details>

<details>
<summary>Utilities (6)</summary>

| Email | ESP Flasher |
| --- | --- |
| ![Email screen](./images/screenshots/apps/builtin-utilities-email.png)<br>The Email menu offers inbox, compose, and account settings. | ![ESP Flasher screen](./images/screenshots/apps/builtin-utilities-espflasher.png)<br>ESP Flasher opens a file picker for selecting firmware from storage. |

| Python REPL | Serial Terminal |
| --- | --- |
| ![Python REPL screen](./images/screenshots/apps/builtin-utilities-repl.png)<br>The Python REPL evaluates a multiplication and prints 42. | ![Serial Terminal screen](./images/screenshots/apps/builtin-utilities-serial.png)<br>Serial Terminal shows the baud rate and GPIO pins for a UART connection. |

| SSH Client | Utilities |
| --- | --- |
| ![SSH Client screen](./images/screenshots/apps/builtin-utilities-ssh.png)<br>The SSH client lets you set the host, port, and login before connecting. | ![Utilities screen](./images/screenshots/apps/builtin-utilities-utilities.png)<br>The Utilities menu groups the file manager, editors, terminals, and email. |

</details>

<details>
<summary>Wi-Fi (7)</summary>

| Wi-Fi Connect | Wi-Fi Password |
| --- | --- |
| ![Wi-Fi Connect screen](./images/screenshots/apps/builtin-wifi-connect.png)<br>Wi-Fi Connect shows the selected network and the key to connect to it. | ![Wi-Fi Password screen](./images/screenshots/apps/builtin-wifi-password.png)<br>The on-screen keyboard opens an empty password field for the selected network. |

| Wi-Fi RSSI Monitor | Wi-Fi Server |
| --- | --- |
| ![Wi-Fi RSSI Monitor screen](./images/screenshots/apps/builtin-wifi-rssi-monitor.png)<br>Signal bars compare the strength of two simulated Wi-Fi networks. | ![Wi-Fi Server screen](./images/screenshots/apps/builtin-wifi-server.png)<br>The Server menu offers controls to edit or start the Wi-Fi server. |

| Wi-Fi Settings | Wi-Fi SSID |
| --- | --- |
| ![Wi-Fi Settings screen](./images/screenshots/apps/builtin-wifi-settings.png)<br>Wi-Fi Settings groups network information with shortcuts to change the SSID and password. | ![Wi-Fi SSID screen](./images/screenshots/apps/builtin-wifi-ssid.png)<br>The keyboard lets you edit the network name used for Wi-Fi connections. |

| Wi-Fi |
| --- |
| ![Wi-Fi screen](./images/screenshots/apps/builtin-wifi-wifi.png)<br>The Wi-Fi menu links to connection settings, scans, signal monitoring, and the server. |

</details>

<details>
<summary>SD apps (48)</summary>

| ADS-B Radar | CADV-Earthreader |
| --- | --- |
| ![ADS-B Radar screen](./images/screenshots/apps/sd-adsb-radar.png)<br>The radar plots two sample aircraft within a 25 km radius. | ![CADV-Earthreader screen](./images/screenshots/apps/sd-cadv-earthreader.png)<br>Earthreader prompts for dry and wet calibration values before displaying soil moisture. |

| CCTV | CSI Radar |
| --- | --- |
| ![CCTV screen](./images/screenshots/apps/sd-cctv.png)<br>CCTV Viewer shows the selected example camera URL while it waits for a stream. | ![CSI Radar screen](./images/screenshots/apps/sd-csiradar.png)<br>CSI Radar shows its twelve-subcarrier display while waiting for Wi-Fi frames. |

| Calculator | DHT11 Sensor |
| --- | --- |
| ![Calculator screen](./images/screenshots/apps/sd-calculator.png)<br>The calculator keypad sits below the result of multiplying six by seven. | ![DHT11 Sensor screen](./images/screenshots/apps/sd-dht11-sensor-read.png)<br>The DHT11 display reserves separate fields for temperature and humidity while the sensor driver is unavailable. |

| Dustline | Forecast |
| --- | --- |
| ![Dustline screen](./images/screenshots/apps/sd-dustline.png)<br>Dustline introduces its wasteland setting, character stats, and movement controls. | ![Forecast screen](./images/screenshots/apps/sd-forecast.png)<br>Forecast opens to saved locations with options to add a place or change settings. |

| GPS | GitHub Downloader |
| --- | --- |
| ![GPS screen](./images/screenshots/apps/sd-gps.png)<br>The location lookup displays Berlin and its coordinates from a sample IP lookup. | ![GitHub Downloader screen](./images/screenshots/apps/sd-github-downloader.png)<br>GitHub Downloader prompts for the GitHub author whose files you want to browse. |

| Graph | Graph3D |
| --- | --- |
| ![Graph screen](./images/screenshots/apps/sd-graph.png)<br>Graph plots the entered function against the horizontal and vertical axes. | ![Graph3D screen](./images/screenshots/apps/sd-graph3d.png)<br>Graph3D renders a sine-and-cosine surface on a labeled three-dimensional grid. |

| Grocery Companion | INMP441 |
| --- | --- |
| ![Grocery Companion screen](./images/screenshots/apps/sd-grocerycompanion.png)<br>Grocery Companion opens with contextual help and shortcuts for lists, prices, and items at home. | ![INMP441 screen](./images/screenshots/apps/sd-inmp441.png)<br>The microphone setup screen lists the power and signal connections for an INMP441. |

| JB-News | Lathe Calculator |
| --- | --- |
| ![JB-News screen](./images/screenshots/apps/sd-jb-news.png)<br>JB-News lets you open the news reader or change its source and offset. | ![Lathe Calculator screen](./images/screenshots/apps/sd-lathecalc.png)<br>Lathe Calculator shows spindle speed and feed for the selected material and tool. |

| MicroBrowser | Observeagotchi |
| --- | --- |
| ![MicroBrowser screen](./images/screenshots/apps/sd-microbrowser.png)<br>MicroBrowser offers web search, URL entry, and an RSS reader. | ![Observeagotchi screen](./images/screenshots/apps/sd-observeagotchi.png)<br>Observeagotchi displays the creature’s mood, energy, and wireless observations. |

| Onoso: The Great War | PiBrowser |
| --- | --- |
| ![Onoso: The Great War screen](./images/screenshots/apps/sd-onosotgw.png)<br>Onoso opens a text command prompt with the mission objective, position, and supplies. | ![PiBrowser screen](./images/screenshots/apps/sd-pibrowser.png)<br>PiBrowser’s home page offers an address bar, web search, and a directory of 1990s sites. |

| PicoCAD | Simple RPN |
| --- | --- |
| ![PicoCAD screen](./images/screenshots/apps/sd-picocad.png)<br>PicoCAD offers a workspace and commands to add parts, save a model, or start a scene. | ![Simple RPN screen](./images/screenshots/apps/sd-simplerpn.png)<br>Simple RPN displays a four-level stack above its calculator keypad. |

| SongPad | Sprite3D Editor |
| --- | --- |
| ![SongPad screen](./images/screenshots/apps/sd-songpad.png)<br>SongPad’s empty library offers to start a song or load examples from Settings. | ![Sprite3D Editor screen](./images/screenshots/apps/sd-sprite3d-editor.png)<br>The Sprite3D editor opens a blank workspace with menus for creating or opening a model. |

| Telegram | VibesMP |
| --- | --- |
| ![Telegram screen](./images/screenshots/apps/sd-telegram.png)<br>Telegram’s menu offers messaging, channel viewing, and bot configuration. | ![VibesMP screen](./images/screenshots/apps/sd-vibesmp.png)<br>VibesMP opens to the player, music library, settings, and help. |

| Weather | WebSocket Echo |
| --- | --- |
| ![Weather screen](./images/screenshots/apps/sd-weather.png)<br>Weather shows conditions, temperature, and humidity from a sample weather report. | ![WebSocket Echo screen](./images/screenshots/apps/sd-websocket-echo.png)<br>WebSocket Echo displays connection status and the keys for sending a message or ping. |

| Drill Speed | Cat Fact |
| --- | --- |
| ![Drill Speed screen](./images/screenshots/apps/sd-bohrgesch-v2.png)<br>Drill Speed calculates target spindle speed from the material, drill diameter, and cutting speed. | ![Cat Fact screen](./images/screenshots/apps/sd-cat-fact.png)<br>Cat Fact displays a sample response from the simulator. |

| Composer | Counter |
| --- | --- |
| ![Composer screen](./images/screenshots/apps/sd-composer.png)<br>Composer lays out a sixteen-step melody with tempo and swing controls. | ![Counter screen](./images/screenshots/apps/sd-counter.png)<br>Counter displays its current value and the keys to increase, decrease, or reset it. |

| Download Test | Egg Timer |
| --- | --- |
| ![Download Test screen](./images/screenshots/apps/sd-download-test.png)<br>Download Test offers three file sizes for a transfer speed test. | ![Egg Timer screen](./images/screenshots/apps/sd-eggtimer.png)<br>Egg Timer shows the local clock above shortcuts to alarms, the stopwatch, and the countdown. |

| FTP Server | Fuel Log |
| --- | --- |
| ![FTP Server screen](./images/screenshots/apps/sd-ftp-server.png)<br>FTP Server displays its board and port with an idle simulated listener. | ![Fuel Log screen](./images/screenshots/apps/sd-fuel-log.png)<br>Fuel Log arranges fuel entries, trends, trips, and maintenance tools in a tile menu. |

| GBrowser | Hello Color |
| --- | --- |
| ![GBrowser screen](./images/screenshots/apps/sd-gbrowser.png)<br>GBrowser shows the current Gopher address and shortcuts for opening a URL or getting help. | ![Hello Color screen](./images/screenshots/apps/sd-hello-color.png)<br>Hello Color changes the color of its greeting when you press Enter. |

| Keyboard Simple | Loading Simple |
| --- | --- |
| ![Keyboard Simple screen](./images/screenshots/apps/sd-keyboard-simple.png)<br>Keyboard Simple opens an empty text entry field. | ![Loading Simple screen](./images/screenshots/apps/sd-loading-simple.png)<br>Loading Simple pairs a spinner with elapsed time. |

| Menu Simple | PSRAM Test |
| --- | --- |
| ![Menu Simple screen](./images/screenshots/apps/sd-menu-simple.png)<br>Menu Simple highlights the current item in a scrollable list. | ![PSRAM Test screen](./images/screenshots/apps/sd-psram-test.png)<br>PSRAM Test prints allocation results and the memory available after cleanup in the simulator. |

| Random Object | Search Bar Simple |
| --- | --- |
| ![Random Object screen](./images/screenshots/apps/sd-random-object.png)<br>Random Object draws a randomly selected geometric shape when you press Enter. | ![Search Bar Simple screen](./images/screenshots/apps/sd-search-bar-simple.png)<br>Search Bar Simple shows the query field above the matching-results area. |

| Storage Simple | TextBox Simple |
| --- | --- |
| ![Storage Simple screen](./images/screenshots/apps/sd-storage-simple.png)<br>Storage Simple displays the greeting it reads from storage. | ![TextBox Simple screen](./images/screenshots/apps/sd-textbox-simple.png)<br>TextBox Simple wraps a sample paragraph to the width of the display. |

| Unit Converter | WikiReader |
| --- | --- |
| ![Unit Converter screen](./images/screenshots/apps/sd-unitconverter.png)<br>Unit Converter converts a micrometre measurement to thousandths of an inch. | ![WikiReader screen](./images/screenshots/apps/sd-wikireader.png)<br>WikiReader offers article search, browsing history, favorites, and offline reading. |

</details>

<details>
<summary>Games (27)</summary>

| 2048 | Breakout |
| --- | --- |
| ![2048 screen](./images/screenshots/apps/sd-games-2048.png)<br>A fresh 2048 board starts with two tiles to slide and combine. | ![Breakout screen](./images/screenshots/apps/sd-games-breakout.png)<br>Breakout tracks the score and remaining lives as the ball rebounds from the bricks. |

| City Racing V1 | City V1 |
| --- | --- |
| ![City Racing V1 screen](./images/screenshots/apps/sd-games-cityracingv1.png)<br>City Racing shows the road, lap counter, race position, and minimap from the starting line. | ![City V1 screen](./images/screenshots/apps/sd-games-cityv1.png)<br>City V1 places the player’s car on a street between brightly colored buildings. |

| City V2 | Dustbound |
| --- | --- |
| ![City V2 screen](./images/screenshots/apps/sd-games-cityv2.png)<br>City V2 adds a minimap to the city driving view. | ![Dustbound screen](./images/screenshots/apps/sd-games-dustbound.png)<br>Dustbound introduces its critter-catching adventure with a New Game prompt. |

| Flappy Bird | FlipWorld |
| --- | --- |
| ![Flappy Bird screen](./images/screenshots/apps/sd-games-flappy-bird.png)<br>Flappy Bird shows the final score and offers a retry after a missed flight. | ![FlipWorld screen](./images/screenshots/apps/sd-games-flipworld.png)<br>FlipWorld’s map selector opens on Home Woods in story mode. |

| Free Roam | Gorillas |
| --- | --- |
| ![Free Roam screen](./images/screenshots/apps/sd-games-free-roam.png)<br>Free Roam offers to run the game or configure it from the opening menu. | ![Gorillas screen](./images/screenshots/apps/sd-games-gorillas.png)<br>Gorillas offers one- and two-player matches against a city skyline at dawn. |

| Maze Runner | Minesweeper |
| --- | --- |
| ![Maze Runner screen](./images/screenshots/apps/sd-games-maze-runner.png)<br>Maze Runner draws the passages and marks the goal in the opposite corner. | ![Minesweeper screen](./images/screenshots/apps/sd-games-minesweeper.png)<br>Minesweeper opens with the selection cursor on a covered grid. |

| PGE Adventure | Pico Bomber |
| --- | --- |
| ![PGE Adventure screen](./images/screenshots/apps/sd-games-pge-adventure.png)<br>PGE Adventure introduces the dragon and the quest to reclaim the Nolands. | ![Pico Bomber screen](./images/screenshots/apps/sd-games-pico-bomber.png)<br>Pico Bomber opens with an illustrated title screen. |

| Pico Hanse | PicoChess |
| --- | --- |
| ![Pico Hanse screen](./images/screenshots/apps/sd-games-pico-hanse.png)<br>Pico Hanse offers a new trading voyage, a saved game, and instructions. | ![PicoChess screen](./images/screenshots/apps/sd-games-picochess.png)<br>PicoChess offers local play, multiplayer, and access to previous games. |

| Pong | Racing V1 |
| --- | --- |
| ![Pong screen](./images/screenshots/apps/sd-games-pong.png)<br>Pong shows both paddles, the ball, and the score across the center line. | ![Racing V1 screen](./images/screenshots/apps/sd-games-racingv1.png)<br>Racing V1 shows the player’s car on the track with lap, speed, and position indicators. |

| Snake | Sudoku |
| --- | --- |
| ![Snake screen](./images/screenshots/apps/sd-games-snake.png)<br>Snake places food and the growing snake on a playfield beneath the score. | ![Sudoku screen](./images/screenshots/apps/sd-games-soduko.png)<br>Sudoku displays a timed number puzzle at medium difficulty. |

| Space Invaders | Tower Defense |
| --- | --- |
| ![Space Invaders screen](./images/screenshots/apps/sd-games-space-invaders.png)<br>Space Invaders lines up its formation above the player’s ship. | ![Tower Defense screen](./images/screenshots/apps/sd-games-tower-defense.png)<br>Tower Defense shows the enemy route, available funds, and the selected tower before the first wave. |

| V2 Elite | Example Game |
| --- | --- |
| ![V2 Elite screen](./images/screenshots/apps/sd-games-v2-elite.png)<br>Pico Elite displays the ship controls and navigation shortcuts before launch. | ![Example Game screen](./images/screenshots/apps/sd-games-example.png)<br>The engine example draws a single sprite in an otherwise empty playfield. |

| Game of Life | Valley Quest |
| --- | --- |
| ![Game of Life screen](./images/screenshots/apps/sd-games-game-of-life.png)<br>Game of Life evolves groups of red, green, and blue cells. | ![Valley Quest screen](./images/screenshots/apps/sd-games-valley-quest.png)<br>Valley Quest opens in Oakhaven with a quest to speak to the elder. |

| Valley Rider |
| --- |
| ![Valley Rider screen](./images/screenshots/apps/sd-games-valley-rider.png)<br>Valley Rider shows the elder, the local map, and the action to interact in Oakhaven. |

</details>

<details>
<summary>Screensavers (17)</summary>

| Aurora Borealis | Bubble Universe |
| --- | --- |
| ![Aurora Borealis screen](./images/screenshots/apps/sd-screensavers-aurora-borealis.png)<br>Aurora Borealis draws ribbons of colored light across a dark sky. | ![Bubble Universe screen](./images/screenshots/apps/sd-screensavers-bubble-universe.png)<br>Bubble Universe builds a swirling cloud of colored points. |

| Clock Screensaver | Color Tunnel |
| --- | --- |
| ![Clock Screensaver screen](./images/screenshots/apps/sd-screensavers-clock.png)<br>The clock pairs an analog dial with a digital time and date. | ![Color Tunnel screen](./images/screenshots/apps/sd-screensavers-color-tunnel.png)<br>Color Tunnel fills the display with concentric bands of rainbow colors. |

| Cube | DVI Bounce |
| --- | --- |
| ![Cube screen](./images/screenshots/apps/sd-screensavers-cube.png)<br>Cube rotates a colored wireframe in the center of the display. | ![DVI Bounce screen](./images/screenshots/apps/sd-screensavers-dvi-bounce.png)<br>The bouncing video logo moves across a black background. |

| Fire Effect | Fish Tank |
| --- | --- |
| ![Fire Effect screen](./images/screenshots/apps/sd-screensavers-fire-effect.png)<br>Fire Effect builds a flame from yellow, orange, and red bands. | ![Fish Tank screen](./images/screenshots/apps/sd-screensavers-fish-tank.png)<br>Fish Tank animates fish at different depths above the plants. |

| Lissajous | Matrix Rain |
| --- | --- |
| ![Lissajous screen](./images/screenshots/apps/sd-screensavers-lissajous.png)<br>Lissajous traces an intersecting multicolored curve. | ![Matrix Rain screen](./images/screenshots/apps/sd-screensavers-matrix-rain.png)<br>Matrix Rain drops columns of green characters down the screen. |

| Patterns | PicoFlower |
| --- | --- |
| ![Patterns screen](./images/screenshots/apps/sd-screensavers-patterns.png)<br>Patterns cycles through geometric drawings when you press the center button. | ![PicoFlower screen](./images/screenshots/apps/sd-screensavers-picoflower.png)<br>PicoFlower arranges colorful circular petals around a yellow center. |

| Plasma Wave | Starfield |
| --- | --- |
| ![Plasma Wave screen](./images/screenshots/apps/sd-screensavers-plasma-wave.png)<br>Plasma Wave blends moving regions of saturated color. | ![Starfield screen](./images/screenshots/apps/sd-screensavers-starfield.png)<br>Starfield scatters points of light across a dark sky. |

| Yin-Yang | Big Buck Bunny |
| --- | --- |
| ![Yin-Yang screen](./images/screenshots/apps/sd-screensavers-yin-yang.png)<br>Yin-Yang animates two contrasting shapes and their dots. | ![Big Buck Bunny screen](./images/screenshots/apps/sd-screensavers-big-buck-bunny.png)<br>Big Buck Bunny shows how to prepare the video frames it needs for playback. |

| Spiro |
| --- |
| ![Spiro screen](./images/screenshots/apps/sd-screensavers-spiro.png)<br>Spiro draws a ring of overlapping colored loops. |

</details>

<details>
<summary>Bundled programs (7)</summary>

The two C examples were compiled on the host and sent their drawing commands to the simulator display.

| Cat Fact (JavaScript) | Engine Example (JavaScript) |
| --- | --- |
| ![Cat Fact (JavaScript) screen](./images/screenshots/apps/scripts-cat-fact.png)<br>The JavaScript Cat Fact example prints a sample response from the simulator. | ![Engine Example (JavaScript) screen](./images/screenshots/apps/scripts-engine-example.png)<br>The JavaScript engine example displays its sprite in the middle of the playfield. |

| Flappy Bird (JavaScript) | Hello (JavaScript) |
| --- | --- |
| ![Flappy Bird (JavaScript) screen](./images/screenshots/apps/scripts-flappy-bird.png)<br>The JavaScript version of Flappy Bird offers a retry and shows the score after a flight. | ![Hello (JavaScript) screen](./images/screenshots/apps/scripts-hello.png)<br>The JavaScript hello example prints a greeting to the display. |

| Hello (C) | Storage (C) |
| --- | --- |
| ![Hello (C) screen](./images/screenshots/apps/c-hello.png)<br>The C hello example draws a greeting inside a panel with colored balls around it. | ![Storage (C) screen](./images/screenshots/apps/c-storage.png)<br>The C storage example confirms that it created and wrote its example file. |

| Clock (MMBasic) |
| --- |
| ![Clock (MMBasic) screen](./images/screenshots/apps/mmbasic-clock.png)<br>The MMBasic clock draws an analog dial with hour, minute, and second hands. |

</details>
