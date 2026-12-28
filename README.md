# Headroom

A headset app for Linux by [Detsibli](https://github.com/Detsibli), built on [HeadsetControl](https://github.com/Sapd/HeadsetControl). It started as a fork of [HeadsetKontrol](https://gitlab.com/TheBill2001/HeadsetKontrol) by Trần Nam Tuấn.

<p align="center">
  <img src="screenshots/headsets.png" width="32%" alt="Every headset with its battery, and profiles">
  <img src="screenshots/headset.png" width="32%" alt="The volume wheel as a Game/Chat dial">
  <img src="screenshots/headset-settings.png" width="32%" alt="Lights, virtual surround and sidetone">
</p>
<p align="center">
  <img src="screenshots/chat-apps.png" width="32%" alt="Voice chat apps that move to Chat on their own">
  <img src="screenshots/preferences.png" width="32%" alt="Battery alerts, start-up and style">
  <img src="screenshots/setup.png" width="32%" alt="A one-time setup on first start">
</p>

It is a Qt/KDE app styled after GNOME's libadwaita: rounded cards, a header bar with its own window buttons, and the Adwaita Sans font (taken from GNOME's Flatpak runtime when it isn't installed system-wide). It follows the system's light/dark setting and accent color; Preferences can force light or dark.

Moving from HeadsetKontrol: on its first start Headroom copies HeadsetKontrol's settings, moves its data folder to `~/.local/share/headroom`, and renames its PipeWire configs. The old autostart entry is removed.

* Monitor headsets information.
* Battery level with time left ("About 9 h 50 min left", "Full in about 1 h 20 min") on the card, the headset page, the tray tooltip and battery notifications. Uses the headset's own estimate when it gives one, else works one out from how fast the level changes.
* Battery alerts: low battery at a level you choose (20% unless changed) and again at 5%, and when charging reaches 100%. Each alert comes once, until the level moves back. Notifications every 10% can be turned on in Preferences.
* Set headsets specific settings.
* Set the light color on headsets that support it (needs a HeadsetControl build with `--light-color` support for your headset).
* Virtual 7.1 surround for headphones, similar to DTS Headphone:X, using PipeWire's filter-chain:
  * Each headset gets its own "<headset> Virtual Surround" output, with its own profile, that mixes 5.1/7.1 audio down to 3D stereo on that headset. The headset's audio output is found from its USB IDs and can be overridden.
  * Ships a built-in profile generated from a spherical head model, and can import 14-channel HeSuVi HRIR files.
  * Downloads HeSuVi's profiles automatically the first time the Virtual surround page is opened: it fetches the HeSuVi 2.0.0.1 installer from SourceForge (with a mirror as fallback), checks its SHA-256, and unpacks only the 14-channel HRIRs with KArchive. The installer is never run and nothing else needs installing.
  * Needs PipeWire with the `filter-chain.service` user service, and `pactl`.
* A home page with every connected headset, and one page per headset.
* A one-time setup on first start: finds the headset, picks the wheel mode, the style and how Headroom runs.
* Profiles: saved setups (wheel mode, lights and color, virtual surround, sidetone) to switch between in one click on the home page, from the tray's Profile menu, or with `headroom --profile <name|next>`. The desktop file has a "Switch to the next profile" action you can give a shortcut in System Settings. Gaming and Calls are ready to add.
* Volume wheel modes, per headset: **Volume** (the wheel changes the system volume, as usual) or **Game/Chat mix**:
  * Adds two outputs, "<headset> Game" (made the default) and "<headset> Chat", both playing into the headset.
  * Voice chat apps (Discord, Vesktop, TeamSpeak, Mumble, Zoom, Slack, Element, Signal, Skype, Teams…) move to Chat on their own. Each stream is moved once, when it starts, so moving one back by hand sticks. Edit the list under Chat Apps on the headset's page.
  * The wheel works like a Game/Chat dial: turn it up for more game, down for more chat; in the middle both play at full volume. Each click moves the balance by 10%, a turn stops at the middle, and the balance shows on screen.
  * Game plays through virtual surround if that was your default output (switchable). Chat always plays straight to the headset.
  * Switch modes on the device page, from the tray menu, or with `headroom --wheel-mode volume|game-chat|toggle` (the desktop file has a "Switch the wheel" action you can give a shortcut in System Settings).
  * The wheel is read from the headset's input device, which needs a udev rule: copy `udev/70-headroom-wheel.rules` to `/etc/udev/rules.d/` (add a line for headsets other than the G733; the app shows the exact command), then run `sudo udevadm control --reload && sudo udevadm trigger --subsystem-match=input --action=change`.
  * Config: `~/.config/pipewire/filter-chain.conf.d/headroom-gamechat-<vendor>-<product>.conf` (removed when you switch back to Volume).

### Virtual surround files

* Config: `~/.config/pipewire/filter-chain.conf.d/headroom-surround-<vendor>-<product>.conf`, one per headset (removed when you turn it off).
* Downloaded HeSuVi profiles: `~/.local/share/headroom/hrir/hesuvi/`.
* Imported profiles: `~/.local/share/headroom/hrir/`.


## 1. Installing
The quickest way, on any distribution: download or clone this repository and run

```bash
./install-headroom.sh
```

It reads `/etc/os-release` to see which distribution you run. Then it installs the build tools that are missing, builds a package of your distribution's own kind and installs it with your package manager: a .deb on Debian, Ubuntu and their relatives (Mint, Pop!_OS, KDE neon...), an .rpm on Fedora and its relatives, an Arch package on Arch and its relatives (Manjaro, EndeavourOS, CachyOS...). Your package manager can then update or remove it like anything else. First it removes earlier installs that would get in the way: builds put in `/usr/local` with `make install`, including ones under Headroom's old name, HeadsetKontrol.

* `--release` skips building: it downloads the matching package from the latest release and checks its checksum. On a distribution without one (openSUSE, Debian, Solus...) it installs the AppImage for you, with a menu entry and the udev rules.
* `--package-only` builds the package and stops, `--local` builds and installs to `/usr/local` on a distribution it has no recipe for, and `--uninstall` removes what it installed.
* `--dry-run` shows every command it would run, and changes nothing.

Or download Headroom from the [Releases page](../../releases) yourself. Every format includes HeadsetControl.

| You use | Download | Install |
|---|---|---|
| Ubuntu 26.04 / 26.10 | `headroom_<version>_ubuntu<release>_amd64.deb` | `sudo apt install ./headroom_*.deb` |
| Fedora | `headroom-<version>-1.<fedora>.x86_64.rpm` | `sudo dnf install ./headroom-*.rpm` |
| Arch Linux | `headroom-<version>-1-x86_64.pkg.tar.zst`, or the release's `PKGBUILD` | `sudo pacman -U headroom-*.pkg.tar.zst`, or `makepkg -si` |
| Any distribution | `Headroom-<version>-x86_64.AppImage` | `chmod +x Headroom-*.AppImage`, then run it |
| Any distribution, sandboxed | `Headroom-<version>-x86_64.flatpak` | `flatpak install --user Headroom-*.flatpak` |
| Any distribution, no install | `headroom-<version>-x86_64.tar.gz` | Unpack it and run `AppRun` inside |
| Building it yourself | `headroom-<version>-source.tar.gz` | See below; it builds without internet |

The .deb, .rpm and Arch packages set up access to the headset by themselves. The AppImage, Flatpak and tarball can't, so download `70-headroom.rules` from the same release and run this once:

```
sudo cp 70-headroom.rules /etc/udev/rules.d/ && sudo udevadm control --reload && sudo udevadm trigger
```

Then unplug and replug the headset's dongle. If you installed an earlier build with `make install`, uninstall it first (or run `./install-headroom.sh --uninstall`): it sits in `/usr/local` and would be found before the package.

## 2. Building
### 2.1 Requirement
HeadsetControl comes with Headroom: the build downloads HeadsetControl 4.3.0 from GitHub (checking its SHA-256), adds solid light colors for the Logitech G733 (`3rdparty/headsetcontrol-g733-light-color.patch`), builds it, and installs `headsetcontrol` and its udev rules along with Headroom. That needs hidapi, `patch` and an internet connection while building. To use a HeadsetControl you installed yourself, configure with `-DHEADROOM_BUNDLE_HEADSETCONTROL=OFF`.

Udev rules (HeadsetControl's, and Headroom's for the volume wheel) go to `<prefix>/lib/udev/rules.d`; change that with `-DHEADROOM_UDEV_RULES_DIR=...`. Installing as root reloads udev, so the headset works without a replug.

Qt version 6.5.0 or above with these modules:

* Core
* Gui
* Quick
* Qml
* QuickControls2
* Widgets
* DBus

KDE Framework 6.5.0 or above with these modules:

* ECM (for CMake)
* Kirigami
* KirigamiAddons (1.3.0 or newer)
* I18n
* CoreAddons
* Config
* DBusAddons
* Notifications
* IconThemes
* StatusNotifierItem
* NotifyConfig
* Archive

### 2.2 Installing dependencies

1. Arch Linux
```
pacman -Syu \
   extra-cmake-modules \
   kirigami \
   kirigami-addons \
   ki18n \
   kcoreaddons \
   kconfig \
   kdbusaddons \
   knotifications \
   kiconthemes \
   kstatusnotifieritem \
   knotifyconfig \
   karchive \
   hidapi \
   patch
```

2. Fedora
```
dnf install \
   extra-cmake-modules \
   kf6-kirigami-devel \
   kf6-kirigami-addons-devel \
   kf6-ki18n-devel \
   kf6-kcoreaddons-devel \
   kf6-kconfig-devel \
   kf6-kdbusaddons-devel \
   kf6-knotifications-devel \
   kf6-kiconthemes-devel \
   kf6-kstatusnotifieritem-devel \
   kf6-knotifyconfig-devel \
   kf6-karchive-devel \
   hidapi-devel \
   patch
```

3. Debian 12 / Ubuntu
```
sudo apt install build-essential cmake patch libhidapi-dev libkf6archive-dev \
   extra-cmake-modules \
   libkirigami-dev \
   kirigami-addons-dev \
   libkf6i18n-dev \
   libkf6coreaddons-dev \
   libkf6notifyconfig-dev \
   libkf6dbusaddons-dev \
   libkf6notifications-dev \
   libkf6iconthemes-dev \
   libkf6statusnotifieritem-dev \
   libkf6notifyconfig-dev
```

### 2.3 Build steps
- Create and enter build directory.

   ```
   mkdir build
   cd build
   ```

- Build the program.

   ```
   cmake -DCMAKE_INSTALL_PREFIX:PATH=install-prefix -DCMAKE_BUILD_TYPE=Release ..
   make
   ```

   > **NOTE**: `install-prefix` is denpendent on distro. For Arch Linux, it is `/usr`. For Debian 12, it is `/usr/local`.

### 2.4 Install

   ```
   sudo make install
   ```

   Or run `./install-headroom.sh`, which does all of this on any distribution (see Installing above).

### 2.5 Uninstall.
   ```
   make uninstall
   ```

## 3. Development

Feel free to report bugs and open pull request to any improvement. Do note that I am still learning and can be quite slow sometime.

[Translation progress](translation/Progress.md) can be view here. To add a new translation, copy the `template.pot` file and rename it to `<language>.po`. The language name must follow [i18n language codes](https://i18ns.com/languagecode.html).

### Tests
```bash
cmake -S . -B build-tests -DBUILD_TESTING=ON
cmake --build build-tests -j"$(nproc)"
cd build-tests && ctest --output-on-failure
```
The tests in `autotests/` need no headset and leave your desktop alone. Python fakes stand in for HeadsetControl, `pactl` and `systemctl` (`autotests/fakes/`). Each test runs in its own temporary home, on a private D-Bus that can't start the desktop's services. They cover battery and alerts, lights and sidetone, surround, the Game/Chat wheel, chat routing, profiles, autostart, the on-screen display, moving settings over from HeadsetKontrol, every page of the window, and the files that ship. The wheel's input-device test only runs with `HEADROOM_TEST_UINPUT=1`, because it makes a pretend input device your whole desktop can see. GitHub runs all of them, that one included, before every release.

### Releases
Releases are automatic: when a push to `main` passes its checks and the version in `CMakeLists.txt` hasn't been released yet, GitHub tags that commit `v<version>`, then builds every format above, test-installs the .deb, .rpm, Arch package and AppImage, and publishes a release with notes made from the commits since the last one. So to release, raise the version: `tools/release.sh 1.1.0` sets it in every file, commits and tags it, and `git push origin main v1.1.0` publishes it. Pushing without a new version publishes nothing. Every push and pull request builds them too, to catch breakage early; each run's files can be downloaded from its page under Actions. The packaging lives in `packaging/` and `cmake/Packaging.cmake`, and the workflow in `.github/workflows/build.yml`.

## 4. License
The program is licensed under [GPL V3](LICENSE)

The headset in the app icon is [Headset by Supreme Dreams](https://thenounproject.com/browse/icons/term/headset/) from Noun Project, used under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/).
