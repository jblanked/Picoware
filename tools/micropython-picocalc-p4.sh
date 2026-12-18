#!/bin/bash
set -euo pipefail


if [ "$(uname -s)" = "Darwin" ] && [ "$(uname -m)" = "arm64" ]; then
     echo "Detected Apple Silicon. Running flash under Rosetta (x86_64)..."
     export PATH="/opt/homebrew/opt/python@3.11/libexec/bin:$PATH"
     export PICOCALC_P4_ROSETTA_REEXEC=1
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
action="${1:-build}"

case "$action" in
    build)
        if [ "$#" -gt 0 ]; then
            shift
        fi
        exec bash "$script_dir/micropython-picocalc-p4-build.sh" "$@"
        ;;
    flash)
        if [ "$#" -gt 0 ]; then
            shift
        fi
        exec bash "$script_dir/micropython-picocalc-p4-flash.sh" "$@"
        ;;
    *)
        echo "Usage: bash tools/micropython-picocalc-p4.sh [build|flash] [options]"
        exit 1
        ;;
esac
