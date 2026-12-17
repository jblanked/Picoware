# Cardputer Zero

The M5Stack Cardputer Zero runs Linux on an aarch64 SoC, so Picoware builds there as a native LVGL application instead of MicroPython firmware. The platform tree lives in `src/MicroPython/Cardputer/Zero` and was copied from the CardputerZero template at `~/cardputer/Template`.

## Hardware

| Feature | Detail |
| --- | --- |
| CPU | aarch64 Linux, Debian BSP sysroot |
| Display | 320x170 native LVGL render |
| Input | evdev keyboard forwarded to Picoware |
| Storage | microSD |
| Network | Wi-Fi and Ethernet |
| Battery | fuel gauge via `/sys/class/power_supply` |

## Build

```shell
# desktop preview
./tools/cardputer-zero.sh desktop

# cross compile
./tools/cardputer-zero.sh device

# debian package
./tools/cardputer-zero.sh package
```

Prerequisites on macOS:

```shell
brew tap messense/macos-cross-toolchains
brew trust messense/macos-cross-toolchains
brew install aarch64-unknown-linux-gnu cmake ninja dpkg
```

The first `cp0-cross` configure downloads `sdk_bsp.tar.gz` (about 415 MB) into `.cache/sdk_bsp-src` and uses it as the sysroot.

## Install

```shell
./tools/cardputer-zero.sh deploy
```

On the device:

```shell
sudo apt install --reinstall --no-install-recommends /home/<user>/Picoware-Zero_2.7.0_rev1_arm64.deb
```

The package installs `/usr/bin/picoware_zero`, `/etc/picoware-zero.conf`, assets under `/usr/share/picoware_zero/`, an APPLaunch launcher entry, a systemd service, the aarch64 Picoware runtime at `/usr/lib/picoware_zero/micropython`, and the Picoware tree (simulator, `src/MicroPython`, `builds/MicroPython` apps and assets) under `/usr/share/picoware_zero/picoware/`. `package` builds the runtime first via `tools/micropython-device.sh`.

## Picoware hosting

The Zero app is a Picoware shell, not a demo UI. On start it launches the Picoware runtime as a child process:

```shell
micropython -X heapsize=16M <picoware-root>/simulator/run.py --board cardputer-zero --viewer-dir <ipc-dir>
```

Simulator frames (320x170 RGB565) are copied onto an LVGL canvas; keys are forwarded through a keys file. Paths resolve from env overrides `PICOWARE_MICROPYTHON`, `PICOWARE_ROOT` and `PICOWARE_SD`, or the compiled defaults (`APP_PICOWARE_RUNTIME`, `APP_PICOWARE_ROOT`, `APP_PICOWARE_SD`). On exit the child gets a quit file; a clean exit after real use restarts Picoware, which mirrors a device reset.

## Simulator

`BOARD_CARDPUTER_ZERO` (22) is registered in `simulator/hardware/picoware_boards.py` with a 320x170 display, so the Picoware simulator previews the UI at the device size:

```shell
./tools/cardputer-zero.sh sim
```

This runs the desktop Picoware build (`tools/run-micropython-desktop.sh`) at the Zero's board size.

## Keys

All keys go to Picoware except the shell shortcuts:

| Key | Action |
| --- | --- |
| Hold `ESC` | Quit shell (700 ms) |
| `HELP` / `FN+H` | Picoware key help popup |
| `SYSRQ` / `FN+J` | Screenshot capture |
| `FN+1`-`FN+0` | F1 - F10 |
| `FN+F/Z/X/C` | Up / Left / Down / Right |
| `FN+B/L/M` | Insert / Page up / Page down |

## License

The platform tree keeps the template MIT license with M5Stack attribution. The Picoware repository is GPL-3.0.