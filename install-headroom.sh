#!/usr/bin/env bash
# Builds and installs Headroom to /usr/local. Headroom's build downloads and builds
# HeadsetControl 4.3.0 and installs it too, with the udev rules for both.
# build/install_manifest.txt lists every installed file, for removal.
set -euo pipefail

# This script's own folder holds Headroom, whatever the folder is called
APP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "==> Installing build dependencies (asks for your sudo password)"
sudo apt-get update
sudo apt-get install -y \
  build-essential cmake git gettext patch libhidapi-dev \
  extra-cmake-modules qt6-base-dev qt6-declarative-dev \
  libkirigami-dev kirigami-addons-dev \
  libkf6i18n-dev libkf6coreaddons-dev libkf6config-dev libkf6dbusaddons-dev \
  libkf6notifications-dev libkf6iconthemes-dev libkf6statusnotifieritem-dev \
  libkf6notifyconfig-dev libkf6archive-dev \
  qml6-module-org-kde-kirigami \
  qml6-module-org-kde-kirigamiaddons-settings \
  qml6-module-org-kde-kirigamiaddons-formcard \
  qml6-module-org-kde-kirigamiaddons-statefulapp \
  qml6-module-qtquick-dialogs qml6-module-qtquick-templates

echo "==> Building Headroom (downloads and builds HeadsetControl too)"
cmake -S "$APP" -B "$APP/build" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build "$APP/build" -j"$(nproc)"
sudo cmake --install "$APP/build"

echo
echo "==> Done. Testing headsetcontrol:"
headsetcontrol -b || echo "(If this says permission denied, unplug and replug the G733 dongle.)"
echo
echo "Launch 'Headroom' from the app menu, or run: headroom"
