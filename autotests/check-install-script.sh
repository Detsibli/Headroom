#!/usr/bin/env bash
# install-headroom.sh picks the right path for each distribution. Dry runs with
# made-up /etc/os-release files: nothing is installed or built.
set -uo pipefail
script="$1/install-headroom.sh"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failed=0

# expect <name> <os-release lines> <text the output must contain>
expect() {
    printf '%b' "$2" > "$work/$1"
    local out
    out=$(HEADROOM_OS_RELEASE="$work/$1" HEADROOM_BUILD_DIR="$work/build" "$script" --dry-run 2>&1 | sed 's/\x1b\[[0-9;]*m//g')
    if ! grep -qF -- "$3" <<<"$out"; then
        echo "FAIL $1: expected \"$3\" in:"
        sed 's/^/    /' <<<"$out"
        failed=1
    else
        echo "ok   $1"
    fi
}

expect ubuntu 'ID=ubuntu\nID_LIKE=debian\nVERSION_ID=26.10\nPRETTY_NAME="Ubuntu 26.10"\n' "cpack -G DEB"
expect debian 'ID=debian\nVERSION_ID=13\nPRETTY_NAME="Debian 13"\n' "-DHEADROOM_PACKAGE_DISTRO=debian13"
expect neon 'ID=neon\nID_LIKE="ubuntu debian"\nVERSION_ID=26.04\nUBUNTU_CODENAME=resolute\n' "cpack -G DEB"
expect fedora 'ID=fedora\nVERSION_ID=43\nPRETTY_NAME="Fedora Linux 43"\n' "cpack -G RPM"
expect nobara 'ID=nobara\nID_LIKE="rhel centos fedora"\nVERSION_ID=43\n' "cpack -G RPM"
expect arch 'ID=arch\nPRETTY_NAME="Arch Linux"\n' "makepkg --noconfirm"
expect cachyos 'ID=cachyos\nID_LIKE=arch\n' "makepkg --noconfirm"
expect manjaro 'ID=manjaro\nID_LIKE=arch\n' "pacman -U --noconfirm"
expect old-ubuntu 'ID=ubuntu\nID_LIKE=debian\nVERSION_ID=24.04\n' "has no KDE Frameworks 6"
expect old-mint 'ID=linuxmint\nID_LIKE="ubuntu debian"\nVERSION_ID=22.1\nUBUNTU_CODENAME=noble\n' "has no KDE Frameworks 6"
expect old-fedora 'ID=fedora\nVERSION_ID=39\n' "has no KDE Frameworks 6"
expect opensuse 'ID=opensuse-tumbleweed\nID_LIKE="opensuse suse"\n' "--release   (installs the AppImage)"
expect rocky 'ID=rocky\nID_LIKE="rhel centos fedora"\nVERSION_ID=10\n' "--release   (installs the AppImage)"
exit $failed
