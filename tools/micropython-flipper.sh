#!/bin/bash
# Script to build Picoware MicroPython firmware for Flipper Zero (STM32WB55RG)

set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
picoware_dir="$(cd "$script_dir/.." && pwd)"

# Override these with env vars if your setup uses different locations.
micropython_dir="${MICROPYTHON_STM32_PORT:-/Users/user/pico/micropython/ports/stm32}"
micropython_root="${MICROPYTHON_ROOT:-/Users/user/pico/micropython}"

export MICROPY_USE_COMPILER_PLUGIN=none

flipper_src_dir="$picoware_dir/src/MicroPython/Flipper"
output_dir="$picoware_dir/builds/MicroPython"
build_dir="$micropython_dir/build-FLIPPER_ZERO"
# Keep in sync with the FLASH region in Flipper/board/flipper_zero.ld.
flash_max_bytes=$((860 * 1024))

freeze_excludes=(
    "/system/agent/"
    "/assets/"
)

require_dir() {
    if [ ! -d "$1" ]; then
        echo "ERROR: Missing directory: $1"
        exit 1
    fi
}

require_file() {
    if [ ! -f "$1" ]; then
        echo "ERROR: Missing file: $1"
        exit 1
    fi
}

report_flash_usage() {
    local elf_path="$build_dir/firmware.elf"
    local firmware_flash_bytes

    require_file "$elf_path"
    if ! command -v arm-none-eabi-size >/dev/null 2>&1; then
        echo "ERROR: arm-none-eabi-size is required to check firmware flash usage."
        return 1
    fi

    firmware_flash_bytes="$(arm-none-eabi-size "$elf_path" | awk 'NR == 2 { print $1 + $2 }')"
    if [[ ! "$firmware_flash_bytes" =~ ^[0-9]+$ ]]; then
        echo "ERROR: Could not determine firmware flash usage from $elf_path"
        return 1
    fi

    printf 'Firmware flash usage: %d / %d bytes; %d bytes free.\n' \
        "$firmware_flash_bytes" "$flash_max_bytes" "$((flash_max_bytes - firmware_flash_bytes))"
    if [ "$firmware_flash_bytes" -gt "$flash_max_bytes" ]; then
        printf 'ERROR: Firmware exceeds the Flipper Zero application flash limit by %d bytes.\n' \
            "$((firmware_flash_bytes - flash_max_bytes))"
        return 1
    fi
}

stage_module_dir() {
    local module_name="$1"
    local src_dir="$picoware_dir/src/MicroPython/$module_name"
    local dst_dir="$micropython_dir/modules/$module_name"

    if [ -d "$src_dir" ]; then
        rm -rf "$dst_dir"
        cp -r "$src_dir" "$dst_dir"
    fi
}

echo "Initializing and preparing Flipper Zero build environment..."
echo "Using Picoware directory: $picoware_dir"
echo "Using MicroPython STM32 port: $micropython_dir"
echo "Using MicroPython root: $micropython_root"

require_dir "$picoware_dir"
require_dir "$flipper_src_dir"
require_dir "$micropython_dir"
require_dir "$micropython_root"

mkdir -p "$output_dir"

echo "Cleaning previous Flipper Zero outputs and build directory..."
rm -f "$output_dir"/Picoware-FlipperZero.*
rm -rf "$build_dir"

echo "Cleaning staged MicroPython modules..."
for module_path in \
    main.py \
    picoware \
    picoware_boards \
    Flipper \
    flipper \
    engine \
    view \
    view_manager \
    input \
    lcd \
    vector \
    response \
    font \
    auto_complete \
    log \
    sd \
    jsmn \
    mjs \
    mmbasic \
    vt \
    textbox \
    usb_video \
    video \
    JPEGDEC \
    shared_lcd \
    input \
    battery \
    rfcore \
    sd \
    Flipper; do
    rm -rf "$micropython_dir/modules/$module_path"
done

echo "Installing Flipper Zero C modules into MicroPython ports/stm32/modules..."

mkdir -p "$micropython_dir/modules/Flipper"

# Copy entire Flipper module directory (includes micropython.mk orchestrator)
cp -r "$flipper_src_dir/"* "$micropython_dir/modules/Flipper/"

# Shared C modules
stage_module_dir "auto_complete"
stage_module_dir "lcd"
stage_module_dir "font"
stage_module_dir "log"
stage_module_dir "input"
stage_module_dir "view"
stage_module_dir "view_manager"
stage_module_dir "vector"
stage_module_dir "vt"
stage_module_dir "response"
stage_module_dir "picoware_boards"
stage_module_dir "jsmn"
stage_module_dir "mjs"
stage_module_dir "mmbasic"
stage_module_dir "engine"
stage_module_dir "textbox"
stage_module_dir "usb_video"
stage_module_dir "JPEGDEC"
stage_module_dir "video"

# Remove shared module .mk files — Flipper's top-level mk orchestrates everything
for dir in auto_complete lcd font log vector vt response picoware_boards jsmn mjs engine textbox usb_video video view view_manager input; do
    rm -f "$micropython_dir/modules/$dir/micropython.mk"
    rm -f "$micropython_dir/modules/$dir/micropython.cmake"
done

echo "Setting up Flipper Zero board definition in MicroPython STM32 port..."
flipper_board_dir="$micropython_dir/boards/FLIPPER_ZERO"
mkdir -p "$flipper_board_dir"
cp "$flipper_src_dir/mpconfigboard.h" "$flipper_board_dir/mpconfigboard.h"
cp "$flipper_src_dir/board/mpconfigboard.mk" "$flipper_board_dir/mpconfigboard.mk"
cp "$flipper_src_dir/board/pins.csv" "$flipper_board_dir/pins.csv"
cp "$flipper_src_dir/board/board.json" "$flipper_board_dir/board.json"
cp "$flipper_src_dir/board/stm32wbxx_hal_conf.h" "$flipper_board_dir/stm32wbxx_hal_conf.h"
cp "$flipper_src_dir/board/manifest.py" "$flipper_board_dir/manifest.py"
cp "$flipper_src_dir/board/board_init.c" "$flipper_board_dir/board_init.c"
cp "$flipper_src_dir/board/flipper_zero.ld" "$flipper_board_dir/flipper_zero.ld"

echo "Applying Flipper overlay to MicroPython STM32 port files..."
overlay_dir="$flipper_src_dir/overlay/ports/stm32"
if [ -f "$overlay_dir/rfcore.c" ]; then
    cp "$overlay_dir/rfcore.c" "$micropython_dir/rfcore.c"
fi
if [ -f "$overlay_dir/mpconfigboard_common.h" ]; then
    cp "$overlay_dir/mpconfigboard_common.h" "$micropython_dir/mpconfigboard_common.h"
fi

echo "Building mpy-cross with native toolchain..."
cd "$micropython_root"
make -C mpy-cross clean
make -C mpy-cross -j4

echo "Staging picoware into flash (frozen, no SD card needed)..."
rm -rf "$output_dir/sd"
freeze_dir="$micropython_dir/modules/flash"
rm -rf "$freeze_dir"
mkdir -p "$freeze_dir"
rsync_exclude_args=()
for exclude_path in "${freeze_excludes[@]}"; do
    rsync_exclude_args+=(--exclude="$exclude_path")
done
rsync -a "${rsync_exclude_args[@]}" \
    "$picoware_dir/src/MicroPython/picoware/" "$freeze_dir/picoware/"
cp "$picoware_dir/src/MicroPython/main.py" "$freeze_dir/main.py"
find "$freeze_dir" -name "__pycache__" -type d -exec rm -rf {} + 2>/dev/null || true
find "$freeze_dir" -name ".DS_Store" -delete 2>/dev/null || true

printf 'Flipper Zero application flash limit: %d bytes (860 KiB).\n' "$flash_max_bytes"
echo "Starting Flipper Zero firmware build..."
cd "$micropython_dir"

make BOARD=FLIPPER_ZERO \
    USER_C_MODULES="$micropython_dir/modules" \
    CFLAGS_EXTRA="-DFLIPPER_ZERO" \
    clean

if ! make -j BOARD=FLIPPER_ZERO \
    USER_C_MODULES="$micropython_dir/modules" \
    CFLAGS_EXTRA="-DFLIPPER_ZERO" \
    LTO=1; then
    if [ -f "$build_dir/firmware.elf" ]; then
        report_flash_usage || exit 1
    fi
    exit 1
fi

report_flash_usage

echo "Copying build artifacts..."
cp "$build_dir/firmware.dfu" "$output_dir/Picoware-FlipperZero.dfu" 2>/dev/null || true

echo "Flipper Zero build complete."