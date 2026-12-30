#!/bin/bash
# Makes an AppImage from a finished build: one file with Qt, SDL and a sound font for MIDI inside.
#
#   packaging/linux/build-appimage.sh <build folder>
#
# QMAKE chooses the Qt to include. It can be newer than the one the programs were built with, but not older.
# The result runs on the system it is made on and newer ones, so use an old one. Needs the package timgm6mb-soundfont.

set -euo pipefail

source=$(cd "$(dirname "$0")/../.." && pwd)
build=$(cd "$1" && pwd)
export QMAKE=${QMAKE:-$(command -v qmake6)}
appdir=$build/AppDir
tools=$build/appimage-tools
version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
output=$build/homam2-explorer-$version-linux-x64.AppImage

download() {
  local file=$tools/$1 url=$2 sha256=$3
  if [ ! -f "$file" ]; then
    curl --fail --silent --show-error --location --retry 5 --output "$file.part" "$url"
    mv "$file.part" "$file"
  fi
  echo "$sha256  $file" | sha256sum --check --quiet
}

mkdir -p "$tools"
github=https://github.com
download linuxdeploy-x86_64.AppImage \
  $github/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage \
  c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
download linuxdeploy-plugin-qt-x86_64.AppImage \
  $github/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage \
  15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724
# This part starts the AppImage. Without it here, the newest one would be downloaded.
download runtime-x86_64 \
  $github/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
  2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

# AppImageLauncher, where it is installed, takes over the start of all AppImages. Its last stable version (2.2) cannot start
# those with a current runtime. It knows AppImages by three bytes in the header, which nothing else needs to start them.
hide_from_launcher() {
  printf '\0\0\0' | dd of="$1" bs=1 seek=8 conv=notrunc status=none
}

# The tools have to run too. The downloads stay as they are because of the checksums.
mkdir -p "$tools/bin"
for name in linuxdeploy-x86_64.AppImage linuxdeploy-plugin-qt-x86_64.AppImage; do
  cp "$tools/$name" "$tools/bin/"
  hide_from_launcher "$tools/bin/$name"
  chmod +x "$tools/bin/$name"
done

# The programs look for the folder "files" next to them.
rm -rf "$appdir"
cmake --install "$build" --config Release --prefix "$appdir/usr/bin"

# What Qt contains. The licenses of the other libraries are added by linuxdeploy, as Ubuntu has them.
qt_sbom=$("$QMAKE" -query QT_INSTALL_PREFIX)/sbom
for module in qtbase qtsvg qtwayland; do
  install -D -m 644 -t "$appdir/usr/bin/licenses" "$qt_sbom/$module"-[0-9.]*[0-9].spdx
done

sound_font=TimGM6mb.sf2
install -D -m 644 -t "$appdir/usr/share/sounds/sf2" /usr/share/sounds/sf2/$sound_font
install -D -m 644 -t "$appdir/usr/share/doc/timgm6mb-soundfont" /usr/share/doc/timgm6mb-soundfont/copyright

mkdir -p "$appdir/apprun-hooks"
cat > "$appdir/apprun-hooks/homam2-explorer.sh" <<HOOK
# Read by AppRun before it starts the program. A sound font chosen by the user wins. SDL_mixer also needs to be told
# to prefer SDL_SOUNDFONTS to its own default.
export SDL_SOUNDFONTS="\${SDL_SOUNDFONTS:-\$this_dir/usr/share/sounds/sf2/$sound_font}"
export SDL_FORCE_SOUNDFONTS=1
# "homam2-explorer-<version>-linux-x64.AppImage h2x ..." starts the command line program.
if [ "\${1:-}" = h2x ]; then
  shift
  exec "\$this_dir/usr/bin/h2x" "\$@"
fi
HOOK

# The Qt plugin of linuxdeploy adds the drivers of all databases, and fails because some need libraries that are not there.
# It asks qmake where the plugins are, so it gets a folder of links to them with nothing but the driver for SQLite.
qt_plugins=$("$QMAKE" -query QT_INSTALL_PLUGINS)
plugins=$tools/qt-plugins
rm -rf "$plugins"
mkdir -p "$plugins/sqldrivers"
for dir in "$qt_plugins"/*; do
  [ "$(basename "$dir")" = sqldrivers ] || ln -s "$dir" "$plugins/"
done
ln -s "$qt_plugins/sqldrivers/libqsqlite.so" "$plugins/sqldrivers/"
cat > "$tools/bin/qmake" <<WRAPPER
#!/bin/bash
"$QMAKE" "\$@" | sed 's|^QT_INSTALL_PLUGINS:.*|QT_INSTALL_PLUGINS:$plugins|'
WRAPPER
chmod +x "$tools/bin/qmake"

# The tools are AppImages too, and containers cannot mount those.
export APPIMAGE_EXTRACT_AND_RUN=1
export LD_LIBRARY_PATH="$("$QMAKE" -query QT_INSTALL_LIBS)${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so;libqwayland-egl.so;libqwayland-generic.so"
export EXTRA_QT_MODULES=waylandcompositor
export QMAKE=$tools/bin/qmake
export LDAI_RUNTIME_FILE=$tools/runtime-x86_64
export LDAI_OUTPUT=$output

# Left out by default because most systems have it, but the MIDI library cannot even be loaded without it.
jack=$(ldconfig -p | awk '$1 == "libjack.so.0" && /x86-64/ { path = $NF } END { print path }')

rm -f "$build"/homam2-explorer-*.AppImage
cd "$build"
"$tools/bin/linuxdeploy-x86_64.AppImage" --appdir "$appdir" --plugin qt --output appimage \
  --executable "$appdir/usr/bin/h2explorer" --executable "$appdir/usr/bin/h2x" --library "$jack" \
  --desktop-file "$source/packaging/linux/homam2-explorer.desktop" \
  --icon-file "$source/src/app/icon.png" --icon-filename homam2-explorer
hide_from_launcher "$output"
echo "Made $output"
