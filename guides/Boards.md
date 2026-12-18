# Boards
This project supports several Raspberry Pi Pico (RP2040/RP2350) based products, such as Flipper Device's Video Game Module. It also supports DIY projects that make use of similar drivers.

## Video Game Module
This device by Flipper Devices has a DVI port and uses the PicoDVI library. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/VideoGameModule.md).

## PicoCalc Kit
This device by ClockworkPi has a SPI interface and uses the ILI9488 driver. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/PicoCalcKit.md).

## JBlanked Custom
A custom Raspberry Pi Pico setup with a SPI interface that uses the ILI9341 driver. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/JBlankedCustom.md).

## Cardputer ADV
This device by M5Stack has a SPI interface and uses an ST7789V2 driver. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/Cardputer.md).

Infrared details are documented [here](https://github.com/jblanked/Picoware/tree/main/guides/Infrared.md).

## Flipper Zero
This device by Flipper Devices includes internal infrared transmit and receive hardware. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/FlipperZero.md) and in the [infrared guide](https://github.com/jblanked/Picoware/tree/main/guides/Infrared.md).

## Marauder Pancake
An ESP32-C5 handheld with a 320x480 touch display and no keyboard. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/Pancake.md).

## Waveshare ESP32-C5 3.5
An ESP32-C5 board with a 320x480 touch display, microSD, and a battery connector. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/WaveshareC5.md).

## POOM
An ESP32-C5 multitool with a 128x64 monochrome OLED, a six-button directional pad, SD storage, and both infrared transmit and receive. Firmware is built with `tools/micropython-poom.sh` and flashed with `tools/micropython-poom-flash.sh`. Official project: https://poom.stellar-iot.com

## CrowPanel
An esp32 "tablet" by Elecrow. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/CrowPanel.md).

## Cardputer Zero
An M5Stack Linux handheld with a 320x170 display, Wi-Fi, Ethernet, microSD, and an aarch64 SoC. Picoware builds there as a native LVGL application from `src/MicroPython/Cardputer/Zero` using `tools/cardputer-zero.sh`. More details [here](https://github.com/jblanked/Picoware/tree/main/guides/CardputerZero.md).