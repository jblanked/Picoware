#!/bin/sh
# Build from an installed Release target. Leave system glibc and display drivers on the host.
set -eu
build=${1:?Pass a Release build directory}
output=${2:?Pass an output .AppImage filename}
runtime=${3:?Pass the verified x86_64 type2-runtime file}
[ "$(uname -m)" = x86_64 ]
echo "617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46  $runtime" | sha256sum -c -
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
app="$tmp/AppDir"
cmake --install "$build" --config Release --prefix "$app/usr"
cp "$app/usr/share/applications/pico-scene-studio.desktop" "$app"
cp "$app/usr/share/icons/hicolor/512x512/apps/pico-scene-studio.png" "$app"
plugins=$("${QMAKE:-qmake6}" -query QT_INSTALL_PLUGINS)
mkdir -p "$app/usr/lib" "$app/usr/plugins"
cp_plugin() {
    [ -f "$1" ] || return 0
    rel=${1#"$plugins/"}
    mkdir -p "$app/usr/plugins/${rel%/*}"
    cp "$1" "$app/usr/plugins/$rel"
}
for file in "$plugins"/platforms/libqxcb.so "$plugins"/platforms/libqwayland*.so \
    "$plugins"/platforms/libqoffscreen.so "$plugins"/wayland-*-client/*.so \
    "$plugins"/wayland-shell-integration/*.so "$plugins"/xcbglintegrations/*.so \
    "$plugins"/multimedia/*.so "$plugins"/imageformats/libqjpeg.so; do
    cp_plugin "$file"
done
test -f "$app/usr/plugins/platforms/libqxcb.so"
test -f "$app/usr/plugins/platforms/libqoffscreen.so"
find "$app/usr/plugins" "$app/usr/bin" -type f -exec ldd {} \; > "$tmp/deps"
if grep 'not found' "$tmp/deps"; then exit 1; fi
awk '$2=="=>" && $3~/^\// {print $1, $3}' "$tmp/deps" | sort -u > "$tmp/resolved"
while read -r name path; do
    case "$name" in
        */*|ld-linux*|libc.so.*|libdl.so.*|libm.so.*|libpthread.so.*|libresolv.so.*|librt.so.*|libutil.so.*|libGL*.so.*|libEGL*.so.*|libOpenGL.so.*|libdrm*.so.*|libgbm.so.*|libwayland-*.so.*) continue ;;
    esac
    cp -L "$path" "$app/usr/lib/$name"
done < "$tmp/resolved"
printf '[Paths]\nPrefix=..\nPlugins=plugins\n' > "$app/usr/bin/qt.conf"
cat > "$app/AppRun" <<'RUN'
#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
export STUDIO_APPDIR="$here"
export LD_LIBRARY_PATH="$here/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$here/usr/plugins"
exec "$here/usr/bin/pico-scene-studio" "$@"
RUN
chmod +x "$app/AppRun"
mksquashfs "$app" "$tmp/fs" -noappend -all-root -comp gzip -no-progress -quiet
cat "$runtime" "$tmp/fs" > "$tmp/image"
chmod +x "$tmp/image"
mv "$tmp/image" "$output"
sha256sum "$output" > "$output.sha256"
