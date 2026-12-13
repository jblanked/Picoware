#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
export PICOWARE_STUDIO_BUILD_DIR=${PICOWARE_STUDIO_BUILD_DIR:-"$root/build/scene-studio"}
exec sh "$root/scene_studio/start-editor.sh" "$@"
