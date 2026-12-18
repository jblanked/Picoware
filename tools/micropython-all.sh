#!/bin/sh
# Script to build and install the MicroPython version of Picoware 
echo "Building MicroPython Picoware firmware..."

# set your locations
picoware_dir="/Users/user/Desktop/Picoware"

echo "Using Picoware directory: $picoware_dir"

# PicoCalc
echo "Starting PicoCalc Pico build process..."
bash "$picoware_dir"/tools/micropython-picocalc-pico.sh

echo "Starting PicoCalc Pico W build process..."
bash "$picoware_dir"/tools/micropython-picocalc-pico-w.sh

echo "Starting PicoCalc Pico 2 build process..."
bash "$picoware_dir"/tools/micropython-picocalc-pico2.sh

echo "Starting PicoCalc Pico 2W build process..."
bash "$picoware_dir"/tools/micropython-picocalc-pico2-w.sh

echo "Starting PicoCalc Pimoroni 2W build process..."
bash "$picoware_dir"/tools/micropython-picocalc-pimoroni-2w.sh

echo "Starting PicoCalc P4 build process..."
bash "$picoware_dir"/tools/micropython-picocalc-p4.sh

# PicoDuo
echo "Starting PicoDuo build process..."
bash "$picoware_dir"/tools/micropython-pico-duo-pico2-w.sh

# Waveshare 1.28/1.69/1.43/3.49
echo "Starting Waveshare 1.28 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-1.28.sh

echo "Starting Waveshare 1.69 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-1.69.sh

echo "Starting Waveshare 1.43 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-1.43.sh

echo "Starting Waveshare 3.49 build process..."
bash "$picoware_dir"/tools/micropython-waveshare-3.49.sh

# CrowPanel
echo "Starting CrowPanel 10.1 build process..."
bash "$picoware_dir"/tools/micropython-crowpanel.sh

echo "Starting CrowPanel Watch 2.01 build process..."
bash "$picoware_dir"/tools/micropython-crowpanel-watch.sh

echo "Starting Cardputer and Cardputer-ADV build process..."
bash "$picoware_dir"/tools/micropython-cardputer.sh

echo "Starting Cardputer-Zero build process..."
bash "$picoware_dir"/tools/cardputer-zero.sh package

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

echo "Starting Poom build process..."
bash "$picoware_dir"/tools/micropython-poom.sh

echo "Starting Desktop build process..."
bash "$picoware_dir"/tools/micropython-desktop.sh

echo "---------------------------------------"
echo "All MicroPython Picoware builds completed successfully!"