#!/bin/sh
# Script to build and deploy the Picoware Zero application
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
picoware_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)

zero_dir="${ZERO_DIR:-$picoware_dir/src/MicroPython/Cardputer/Zero}"
output_dir="${ZERO_OUTPUT_DIR:-$picoware_dir/builds/MicroPython}"

package_preset="${WORKFLOW_PRESET:-cp0-cross-package}"
remote_user="${REMOTE_USER:-}"
remote_host="${REMOTE_HOST:-}"
remote_dir="${REMOTE_DIR:-}"

require_cmd() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "ERROR: Missing command: $1" >&2
        exit 1
    fi
}

require_dir() {
    if [ ! -d "$1" ]; then
        echo "ERROR: Missing directory: $1" >&2
        exit 1
    fi
}

setup_dirs() {
    require_dir "$zero_dir"
    mkdir -p "$output_dir"
}

# Device builds need the cross toolchain and the BSP sysroot.
setup_cross() {
    require_cmd cmake
    require_cmd ninja
    require_cmd aarch64-linux-gnu-gcc
    require_cmd aarch64-linux-gnu-g++
    require_cmd dpkg-deb
    if [ ! -d "$zero_dir/.cache/sdk_bsp-src" ]; then
        echo "BSP missing, CMake will download sdk_bsp.tar.gz (~415 MB)."
    fi
}

build_desktop() {
    setup_dirs
    require_cmd cmake
    cd "$zero_dir"
    cmake --preset darwin-arm64
    cmake --build --preset darwin-arm64-dbg
    cp "$zero_dir/build/darwin-arm64/Debug/picoware_zero" "$output_dir/picoware-zero-desktop"
    echo "Desktop app: $output_dir/picoware-zero-desktop"
}

build_device() {
    setup_dirs
    setup_cross
    cd "$zero_dir"
    cmake --preset cp0-cross
    cmake --build --preset cp0-cross-dbg
    cp "$zero_dir/build/cp0-cross/Debug/picoware_zero" "$output_dir/picoware-zero-device"
    echo "Device binary: $output_dir/picoware-zero-device"
}

# Build the aarch64 MicroPython runtime the package installs.
build_runtime() {
    setup_dirs
    setup_cross
    sh "$script_dir/micropython-device.sh" build
}

package_device() {
    setup_dirs
    setup_cross
    require_cmd dpkg-deb
    build_runtime
    cd "$zero_dir"
    cmake --workflow --preset "$package_preset"
    deb=$(ls -t "$zero_dir"/dist/Picoware-Zero_*_arm64.deb | head -1)
    cp "$deb" "$output_dir/"
    echo "Package: $output_dir/$(basename "$deb")"
}

deploy_device() {
    setup_dirs
    deb=$(ls -t "$zero_dir"/dist/Picoware-Zero_*_arm64.deb | head -1)
    if [ -z "$remote_user" ] || [ -z "$remote_host" ]; then
        echo "Set REMOTE_USER and REMOTE_HOST, e.g." >&2
        echo "  REMOTE_USER=pi REMOTE_HOST=cardputer-zero.local ./tools/cardputer-zero.sh deploy" >&2
        exit 1
    fi
    [ -n "$remote_dir" ] || remote_dir="/home/$remote_user"
    scp "$deb" "$remote_user@$remote_host:$remote_dir"
    ssh "$remote_user@$remote_host" \
        "sudo apt install --reinstall --no-install-recommends -y '$remote_dir/$(basename "$deb")'"
}

run_simulator() {
    setup_dirs
    if [ "$#" -eq 0 ]; then
        set -- --viewer
    fi
    exec sh "$picoware_dir/tools/run-micropython-desktop.sh" --board cardputer-zero "$@"
}

validate() {
    setup_dirs
    validator="$zero_dir/.agents/skills/cardputerzero-package-release/scripts/validate_app_builder.cmake"
    deb=$(ls -t "$zero_dir"/dist/Picoware-Zero_*_arm64.deb 2>/dev/null | head -1)
    if [ -n "$deb" ]; then
        cmake "-DPACKAGE_FILE=$deb" -P "$validator"
    else
        cmake -P "$validator"
    fi
}

usage() {
    cat <<'EOF'
Usage: tools/cardputer-zero.sh <command>

  desktop    Build the SDL desktop app (darwin-arm64 preset)
  device     Cross-compile for the device (cp0-cross)
  runtime    Build the aarch64 MicroPython runtime (micropython-device.sh)
  package    Build the ARM64 .deb (cp0-cross-package workflow)
  deploy     Copy and install the .deb on the device
  sim        Run the Picoware simulator at 320x170 (cardputer-zero)
  validate   Validate app-builder.json and the built package

Environment overrides:
  ZERO_DIR, ZERO_OUTPUT_DIR
  WORKFLOW_PRESET (default cp0-cross-package)
  REMOTE_USER, REMOTE_HOST, REMOTE_DIR

Prerequisites:
  brew tap messense/macos-cross-toolchains
  brew trust messense/macos-cross-toolchains
  brew install aarch64-unknown-linux-gnu cmake ninja dpkg
EOF
}

command="${1:-help}"
shift || true

case "$command" in
    desktop) build_desktop "$@" ;;
    device) build_device "$@" ;;
    package) package_device "$@" ;;
    runtime) build_runtime "$@" ;;
    deploy) deploy_device "$@" ;;
    sim) run_simulator "$@" ;;
    validate) validate "$@" ;;
    help | *) usage ;;
esac