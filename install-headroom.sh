#!/usr/bin/env bash
# Installs Headroom on whatever Linux you run: it reads /etc/os-release, installs
# the build tools your distribution needs, builds a package of its own kind
# (.deb, .rpm or Arch package) and installs that, so your package manager can
# update or remove it later. HeadsetControl and the udev rules come with it.
#
#   ./install-headroom.sh                  build from this folder and install
#   ./install-headroom.sh --release        install the latest release from GitHub, no building
#   ./install-headroom.sh --package-only   build the package, don't install it
#   ./install-headroom.sh --local          build and install to /usr/local (any distribution)
#   ./install-headroom.sh --uninstall      remove Headroom, however this script installed it
#
# Before installing, it removes earlier installs that would get in the way: builds
# put in /usr/local with `make install`, under Headroom's old name HeadsetKontrol too.
#   ./install-headroom.sh --dry-run ...    show what would happen, change nothing
#
# Debian, Ubuntu and their relatives (Mint, Pop!_OS, KDE neon...), Fedora and
# its relatives, and Arch and its relatives (Manjaro, EndeavourOS, CachyOS...)
# get a native package. Anywhere else, --release installs the AppImage.
set -euo pipefail

REPO="Detsibli/Headroom"
APP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# A folder of its own, apart from a development build in build/
BUILD="${HEADROOM_BUILD_DIR:-$APP/build-install}"
# For trying out another distribution's path: HEADROOM_OS_RELEASE=<an os-release file>
OS_RELEASE="${HEADROOM_OS_RELEASE:-/etc/os-release}"

mode=native
dry_run=0
assume_yes=0
prefix=/usr/local

usage() { sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; }

while [ $# -gt 0 ]; do
    case "$1" in
        --release) mode=release ;;
        --package-only) mode=package ;;
        --local) mode=local ;;
        --prefix) prefix="${2:?--prefix needs a folder}"; shift ;;
        --uninstall) mode=uninstall ;;
        --dry-run) dry_run=1 ;;
        -y|--yes) assume_yes=1 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

say() { printf '\033[1m==> %s\033[0m\n' "$*" >&2; }
warn() { printf '\033[1;33mWarning:\033[0m %s\n' "$*" >&2; }
die() { printf '\033[1;31mError:\033[0m %s\n' "$*" >&2; exit 1; }

# Runs a command that changes something, or only shows it with --dry-run
run() {
    if [ "$dry_run" = 1 ]; then
        printf '    would run: %s\n' "$*" >&2
    else
        "$@"
    fi
}
# The same, in a folder
run_in() {
    local dir="$1"; shift
    if [ "$dry_run" = 1 ]; then
        printf '    would run in %s: %s\n' "$dir" "$*" >&2
    else
        (cd "$dir" && "$@")
    fi
}
# The same, as root (asks for your password through sudo)
as_root() {
    if [ "$(id -u)" = 0 ]; then
        run "$@"
    elif command -v sudo >/dev/null; then
        run sudo "$@"
    else
        die "This needs root, and sudo isn't installed. Run it as root, or install sudo."
    fi
}

version_ge() { [ "$(printf '%s\n%s\n' "$1" "$2" | sort -V | head -n1)" = "$2" ]; }

# ---------------------------------------------------------------------------
# Which distribution

[ -r "$OS_RELEASE" ] || die "Can't tell which distribution this is (no $OS_RELEASE)."
# shellcheck disable=SC1091
os_id=$(. "$OS_RELEASE" && echo "${ID:-linux}")
os_like=$(. "$OS_RELEASE" && echo "${ID_LIKE:-}")
os_version=$(. "$OS_RELEASE" && echo "${VERSION_ID:-}")
os_name=$(. "$OS_RELEASE" && echo "${PRETTY_NAME:-$os_id}")
ubuntu_codename=$(. "$OS_RELEASE" && echo "${UBUNTU_CODENAME:-}")
machine=$(uname -m)

family=other
case " $os_id $os_like " in
    *" ubuntu "*|*" debian "*) family=debian ;;
    *" fedora "*) family=fedora ;;
    *" arch "*|*" archlinux "*) family=arch ;;
esac
# Fedora's relatives that follow RHEL (CentOS, Alma, Rocky) have no KDE Frameworks 6
case " $os_id " in *" rhel "*|*" centos "*|*" almalinux "*|*" rocky "*) family=other ;; esac

say "This is $os_name ($machine)"

# Old releases have no Qt 6 / KDE Frameworks 6 packages to build with
too_old=""
case "$os_id" in
    ubuntu) version_ge "$os_version" 24.10 || too_old="Ubuntu $os_version" ;;
    debian) [ -z "$os_version" ] || version_ge "$os_version" 13 || too_old="Debian $os_version" ;;
    fedora) version_ge "$os_version" 40 || too_old="Fedora $os_version" ;;
esac
# Relatives of older Ubuntus (Mint 21-22, Pop!_OS 22.04, Zorin 17...)
case "$ubuntu_codename" in focal|jammy|noble) too_old="$os_name (based on Ubuntu $ubuntu_codename)" ;; esac

# ---------------------------------------------------------------------------
# What each family needs to build Headroom (the same lists GitHub builds with)

deb_build=(build-essential cmake git gettext patch file dpkg-dev libhidapi-dev
    extra-cmake-modules qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qmake6
    qt6-svg-plugins libkirigami-dev kirigami-addons-dev
    libkf6i18n-dev libkf6coreaddons-dev libkf6config-dev libkf6dbusaddons-dev
    libkf6notifications-dev libkf6iconthemes-dev libkf6statusnotifieritem-dev
    libkf6notifyconfig-dev libkf6archive-dev
    qml6-module-org-kde-kirigami qml6-module-org-kde-kirigamiaddons-settings
    qml6-module-org-kde-kirigamiaddons-formcard qml6-module-org-kde-kirigamiaddons-statefulapp
    qml6-module-qtquick-dialogs qml6-module-qtquick-templates)
rpm_build=(gcc-c++ cmake git gettext patch rpm-build hidapi-devel
    extra-cmake-modules qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel
    kf6-kirigami-devel kf6-kirigami-addons-devel kf6-ki18n-devel kf6-kcoreaddons-devel
    kf6-kconfig-devel kf6-kdbusaddons-devel kf6-knotifications-devel kf6-kiconthemes-devel
    kf6-kstatusnotifieritem-devel kf6-knotifyconfig-devel kf6-karchive-devel)
arch_build=(base-devel cmake extra-cmake-modules patch git qt6-base qt6-declarative
    kirigami kirigami-addons ki18n kcoreaddons kconfig kdbusaddons knotifications
    kiconthemes kstatusnotifieritem knotifyconfig karchive hidapi libpulse)

# Installs whichever of the build tools are missing
install_build_deps() {
    local missing=()
    case "$family" in
        debian)
            for p in "${deb_build[@]}"; do
                dpkg-query -W -f='${Status}' "$p" 2>/dev/null | grep -q "install ok installed" || missing+=("$p")
            done
            if [ ${#missing[@]} -gt 0 ]; then
                say "Installing ${#missing[@]} build tools: ${missing[*]}"
                as_root apt-get update
                as_root apt-get install -y "${missing[@]}"
            fi ;;
        fedora)
            for p in "${rpm_build[@]}"; do rpm -q "$p" >/dev/null 2>&1 || missing+=("$p"); done
            if [ ${#missing[@]} -gt 0 ]; then
                say "Installing ${#missing[@]} build tools: ${missing[*]}"
                as_root dnf install -y --setopt=install_weak_deps=False "${missing[@]}"
            fi ;;
        arch)
            mapfile -t missing < <(pacman -T "${arch_build[@]}" 2>/dev/null || true)
            if [ ${#missing[@]} -gt 0 ]; then
                say "Installing ${#missing[@]} build tools: ${missing[*]}"
                as_root pacman -S --needed --noconfirm "${missing[@]}"
            fi ;;
        *) return 0 ;;
    esac
    [ ${#missing[@]} -gt 0 ] || say "Build tools: all there"
}

project_version() { sed -n 's/^project(Headroom VERSION \([0-9.]*\).*/\1/p' "$APP/CMakeLists.txt"; }

configure_and_build() {
    say "Building Headroom $(project_version) (fetches and builds HeadsetControl too)"
    # shellcheck disable=SC2086
    run cmake -S "$APP" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$1" \
        -DBUILD_TESTING=OFF ${HEADROOM_CMAKE_ARGS:-}
    run cmake --build "$BUILD" -j"$(nproc)"
}

# Builds this family's package into $package
build_package() {
    [ -f "$APP/CMakeLists.txt" ] || die "Run this from Headroom's source folder, or use --release."
    case "$family" in
        debian)
            local distro="$os_id$os_version"
            HEADROOM_CMAKE_ARGS="${HEADROOM_CMAKE_ARGS:-} -DHEADROOM_PACKAGE_DISTRO=$distro" configure_and_build /usr
            run rm -f "$BUILD"/headroom_*.deb
            run_in "$BUILD" cpack -G DEB
            package=$(ls -t "$BUILD"/headroom_*.deb 2>/dev/null | head -n1 || true) ;;
        fedora)
            configure_and_build /usr
            run rm -f "$BUILD"/headroom-*.rpm
            run_in "$BUILD" cpack -G RPM
            package=$(ls -t "$BUILD"/headroom-*.rpm 2>/dev/null | head -n1 || true) ;;
        arch)
            if [ "$(id -u)" = 0 ]; then
                [ "$dry_run" = 1 ] || die "makepkg won't run as root: run this as your own user."
                warn "makepkg won't run as root: run this as your own user."
            fi
            local version work
            version=$(project_version)
            work="$BUILD/arch"
            say "Building the Arch package $version"
            run rm -rf "$work"
            run mkdir -p "$work"
            # This folder's source, laid out like GitHub's tag tarball
            run tar -C "$APP/.." --exclude-vcs --exclude="$(basename "$APP")/build*" \
                --transform "s|^$(basename "$APP")|Headroom-$version|" \
                -czf "$work/headroom-$version.tar.gz" "$(basename "$APP")"
            if [ "$dry_run" = 1 ]; then
                echo "    would write: $work/PKGBUILD (version $version)"
            else
                sed "s/^pkgver=.*/pkgver=$version/" "$APP/packaging/arch/PKGBUILD" > "$work/PKGBUILD"
            fi
            run_in "$work" makepkg --noconfirm
            package=$(ls -t "$work"/headroom-*.pkg.tar.zst 2>/dev/null | head -n1 || true) ;;
    esac
    if [ "$dry_run" = 1 ]; then
        case "$family" in
            debian) package="$BUILD/headroom_$(project_version)_$os_id${os_version}_amd64.deb" ;;
            fedora) package="$BUILD/headroom-$(project_version)-1.x86_64.rpm" ;;
            arch) package="$BUILD/arch/headroom-$(project_version)-1-x86_64.pkg.tar.zst" ;;
        esac
    elif [ -z "${package:-}" ] || [ ! -f "$package" ]; then
        die "The package wasn't made; see the messages above."
    fi
}

# Earlier installs that would get in the way: builds installed with `make install`
# to /usr/local (found before the package, so they'd keep running), including the
# program's old name, HeadsetKontrol, and the HeadsetControl that came with it
remove_old_installs() {
    local old=() f
    while IFS= read -r -d '' f; do old+=("$f"); done < <({
        find /usr/local/bin /usr/local/share/applications /usr/local/share/icons \
            /usr/local/share/knotifications6 /usr/local/share/locale /usr/local/share/metainfo \
            /usr/local/lib /usr/local/include \
            \( -name headroom -o -name headsetkontrol -o -name headsetcontrol \
               -o -name 'headroom.*' -o -name 'headroom-*' -o -name 'headsetkontrol*' \
               -o -name 'io.github.detsibli.Headroom*' -o -name 'libheadsetcontrol*' \
               -o -name 70-headsets.rules \) -print0 -prune 2>/dev/null || true
        # Per-headset wheel rules the old HeadsetKontrol wrote
        find /etc/udev/rules.d -maxdepth 1 -name '70-headsetkontrol-wheel-*.rules' -print0 2>/dev/null || true
    } | sort -zu)
    [ ${#old[@]} -gt 0 ] || return 0
    say "Removing an earlier install (${#old[@]} files and folders):"
    printf '    %s\n' "${old[@]}" >&2
    as_root rm -rf "${old[@]}"
    run rm -f "$BUILD/.headroom-local-install"
    if command -v udevadm >/dev/null; then as_root udevadm control --reload; fi
    command -v update-desktop-database >/dev/null && as_root update-desktop-database -q /usr/local/share/applications 2>/dev/null || true
    command -v gtk-update-icon-cache >/dev/null && as_root gtk-update-icon-cache -q -t /usr/local/share/icons/hicolor 2>/dev/null || true
}

install_package() {
    local file="$1"
    say "Installing $(basename "$file")"
    case "$file" in
        *.deb) as_root apt-get install -y "$file" ;;
        *.rpm) as_root dnf install -y "$file" ;;
        *.pkg.tar.zst) as_root pacman -U --noconfirm "$file" ;;
    esac
}

finish() {
    echo
    say "Done"
    echo "Unplug and replug your headset's dongle once, so the new device permissions apply."
    echo "Then open Headroom from your app menu, or run: headroom"
}

# ---------------------------------------------------------------------------
# --release: the matching file from the latest GitHub release

from_release() {
    command -v curl >/dev/null || die "--release needs curl."
    [ "$machine" = x86_64 ] || die "Releases are built for x86_64 only. Build it here instead (run without --release)."
    say "Looking up the latest release of $REPO"
    local json
    json=$(curl -fsSL "https://api.github.com/repos/$REPO/releases/latest") \
        || die "No release found on GitHub yet. Build from source instead (run without --release)."
    local tag assets
    tag=$(printf '%s' "$json" | grep -m1 '"tag_name"' | sed 's/.*"tag_name": *"\([^"]*\)".*/\1/')
    assets=$(printf '%s' "$json" | grep '"browser_download_url"' | sed 's/.*"browser_download_url": *"\([^"]*\)".*/\1/')
    [ -n "$tag" ] || die "Couldn't read the release from GitHub."
    say "Latest release: $tag"

    local want=""
    case "$family" in
        debian)
            # Built for Ubuntu releases: Ubuntu itself, or a relative that says which Ubuntu it's based on
            local base=""
            if [ "$os_id" = ubuntu ]; then base="$os_version"; fi
            if [ -z "$base" ] && [ -n "$ubuntu_codename" ]; then
                case "$ubuntu_codename" in resolute) base=26.04 ;; stonking) base=26.10 ;; esac
            fi
            [ -n "$base" ] && want=$(printf '%s\n' "$assets" | grep "_ubuntu${base}_amd64\.deb$" || true) ;;
        fedora) want=$(printf '%s\n' "$assets" | grep '\.x86_64\.rpm$' | head -n1 || true) ;;
        arch) want=$(printf '%s\n' "$assets" | grep 'x86_64\.pkg\.tar\.zst$' | head -n1 || true) ;;
    esac

    dir=$(mktemp -d)
    trap 'rm -rf "$dir"' EXIT
    run curl -fsSL -o "$dir/SHA256SUMS" "$(printf '%s\n' "$assets" | grep '/SHA256SUMS$')"

    fetch() {
        say "Downloading $(basename "$1")"
        run curl -fL --progress-bar -o "$dir/$(basename "$1")" "$1"
        if [ "$dry_run" = 0 ]; then
            (cd "$dir" && grep " $(basename "$1")\$" SHA256SUMS | sha256sum -c --quiet -) \
                || die "$(basename "$1") doesn't match its checksum; not installing it."
        fi
    }

    remove_old_installs
    if [ -n "$want" ]; then
        fetch "$want"
        install_package "$dir/$(basename "$want")"
        finish
        return
    fi

    # Anything else: the AppImage, for this user, plus the udev rules for the headset
    local appimage rules
    appimage=$(printf '%s\n' "$assets" | grep 'x86_64\.AppImage$' | head -n1 || true)
    rules=$(printf '%s\n' "$assets" | grep '/70-headroom\.rules$' || true)
    [ -n "$appimage" ] || die "This release has no AppImage."
    say "No package for $os_name: installing the AppImage"
    fetch "$appimage"
    [ -z "$rules" ] || fetch "$rules"
    run mkdir -p "$HOME/.local/bin" "$HOME/.local/share/applications"
    run install -m 755 "$dir/$(basename "$appimage")" "$HOME/.local/bin/Headroom.AppImage"
    if [ "$dry_run" = 0 ]; then
        cat > "$HOME/.local/share/applications/io.github.detsibli.Headroom.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Headroom
Comment=Battery, lights and a Game/Chat wheel for your headset
Exec="$HOME/.local/bin/Headroom.AppImage"
Icon=io.github.detsibli.Headroom
Categories=AudioVideo;Audio;Settings;HardwareSettings;
EOF
    else
        echo "    would write: $HOME/.local/share/applications/io.github.detsibli.Headroom.desktop"
    fi
    if [ -n "$rules" ]; then
        say "Letting Headroom reach the headset (udev rules)"
        as_root install -m 644 "$dir/70-headroom.rules" /etc/udev/rules.d/70-headroom.rules
        as_root udevadm control --reload
        as_root udevadm trigger
    fi
    finish
}

# ---------------------------------------------------------------------------
# --uninstall

uninstall() {
    remove_old_installs
    if [ -f "$BUILD/install_manifest.txt" ] && [ -f "$BUILD/.headroom-local-install" ]; then
        say "Removing the files the --local install put in place"
        while IFS= read -r f; do as_root rm -f "$f"; done < "$BUILD/install_manifest.txt"
        run rm -f "$BUILD/.headroom-local-install"
    fi
    local installed=0
    case "$family" in
        debian) dpkg-query -W -f='${Status}' headroom 2>/dev/null | grep -q "install ok installed" && installed=1 ;;
        fedora) rpm -q headroom >/dev/null 2>&1 && installed=1 ;;
        arch) pacman -Q headroom >/dev/null 2>&1 && installed=1 ;;
    esac
    if [ "$installed" = 1 ]; then
        say "Removing the headroom package"
        case "$family" in
            debian) as_root apt-get remove -y headroom ;;
            fedora) as_root dnf remove -y headroom ;;
            arch) as_root pacman -R --noconfirm headroom ;;
        esac
    fi
    if [ -f "$HOME/.local/bin/Headroom.AppImage" ]; then
        say "Removing the AppImage"
        run rm -f "$HOME/.local/bin/Headroom.AppImage" "$HOME/.local/share/applications/io.github.detsibli.Headroom.desktop"
        [ ! -f /etc/udev/rules.d/70-headroom.rules ] || as_root rm -f /etc/udev/rules.d/70-headroom.rules
    fi
    say "Done. Your settings stay in ~/.config/headroomrc and ~/.local/share/headroom."
}

# ---------------------------------------------------------------------------

[ "$dry_run" = 0 ] || say "Dry run: nothing will be changed"

case "$mode" in
    uninstall) uninstall; exit 0 ;;
    release) from_release; exit 0 ;;
esac

if [ -n "$too_old" ]; then
    die "$too_old has no KDE Frameworks 6 to build with. Use the AppImage or Flatpak from
       https://github.com/$REPO/releases (or run: $0 --release)."
fi

if [ "$mode" = local ] || [ "$family" = other ]; then
    if [ "$family" = other ] && [ "$mode" != local ]; then
        die "$os_name has no package recipe here. Either:
       - $0 --release   (installs the AppImage), or
       - install Qt 6, KDE Frameworks 6, Kirigami Addons, hidapi, CMake and
         extra-cmake-modules yourself, then: $0 --local"
    fi
    install_build_deps
    configure_and_build "$prefix"
    remove_old_installs
    say "Installing to $prefix"
    as_root cmake --install "$BUILD"
    run touch "$BUILD/.headroom-local-install"
    finish
    exit 0
fi

install_build_deps
build_package
if [ "$mode" = package ]; then
    say "Package: $package"
    exit 0
fi
remove_old_installs
install_package "$package"
finish
