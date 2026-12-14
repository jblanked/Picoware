#!/bin/sh
# Script to build and install the MicroPython version of Picoware 
echo "Building MicroPython Picoware firmware..."

# set your locations
micropython_dir="/Users/user/pico/micropython/ports/rp2"
picoware_dir="/Users/user/Desktop/Picoware"

echo "Using MicroPython directory: $micropython_dir"
echo "Using Picoware directory: $picoware_dir"

echo "Cleaning existing MicroPython Picoware modules..."

# remove existing main.py and picoware folder if it exists
rm -rf "$micropython_dir"/modules/main.py
rm -rf "$micropython_dir"/modules/picoware

# remove existing picoware_boards directory if it exists
rm -rf "$micropython_dir"/modules/picoware_boards

# remove existing PicoCalc modules directory if it exists
rm -rf "$micropython_dir"/modules/PicoCalc # delete entire PicoCalc directory

# remove existing Waveshare modules directory if it exists
rm -rf "$micropython_dir"/modules/Waveshare

# remove existing sd module if it exists
rm -rf "$micropython_dir"/modules/sd

# remove auto complete module if it exists
rm -rf "$micropython_dir"/modules/auto_complete

# remove vector module if it exists
rm -rf "$micropython_dir"/modules/vector

# remove response module if it exists
rm -rf "$micropython_dir"/modules/response

# remove font module if it exists
rm -rf "$micropython_dir"/modules/font

# remove lcd module if it exists
rm -rf "$micropython_dir"/modules/lcd

# remove JPEGDEC module if it exists
rm -rf "$micropython_dir"/modules/JPEGDEC

# remove jpeg module if it exists
rm -rf "$micropython_dir"/modules/jpeg

# remove vt module if it exists
rm -rf "$micropython_dir"/modules/vt

# remove engine module if it exists
rm -rf "$micropython_dir"/modules/engine

# remove log module if it exists
rm -rf "$micropython_dir"/modules/log

# remove textbox module if it exists
rm -rf "$micropython_dir"/modules/textbox

# remove gameboy module if it exists
rm -rf "$micropython_dir"/modules/gameboy

# remove audio module if it exists
rm -rf "$micropython_dir"/modules/audio

# remove uf2loader module if it exists
rm -rf "$micropython_dir"/modules/uf2loader

# remove ghouls module if it exists
rm -rf "$micropython_dir"/modules/ghouls

# remove jsmn module if it exists
rm -rf "$micropython_dir"/modules/jsmn

# remove http module if it exists
rm -rf "$micropython_dir"/modules/http

# remove usb_video module if it exists
rm -rf "$micropython_dir"/modules/usb_video

# remove video module if it exists
rm -rf "$micropython_dir"/modules/video

# remove websocket module if it exists
rm -rf "$micropython_dir"/modules/websocket

# remove mjs module if it exists
rm -rf "$micropython_dir"/modules/mjs

# remove mmbasic module if it exists
rm -rf "$micropython_dir"/modules/mmbasic

# remove C module if it exists
rm -rf "$micropython_dir"/modules/c

# remove view module if it exists
rm -rf "$micropython_dir"/modules/view

# remove view_manager module if it exists
rm -rf "$micropython_dir"/modules/view_manager

# remove PicoGTA module if it exists
rm -rf "$micropython_dir"/modules/PicoGTA

# remove input module if it exists
rm -rf "$micropython_dir"/modules/input

# Clean previous builds
echo "Cleaning previous builds..."
cd "$micropython_dir"
rm -rf build-RPI_PICO build-RPI_PICO_W build-RPI_PICO2 build-RPI_PICO2_W build-PIMORONI_PICO_PLUS2W_RP2350

echo "Installing new MicroPython Picoware modules..."

# copy main.py and picoware folder if it exists
cp "$picoware_dir"/src/MicroPython/main.py "$micropython_dir"/modules/main.py
cp -r "$picoware_dir"/src/MicroPython/picoware "$micropython_dir"/modules/picoware

# copy pIMORONI_PICO_PLUS2W_RP2350 boards folder to micropython boards directory
cp -r "$picoware_dir"/src/MicroPython/boards/PIMORONI_PICO_PLUS2W_RP2350 "$micropython_dir"/boards

# copy pIMORONI_PICO_PLUS2W_RP2350.h to PicoSDK boards include directory
cp "$picoware_dir"/src/MicroPython/boards/PIMORONI_PICO_PLUS2W_RP2350/pIMORONI_PICO_PLUS2W_RP2350.h "$micropython_dir"/../../lib/pico-sdk/src/boards/include/boards/

# ensure PicoCalc modules directory exists
mkdir -p "$micropython_dir"/modules/PicoCalc

# copy picoware modules file to micropython modules directory
cp "$picoware_dir"/src/MicroPython/PicoCalc/picoware_modules.cmake "$micropython_dir"/modules/PicoCalc/picoware_modules.cmake
cp "$picoware_dir"/src/MicroPython/PicoCalc/micropython-btstack.patch "$micropython_dir"/modules/PicoCalc/micropython-btstack.patch
cp -r "$picoware_dir"/src/MicroPython/PicoCalc/picoware_keyboard "$micropython_dir"/modules/PicoCalc/picoware_keyboard
cp -r "$picoware_dir"/src/MicroPython/PicoCalc/picoware_lcd "$micropython_dir"/modules/PicoCalc/picoware_lcd
cp -r "$picoware_dir"/src/MicroPython/PicoCalc/picoware_lvgl "$micropython_dir"/modules/PicoCalc/picoware_lvgl
cp -r "$picoware_dir"/src/MicroPython/PicoCalc/picoware_psram "$micropython_dir"/modules/PicoCalc/picoware_psram

# copy sd module
cp -r "$picoware_dir"/src/MicroPython/sd "$micropython_dir"/modules/sd

# copy picoware_boards module
cp -r "$picoware_dir"/src/MicroPython/picoware_boards "$micropython_dir"/modules/picoware_boards

# copy auto complete module
cp -r "$picoware_dir"/src/MicroPython/auto_complete "$micropython_dir"/modules/auto_complete

# copy vector module
cp -r "$picoware_dir"/src/MicroPython/vector "$micropython_dir"/modules/vector

# copy response module
cp -r "$picoware_dir"/src/MicroPython/response "$micropython_dir"/modules/response

# copy font module
cp -r "$picoware_dir"/src/MicroPython/font "$micropython_dir"/modules/font

# copy lcd module
cp -r "$picoware_dir"/src/MicroPython/lcd "$micropython_dir"/modules/lcd

# copy JPEGDEC module
cp -r "$picoware_dir"/src/MicroPython/JPEGDEC "$micropython_dir"/modules/JPEGDEC

# copy jpeg module
cp -r "$picoware_dir"/src/MicroPython/jpeg "$micropython_dir"/modules/jpeg

# copy vt module
cp -r "$picoware_dir"/src/MicroPython/vt "$micropython_dir"/modules/vt

# copy engine module
cp -r "$picoware_dir"/src/MicroPython/engine "$micropython_dir"/modules/engine

# copy log module
cp -r "$picoware_dir"/src/MicroPython/log "$micropython_dir"/modules/log

# copy textbox module
cp -r "$picoware_dir"/src/MicroPython/textbox "$micropython_dir"/modules/textbox

# copy gameboy module
cp -r "$picoware_dir"/src/MicroPython/gameboy "$micropython_dir"/modules/gameboy

# copy audio module
cp -r "$picoware_dir"/src/MicroPython/audio "$micropython_dir"/modules/audio

# copy uf2loader module
cp -r "$picoware_dir"/src/MicroPython/uf2loader "$micropython_dir"/modules/uf2loader

# copy ghouls module
cp -r "$picoware_dir"/src/MicroPython/ghouls "$micropython_dir"/modules/ghouls

# copy jsmn module
cp -r "$picoware_dir"/src/MicroPython/jsmn "$micropython_dir"/modules/jsmn

# copy http module
cp -r "$picoware_dir"/src/MicroPython/http "$micropython_dir"/modules/http

# copy usb_video module
cp -r "$picoware_dir"/src/MicroPython/usb_video "$micropython_dir"/modules/usb_video

# copy video module
cp -r "$picoware_dir"/src/MicroPython/video "$micropython_dir"/modules/video

# copy websocket module
cp -r "$picoware_dir"/src/MicroPython/websocket "$micropython_dir"/modules/websocket

# copy mjs module
cp -r "$picoware_dir"/src/MicroPython/mjs "$micropython_dir"/modules/mjs

# copy mmbasic module
cp -r "$picoware_dir"/src/MicroPython/mmbasic "$micropython_dir"/modules/mmbasic

# copy c module
cp -r "$picoware_dir"/src/MicroPython/C "$micropython_dir"/modules/c

# copy view module
cp -r "$picoware_dir"/src/MicroPython/view "$micropython_dir"/modules/view

# copy view_manager module
cp -r "$picoware_dir"/src/MicroPython/view_manager "$micropython_dir"/modules/view_manager

# copy PicoGTA module
cp -r "$picoware_dir"/src/MicroPython/PicoGTA "$micropython_dir"/modules/PicoGTA

# copy input module
cp -r "$picoware_dir"/src/MicroPython/input "$micropython_dir"/modules/input

echo "Starting PicoCalc build process..."

# move to the micropython rp2 port directory
cd "$micropython_dir"

# PicoCalc - Pico
CMAKE_ARGS="-DPICOWARE_ENABLE_GHOULS=OFF"
export CMAKE_ARGS
make -j BOARD=RPI_PICO USER_C_MODULES="$micropython_dir"/modules/PicoCalc/picoware_modules.cmake MICROPY_HW_FLASH_STORAGE_BYTES=479232 CFLAGS_EXTRA="-DPICOCALC"
cp "$micropython_dir"/build-RPI_PICO/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-PicoCalcPico.uf2
echo "PicoCalc - Pico build complete."

# PicoCalc - Pico W
make -j BOARD=RPI_PICO_W USER_C_MODULES="$micropython_dir"/modules/PicoCalc/picoware_modules.cmake MICROPY_HW_FLASH_STORAGE_BYTES=4096 CFLAGS_EXTRA="-DPICOCALC -DMICROPY_PY_FRAMEBUF=0 -DMICROPY_PY_UCTYPES=0 -DMICROPY_PY_HEAPQ=0 -DMICROPY_PY_ASYNCIO=0 -DMICROPY_PY_BLUETOOTH_USE_SYNC_EVENTS=1 -DMICROPY_PY_BLUETOOTH_ENABLE_PAIRING_BONDING=1"
cp "$micropython_dir"/build-RPI_PICO_W/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-PicoCalcPicoW.uf2
echo "PicoCalc - Pico W build complete."

# PicoCalc - Pico 2
make -j BOARD=RPI_PICO2 USER_C_MODULES="$micropython_dir"/modules/PicoCalc/picoware_modules.cmake MICROPY_HW_FLASH_STORAGE_BYTES=2097152 CFLAGS_EXTRA="-DPICOCALC"
cp "$micropython_dir"/build-RPI_PICO2/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-PicoCalcPico2.uf2
echo "PicoCalc - Pico 2 build complete."
CMAKE_ARGS="-DPICOWARE_ENABLE_GHOULS=ON"
export CMAKE_ARGS

# PicoCalc - Pico 2W 
make -j BOARD=RPI_PICO2_W USER_C_MODULES="$micropython_dir"/modules/PicoCalc/picoware_modules.cmake MICROPY_HW_FLASH_STORAGE_BYTES=1994752 CFLAGS_EXTRA="-DPICOCALC -DPBUF_POOL_SIZE=10 -DMICROPY_PY_BLUETOOTH_USE_SYNC_EVENTS=1 -DMICROPY_PY_BLUETOOTH_ENABLE_PAIRING_BONDING=1"
cp "$micropython_dir"/build-RPI_PICO2_W/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-PicoCalcPico2W.uf2
echo "PicoCalc - Pico 2W build complete."

# PicoCalc - Pimoroni 2W 
make -j BOARD=PIMORONI_PICO_PLUS2W_RP2350 USER_C_MODULES="$micropython_dir"/modules/PicoCalc/picoware_modules.cmake CFLAGS_EXTRA="-DPICOCALC -DMICROPY_PY_BLUETOOTH_USE_SYNC_EVENTS=1 -DMICROPY_PY_BLUETOOTH_ENABLE_PAIRING_BONDING=1"
cp "$micropython_dir"/build-PIMORONI_PICO_PLUS2W_RP2350/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-PicoCalcPimoroni2W.uf2
echo "PicoCalc - Pimoroni 2W build complete."

echo "MicroPython Picoware PicoCalc builds completed successfully!"
echo "---------------------------------------"
echo "Cleaning PicoCalc modules to prepare for Waveshare 1.28..."

# remove existing PicoCalc modules directory if it exists
rm -rf "$micropython_dir"/modules/PicoCalc # delete entire PicoCalc directory

# ensure Waveshare modules directory exists
mkdir -p "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.28

# copy waveshare 1.28 modules file to micropython modules directory
cp "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.28/waveshare_modules.cmake "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.28/waveshare_modules.cmake
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.28/waveshare_battery "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.28/waveshare_battery
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.28/waveshare_lcd "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.28/waveshare_lcd
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.28/waveshare_touch "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.28/waveshare_touch

# copy waveshare_rp2350_touch_lcd_1.28 boards folder to micropython boards directory
cp -r "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_1_28 "$micropython_dir"/boards

# copy waveshare_rp2350_touch_lcd_1.28.h to PicoSDK boards include directory
cp "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_1_28/waveshare_rp2350_touch_lcd_1.28.h "$micropython_dir"/../../lib/pico-sdk/src/boards/include/boards/

# Clean previous builds
echo "Cleaning previous builds..."
cd "$micropython_dir"
rm -rf build-WAVESHARE_RP2350_TOUCH_LCD_1_28

echo "Starting Waveshare 1.28 build process..."

# Waveshare - 1.28 - Pico 2
make -j BOARD=WAVESHARE_RP2350_TOUCH_LCD_1_28 USER_C_MODULES="$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.28/waveshare_modules.cmake CFLAGS_EXTRA="-DWAVESHARE_1_28"
cp "$micropython_dir"/build-WAVESHARE_RP2350_TOUCH_LCD_1_28/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-Waveshare-1.28.uf2
echo "Waveshare - 1.28 build complete."

echo "MicroPython Picoware Waveshare 1.28 build completed successfully!"
echo "---------------------------------------"
echo "Cleaning Waveshare 1.28 modules to prepare for Waveshare 1.69..."

# remove existing Waveshare 1.28 modules directory if it exists
rm -rf "$micropython_dir"/modules/Waveshare

# ensure Waveshare 1.69 modules directory exists
mkdir -p "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.69

# copy waveshare 1.69 modules file to micropython modules directory
cp "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.69/waveshare_modules.cmake "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.69/waveshare_modules.cmake
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.69/waveshare_battery "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.69/waveshare_battery
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.69/waveshare_lcd "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.69/waveshare_lcd
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.69/waveshare_touch "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.69/waveshare_touch

# copy waveshare_rp2350_touch_lcd_1.69 boards folder to micropython boards directory
cp -r "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_1_69 "$micropython_dir"/boards

# copy waveshare_rp2350_touch_lcd_1.69.h to PicoSDK boards include directory
cp "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_1_69/waveshare_rp2350_touch_lcd_1.69.h "$micropython_dir"/../../lib/pico-sdk/src/boards/include/boards/

# Clean previous builds
echo "Cleaning previous builds..."
cd "$micropython_dir"
rm -rf build-WAVESHARE_RP2350_TOUCH_LCD_1_69

echo "Starting Waveshare 1.69 build process..."

# Waveshare - 1.69
make -j BOARD=WAVESHARE_RP2350_TOUCH_LCD_1_69 USER_C_MODULES="$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.69/waveshare_modules.cmake CFLAGS_EXTRA="-DWAVESHARE_1_69"
cp "$micropython_dir"/build-WAVESHARE_RP2350_TOUCH_LCD_1_69/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-Waveshare-1.69.uf2
echo "Waveshare - 1.69 build complete."

echo "MicroPython Picoware Waveshare 1.69 build completed successfully!"
echo "---------------------------------------"
echo "Cleaning Waveshare 1.69 modules to prepare for Waveshare 1.43..."

# remove existing Waveshare 1.69 modules directory if it exists
rm -rf "$micropython_dir"/modules/Waveshare

# ensure Waveshare 1.43 modules directory exists
mkdir -p "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.43

# copy waveshare 1.43 modules file to micropython modules directory
cp "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.43/waveshare_modules.cmake "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.43/waveshare_modules.cmake
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.43/waveshare_battery "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.43/waveshare_battery
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.43/waveshare_lcd "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.43/waveshare_lcd
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-1.43/waveshare_touch "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.43/waveshare_touch

# copy waveshare_rp2350_touch_lcd_1.43 boards folder to micropython boards directory
cp -r "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_1_43 "$micropython_dir"/boards

# copy waveshare_rp2350_touch_lcd_1.43.h to PicoSDK boards include directory
cp "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_1_43/waveshare_rp2350_touch_lcd_1.43.h "$micropython_dir"/../../lib/pico-sdk/src/boards/include/boards/

# Clean previous builds
echo "Cleaning previous builds..."
cd "$micropython_dir"
rm -rf build-WAVESHARE_RP2350_TOUCH_LCD_1_43

echo "Starting Waveshare 1.43 build process..."

# Waveshare - 1.43 
make -j BOARD=WAVESHARE_RP2350_TOUCH_LCD_1_43 USER_C_MODULES="$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-1.43/waveshare_modules.cmake CFLAGS_EXTRA="-DWAVESHARE_1_43"
cp "$micropython_dir"/build-WAVESHARE_RP2350_TOUCH_LCD_1_43/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-Waveshare-1.43.uf2
echo "Waveshare - 1.43 build complete."

echo "MicroPython Picoware Waveshare 1.43 build completed successfully!"
echo "---------------------------------------"
echo "Cleaning Waveshare 1.43 modules to prepare for Waveshare 3.49..."

# remove existing Waveshare 1.43 modules directory if it exists
rm -rf "$micropython_dir"/modules/Waveshare

# ensure Waveshare 3.49 modules directory exists
mkdir -p "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-3.49

# copy waveshare 3.49 modules file to micropython modules directory
cp "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-3.49/waveshare_modules.cmake "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-3.49/waveshare_modules.cmake
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-3.49/waveshare_battery "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-3.49/waveshare_battery
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-3.49/waveshare_lcd "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-3.49/waveshare_lcd
cp -r "$picoware_dir"/src/MicroPython/Waveshare/RP2350-Touch-LCD-3.49/waveshare_touch "$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-3.49/waveshare_touch

# copy waveshare_rp2350_touch_lcd_3.49 boards folder to micropython boards directory
cp -r "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_3_49 "$micropython_dir"/boards

# copy waveshare_rp2350_touch_lcd_3.49.h to PicoSDK boards include directory
cp "$picoware_dir"/src/MicroPython/boards/WAVESHARE_RP2350_TOUCH_LCD_3_49/waveshare_rp2350_touch_lcd_3.49.h "$micropython_dir"/../../lib/pico-sdk/src/boards/include/boards/

# Clean previous builds
echo "Cleaning previous builds..."
cd "$micropython_dir"
rm -rf build-WAVESHARE_RP2350_TOUCH_LCD_3_49

echo "Starting Waveshare 3.49 build process..."

# Waveshare - 3.49 
make -j BOARD=WAVESHARE_RP2350_TOUCH_LCD_3_49 USER_C_MODULES="$micropython_dir"/modules/Waveshare/RP2350-Touch-LCD-3.49/waveshare_modules.cmake CFLAGS_EXTRA="-DWAVESHARE_3_49"
cp "$micropython_dir"/build-WAVESHARE_RP2350_TOUCH_LCD_3_49/firmware.uf2 "$picoware_dir"/builds/MicroPython/Picoware-Waveshare-3.49.uf2
echo "Waveshare - 3.49 build complete."

echo "MicroPython Picoware Waveshare 3.49 build completed successfully!"

echo "Starting CrowPanel 10.1 build process..."
bash "$picoware_dir"/tools/micropython-crowpanel.sh

echo "Starting CrowPanel Watch 2.01 build process..."
bash "$picoware_dir"/tools/micropython-crowpanel-watch.sh

echo "Starting Cardputer-ADV build process..."
bash "$picoware_dir"/tools/micropython-cardputer.sh

echo "Starting Waveshare 2.06 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-2.06.sh

echo "Starting Waveshare C6 2.06 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-c6-2.06.sh

echo "Starting Pancake build process..."
bash "$picoware_dir"/tools/micropython-pancake.sh

echo "Starting Waveshare C5 3.5 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-c5-3.5.sh

echo "Starting Flipper Zero build process..."
bash "$picoware_dir"/tools/micropython-flipper.sh

echo "Starting Marauder v8 build process..."
bash "$picoware_dir"/tools/micropython-v8.sh

echo "Starting Desktop build process..."
bash "$picoware_dir"/tools/micropython-desktop.sh

echo "---------------------------------------"
echo "All MicroPython Picoware builds completed successfully!"