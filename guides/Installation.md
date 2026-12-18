# Installation

The installation process for Picoware varies depending on the device you are using but generally involves downloading and flashing the appropriate build then copying the `apps`, `scripts`, `mmbasic`, and `c` folders from the `builds/MicroPython` directory into the `picoware` folder on the root of your SD card. Follow the instructions for your specific device below.

## Online Flasher
Every supported device except the Flipper Zero can use the online flasher to install Picoware. Before the installation, it is still recommended to copy the `apps`, `scripts`, `mmbasic`, and `c` folders from the `builds/MicroPython` directory into the `picoware` folder on the root of your SD card. You can access the online flasher at [https://www.jblanked.com/picoware/flash/](https://www.jblanked.com/picoware/flash/)

## PicoCalc, Waveshare (rp2350/rp2040), PicoDuo, and other Raspberry Pi Pico-based boards
1. Download the appropriate build from the `builds` directory.
2. Press and hold the `BOOT` button on your Raspberry Pi Pico/W or Pico 2/2W.
3. While holding the `BOOT` button, connect the Pico to your computer using a USB cable (that supports data transfer) until your computer recognizes a new storage device.
4. Drag and drop the downloaded file onto the device that appears (it should be named `RPI-RP2` if using a Raspberry Pi Pico/W or `RP2350` if using a Raspberry Pi Pico 2/2W). 
5. Once the file transfer is complete, the Pico will eject itself. Disconnect the USB cable from your Pico.

> [!WARNING]
> If you're using PicoCalc, make sure to update your keyboard firmware first: https://github.com/jblanked/awesome-pico-calc/blob/master/GettingStarted.md#updating-the-stm32>

> [!NOTE]
> If you are installing the MicroPython version, copy the `apps`, `scripts`, `mmbasic`, and `c` folders from the `builds/MicroPython` directory into the `picoware` folder on the root of SD card. Create a `picoware` folder if it doesn't exist.

> [!NOTE]
> If you are installing the CircuitPython version, after installing Picoware, replace the `code.py` file on your Pico with the one from `src/CircuitPython`. Then, copy the `apps` folder from `builds/CircuitPython` to the `picoware` folder on your SD card. Create a `picoware` folder if it doesn't exist.

## PicoCalc ESP32-P4-WIFI6
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-picocalc-p4-flash.sh` script to match your setup.
3. Connect the P4 to your computer over USB.
4. Run the `tools/micropython-picocalc-p4-flash.sh` script, passing the port your P4 is on (`--port /dev/ttyUSB0` for example). The script flashes both the P4 and the ESP32-C6 co-processor, so both need to be connected at the same time: `bash tools/micropython-picocalc-p4-flash.sh --port your_p4_usb_port --c6-port your_ftdi_adapter_port`.

Optionally, you can also download the `Picoware-PicoCalc-ESP32-P4.bin` (plus the bootloader and partition table) and `Picoware-PicoCalc-ESP32-C6.bin` files from the `builds/MicroPython` directory and flash them with your favorite flashing tool.

> [!NOTE]
> To flash the ESP32-C6 that gives the board its networking capabilities (attached via SDIO), you need the UART pins plus a UART-to-FTDI adapter, with `IO9` tied low for download mode:
>
> | P4 pin | Adapter pin |
> | --- | --- |
> | IO9 | GND |
> | GND | GND |
> | RXD | TX |
> | TXD | RX |
>
> Then flash `Picoware-PicoCalc-ESP32-C6.bin` over the adapter's port.

## Video Game Module (Only)
1. Install the Video Game Module Tool app on your Flipper Zero from the Apps catalog: [Video Game Module Tool](https://lab.flipper.net/apps/video_game_module_tool).
2. Download the `Picoware-VGM.uf2` from the `builds` directory.
3. Disconnect your Video Game Module from your Flipper and connect your Flipper to your computer.
4. Open qFlipper.
5. Navigate to the `SD Card/apps_data/vgm/` directory. If the folder doesn’t exist, create it. Inside that folder, create a folder named `Picoware`.
6. Drag the `Picoware-VGM.uf2` file you downloaded earlier into the `Picoware` directory.
7. Disconnect your Flipper from your computer, then turn it off.
8. Connect your Video Game Module to your Flipper, then turn your Flipper on.
9. Open the Video Game Module Tool app on your Flipper. It should be located in the `Apps -> Tools` folder from the main menu.
10. In the Video Game Module Tool app, select `Install Firmware from File`, then choose `apps_data`.
11. Scroll down and click on the `vgm` folder, then the `Picoware` folder, and finally select the `Picoware-VGM.uf2` file.
12. The app will begin flashing Picoware to your Video Game Module. Wait until the process is complete.

## M5Stack Cardputer ADV

There are a few options for installing Picoware on the M5Stack Cardputer ADV.

The recommended way is to use [M5Burner/WebBurner](https://burner.m5stack.com/) to install an app called `M5Launcher` that allows you to flash custom firmware to your Cardputer on-the-fly:
1. Visit the official M5Stack website: https://burner.m5stack.com/
2. Under `Device Type`, select `Cardputer`.
3. Type in `M5Launcher` in the search bar, then click `Download` next to the M5Launcher firmware.
4. Turn off your Cardputer, then hold the `Go` button on your Cardputer while connecting it to your computer using a USB-C cable until your computer recognizes a new storage device.
5. In M5Burner, click `Burn`, then `Continue`, then change the `COM Port` to the one that corresponds to your Cardputer, and click `Start`.
6. Wait until the flashing process is complete, then disconnect your Cardputer from your computer and turn it on. M5Launcher should now be installed and ready to use!
7. Download the `Picoware-Cardputer.bin` file from the `builds/MicroPython` directory of this repository and copy it to the root of your SD card.
8. With your Cardputer off, insert the SD card into your Cardputer, then turn on your device.
9. Once the app is open, click `SD` then scroll down and select the `Picoware-Cardputer.bin` file, then click `Install`. 
10. Wait until the installation process is complete and your Cardputer will reboot into Picoware!

> [!NOTE]
> If the recommended installation method doesn't work for you, follow the instructions below, otherwise proceed with copying the `apps`, `scripts`, `mmbasic`, and `c` folders from the `builds/MicroPython` directory into the `picoware` folder on the root of SD card. Create a `picoware` folder if it doesn't exist.

The second option is to use the M5Burner tool provided by M5Stack to install Picoware directly to your Cardputer:
1. Visit the official M5Stack website: https://burner.m5stack.com/
2. Under `Device Type`, select `Cardputer`.
3. Type in `Picoware` in the search bar, then click `Download` next to the Picoware firmware.
4. Turn off your Cardputer, then hold the `Go` button on your Cardputer while connecting it to your computer using a USB-C cable until your computer recognizes a new storage device.
5. In M5Burner, click `Burn`, then `Continue`, then change the `COM Port` to the one that corresponds to your Cardputer, and click `Start`.
6. Wait until the flashing process is complete, then disconnect your Cardputer from your computer and turn it on. Picoware should now be installed and ready to use!


The third option is to just download the `Picoware-Cardputer.bin` file from the `builds/MicroPython` directory and flash it to your Cardputer using your favorite flashing tool.

The fourth option is to download (and extract) this repository as a ZIP file, then update the environment variables within the `tools/micropython-cardputer-flash.sh` script to match your setup, and run the script. You need to pass the port that your Cardputer is connected to as an argument when running the script (`--port COM3` for example).

## POOM
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-poom-flash.sh` script to match your setup.
3. Hold the `Boot` button (upper-right button) on your POOM while turning on the device (for at least 3 seconds). Then, connect it to your computer using a USB-C cable.
4. Run the `tools/micropython-poom-flash.sh` script, passing the port your board is on (`--port /dev/ttyUSB0` for example).

Optionally, you can also download the `Picoware-POOM.bin` file from the `builds/MicroPython` directory and flash it with your favorite flashing tool.

## Waveshare ESP32S3 OLED Touch 2.06
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-waveshare-2.06-flash.sh` script to match your setup.
3. Hold the `Boot` button on your Waveshare ESP32S3 OLED Touch while connecting it to your computer using a USB-C cable until your computer recognizes a new storage device.
4. Run the `tools/micropython-waveshare-2.06-flash.sh` script, passing the port your board is on (`--port /dev/ttyUSB0` for example).

Optionally, you can also download the `Picoware-Waveshare-2.06.bin` file from the `builds/MicroPython` directory and flash it with your favorite flashing tool.

## Waveshare ESP32C6 OLED Touch 2.06
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-waveshare-c6-2.06-flash.sh` script to match your setup.
3. Hold the `Boot` button on your Waveshare ESP32C6 OLED Touch while connecting it to your computer using a USB-C cable until your computer recognizes a new storage device.
4. Run the `tools/micropython-waveshare-c6-2.06-flash.sh` script, passing the port your board is on (`--port /dev/ttyUSB0` for example).

Optionally, you can also download the `Picoware-Waveshare-C6-2.06.bin` file from the `builds/MicroPython` directory and flash it with your favorite flashing tool.

## Marauder Pancake
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-pancake-flash.sh` script to match your setup.
3. Connect the Pancake to your computer over USB.
4. Run the `tools/micropython-pancake-flash.sh` script, passing the port your board is on (`--port /dev/ttyUSB0` for example).

Optionally, you can also download the `Picoware-Pancake.bin` file from the `builds/MicroPython` directory and flash it with your favorite flashing tool. The ESP32-C5 expects the bootloader at `0x2000`, the partition table at `0x8000`, and the firmware at `0x20000`.

See the [Pancake guide](https://github.com/jblanked/Picoware/tree/main/guides/Pancake.md) for build instructions.

## Waveshare ESP32-C5 3.5
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-waveshare-c5-3.5-flash.sh` script to match your setup.
3. Connect the board to your computer with the USB-C port.
4. Run the `tools/micropython-waveshare-c5-3.5-flash.sh` script, passing the port your board is on (`--port /dev/cu.usbmodem1101` for example).

Optionally, you can also download the `Picoware-Waveshare-C5-3.5.bin` file from the `builds/MicroPython` directory and flash it with your favorite flashing tool. The ESP32-C5 expects the bootloader at `0x2000`, the partition table at `0x8000`, and the firmware at `0x20000`. Flash over the ROM loader (`--no-stub`) with `--flash_mode dio --flash_freq 80m`.

See the [Waveshare C5 guide](https://github.com/jblanked/Picoware/tree/main/guides/WaveshareC5.md) for build instructions.

## Marauder V8
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-v8-flash.sh` script to match your setup.
3. Connect the V8 to your computer over USB.
4. Run the `tools/micropython-v8-flash.sh` script, passing the port your board is on (`--port /dev/ttyUSB0` for example).

Optionally, you can also download the `Picoware-V8.bin` file from the `builds/MicroPython` directory and flash it with your favorite flashing tool. The ESP32-C5 expects the bootloader at `0x2000`, the partition table at `0x8000`, and the firmware at `0x20000`.

## Elecrow CrowPanel 10.1
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-crowpanel-flash.sh` script to match your setup.
3. Connect a USB-C cable to your `USB 2.0` port on your CrowPanel and connect the other end to a power source. Do not connect the cable to your computer, as the `USB 2.0` port is for power only.
4. Connect another USB-C cable to the `UART0` port on your CrowPanel and connect the other end to your computer.
5. Run the `tools/micropython-crowpanel-flash.sh` script.

Optionally, you can also download the `Picoware-CrowPanel-10.1.bin` file from the `builds/MicroPython` directory and flash it to your CrowPanel using your favorite flashing tool.

## Elecrow CrowPanel 2.01
1. Download this repository as a ZIP file and extract it.
2. Update the environment variables within the `tools/micropython-crowpanel-watch-flash.sh` script to match your setup.
3. Connect a USB-C cable to your CrowPanel and connect the other end to your computer.
4. Run the `tools/micropython-crowpanel-watch-flash.sh` script.

Optionally, you can also download the `Picoware-CrowPanel-Watch-2.01.bin` file from the `builds/MicroPython` directory and flash it to your CrowPanel using your favorite flashing tool.

## Flipper Zero
> [!NOTE]
> If you are installing from a previous version of Picoware, open up the `Library`, by clicking the `Center` button on on-boot view, scroll `Up` to find the `System` app, then scroll `Down` and click `Bootloader` to enter DFU mode. If you do this, you can skip steps 5 and 6 below.

1. Download this repository as a ZIP file and extract it.
2. Turn off your Flipper Zero (hold `Back` for 10 seconds).
3. Hold the `Center + Back` buttons for 25 seconds.
4. Connect your Flipper Zero to your computer via USB-C data cable.
5. Open up qFlipper (download from [here](https://flipper.net/pages/downloads/) if you don't have it installed).
6. If its your first time using the Flipper Zero (no previous firmware installed or you just received the device), click `Repair`, then `Repair`, and wait for the process to complete. Then turn off your Flipper Zero (hold `Back` for 10 seconds). Lastly, follow steps 3-5 again to reconnect your Flipper Zero to your computer and open qFlipper.
7. Click `Install from file` and select the `Picoware-FlipperZero.dfu` within the `builds/MicroPython` directory of the ZIP file you downloaded.
8. Wait for the flashing process to complete and then disconnect your Flipper Zero from your computer once you see the Picoware logo on the device.

> [!TIP]
> Apps are optional and load from the SD card: create a `picoware` folder on the root of the SD card and copy the `apps`, `scripts`, `mmbasic`, and `c` folders from the `builds/MicroPython` directory into it.

> [!NOTE]
> Known Flipper Zero issues:
> - On boot/restart, noise may be heard from the speaker/radio.
> - The system may freeze when trying to Stop in ThonnyIDE (solution: must click Library -> System -> Stop before trying to interrupt)
> - Some of the apps/games/screensavers are incompatible