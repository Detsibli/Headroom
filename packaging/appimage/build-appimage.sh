#!/usr/bin/env bash
# Makes the AppImage and the portable tarball from a Headroom build configured
# with -DCMAKE_INSTALL_PREFIX=/usr. Used by .github/workflows/build.yml on
# Ubuntu; downloads linuxdeploy and its Qt plugin.
#   packaging/appimage/build-appimage.sh <build folder> <version> [owner/repo]
set -euo pipefail

build=$(realpath "$1")
version=$2
repository=${3:-}
source=$(realpath "$(dirname "${BASH_SOURCE[0]}")/../..")
work=$PWD
appdir=$work/AppDir
qtplugins=$(qmake6 -query QT_INSTALL_PLUGINS)

rm -rf "$appdir"
DESTDIR="$appdir" cmake --install "$build"
mkdir -p "$appdir/apprun-hooks"
cp "$source/packaging/appimage/headroom-hook.sh" "$appdir/apprun-hooks/"

tools=$work/appimage-tools
mkdir -p "$tools"
for tool in linuxdeploy/linuxdeploy-x86_64.AppImage linuxdeploy-plugin-qt/linuxdeploy-plugin-qt-x86_64.AppImage; do
    curl -fsSL -o "$tools/${tool#*/}" "https://github.com/linuxdeploy/${tool%%/*}/releases/download/continuous/${tool#*/}"
    chmod +x "$tools/${tool#*/}"
done
export PATH="$tools:$PATH"
# No FUSE in containers
export APPIMAGE_EXTRACT_AND_RUN=1

export QMAKE=qmake6
# The QML imports to bundle are read from Headroom's QML files
export QML_SOURCES_PATHS="$source/src/contents/ui"
export EXTRA_QT_MODULES="svg"
# Besides X11 (linuxdeploy's only one by default): native Wayland, so it doesn't
# need XWayland, and offscreen, for running it without a display (CI, --version)
extra_platforms=()
for plugin in "$qtplugins"/platforms/libqwayland*.so "$qtplugins/platforms/libqoffscreen.so"; do
    [ -f "$plugin" ] && extra_platforms+=("$(basename "$plugin")")
done
EXTRA_PLATFORM_PLUGINS=$(IFS=';'; echo "${extra_platforms[*]}")
export EXTRA_PLATFORM_PLUGINS
echo "Extra platform plugins: $EXTRA_PLATFORM_PLUGINS"

linuxdeploy-x86_64.AppImage --appdir "$appdir" \
    --desktop-file "$appdir/usr/share/applications/io.github.detsibli.Headroom.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/scalable/apps/headroom.svg" \
    --executable "$appdir/usr/bin/headroom" \
    --executable "$appdir/usr/bin/headsetcontrol" \
    --plugin qt

# The settings portal's Qt theme, for light and dark mode (see headroom-hook.sh)
extra=()
if [ -f "$qtplugins/platformthemes/libqxdgdesktopportal.so" ]; then
    mkdir -p "$appdir/usr/plugins/platformthemes"
    cp "$qtplugins/platformthemes/libqxdgdesktopportal.so" "$appdir/usr/plugins/platformthemes/"
    extra+=(--deploy-deps-only "$appdir/usr/plugins/platformthemes")
fi
# What the Wayland plugin loads: window decorations, shell protocols, GPU buffers
for dir in wayland-shell-integration wayland-decoration-client wayland-graphics-integration-client; do
    if [ -d "$qtplugins/$dir" ] && [ ! -d "$appdir/usr/plugins/$dir" ]; then
        cp -r "$qtplugins/$dir" "$appdir/usr/plugins/"
        extra+=(--deploy-deps-only "$appdir/usr/plugins/$dir")
    fi
done
for platform in xcb ${extra_platforms[@]+"${extra_platforms[@]}"}; do
    case "$platform" in xcb) platform=libqxcb.so ;; esac
    [ -f "$appdir/usr/plugins/platforms/$platform" ] || echo "::warning::$platform wasn't bundled"
done

# AppImageUpdate and app stores find new versions on the GitHub releases
if [ -n "$repository" ]; then
    export LDAI_UPDATE_INFORMATION="gh-releases-zsync|${repository%%/*}|${repository#*/}|latest|Headroom-*x86_64.AppImage.zsync"
    export UPDATE_INFORMATION="$LDAI_UPDATE_INFORMATION"
fi
export LINUXDEPLOY_OUTPUT_VERSION="$version"
linuxdeploy-x86_64.AppImage --appdir "$appdir" ${extra[@]+"${extra[@]}"} --output appimage

# The same files as a plain folder, started with its AppRun
tar -C "$work" --transform "s|^AppDir|headroom-$version|" -czf "headroom-$version-x86_64.tar.gz" AppDir

ls -l Headroom-*.AppImage* "headroom-$version-x86_64.tar.gz"
