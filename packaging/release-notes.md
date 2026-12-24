## Installing

| You use | Download | Install |
|---|---|---|
| Ubuntu 26.04 / 26.10 | `headroom_@VERSION@_ubuntu<release>_amd64.deb` | `sudo apt install ./headroom_*.deb` |
| Fedora | `headroom-@VERSION@-1.<fedora>.x86_64.rpm` | `sudo dnf install ./headroom-*.rpm` |
| Arch Linux | `headroom-@VERSION@-1-x86_64.pkg.tar.zst`, or `PKGBUILD` for the AUR | `sudo pacman -U headroom-*.pkg.tar.zst` |
| Any distribution | `Headroom-@VERSION@-x86_64.AppImage` | `chmod +x Headroom-*.AppImage`, then run it |
| Any distribution, sandboxed | `Headroom-@VERSION@-x86_64.flatpak` | `flatpak install --user Headroom-*.flatpak` |
| Any distribution, no install | `headroom-@VERSION@-x86_64.tar.gz` | Unpack it, run `AppRun` inside |
| Building it yourself | `headroom-@VERSION@-source.tar.gz` | See the README; builds without internet |

The .deb, .rpm and Arch packages set up headset access by themselves. With the AppImage, Flatpak or tarball, also download `70-headroom.rules` and run once:

```
sudo cp 70-headroom.rules /etc/udev/rules.d/ && sudo udevadm control --reload && sudo udevadm trigger
```

then unplug and replug the headset's dongle. `SHA256SUMS` lists every file's checksum.
