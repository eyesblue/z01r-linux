# ASUS ZenFone 5Z · Nura Linux

> [!WARNING]
> This is a test image and may contain bugs. Understand the flashing procedure and risks before downloading or installing. Flashing erases internal userdata. Back up your data. The project author accepts no responsibility for losses caused by using this image.

[繁體中文](README.zh-TW.md)

This project provides a Linux 7.4-based Nura Console test image for the ASUS ZenFone 5Z (ZS620KL/Z01R). It boots to a text console with an on-screen keyboard. The Xfce desktop is available as an optional installation.

## Table of contents

- **Download and install** · [Download 14-r112](#download-14-r112) · [Installation and first login](#installation-and-first-login) · [Optional packages](#optional-packages) ([how to install](#how-to-install)) · [Step-by-step installation guide](docs/INSTALL.en.md)
- **Hardware and testing** · [Verified hardware](#verified-hardware) · [Hardware support by version](docs/HARDWARE.en.md) · [USB OTG, charging and thermal protection](docs/porting/USB-POWER.md)
- **Porting history** · [Complete chronology](docs/porting/HISTORY.md) · [Technical chapters by subsystem](docs/porting/README.md) · [Userspace packages and dependencies](docs/porting/PACKAGES.md)
- **Build and source code** · [Build with pmbootstrap](docs/BUILD.en.md) · [Nura package recipes](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports) · [Kernel source](https://github.com/eyesblue/z01r-linux/tree/z01r/linux-7.4) · [Kernel patch inventory](docs/porting/KERNEL-PATCHSET.md)
- **Technical references** · [Kernel build and provenance (Chinese)](docs/RELEASE.md) · [Patch sources (Chinese)](docs/PATCHES.md) · [AI handoff](docs/porting/AI-HANDOFF.md)

## Download 14-r112

| File | Size | Purpose |
| --- | ---: | --- |
| [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/boot.img) | 34.0 MB | Kernel and boot image |
| [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/asus-z01r.img) | 996.6 MB | Nura Console system image |
| [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/SHA256SUMS) | 155 B | SHA-256 checksum manifest |

[Release notes](https://github.com/eyesblue/z01r-linux/releases/tag/14-r112) · [Installation instructions](docs/INSTALL.en.md)

> [!IMPORTANT]
> **14-r112: USB-C charging, audio and a review of all drivers.** Charging recovers by itself after a PD hard reset; plugging the power supply into a hub no longer sometimes leaves the phone at 500 mA; sound is no longer sometimes missing after a cold boot; the output switches to wired headphones, both ears are equally loud, and the wired headset microphone works. The vibration motor, flash LED and charge voltage now use the ASUS values, and the charge voltage falls as the battery ages; the phone shuts down cleanly when the battery is empty. Every driver the phone uses was reviewed, which adds 320 kernel commits, see the [driver review](docs/porting/CONCURRENCY-AUDIT.md). Installed phones: `sudo apk update && sudo apk upgrade`, then reboot.
>
> **Since 14-r81: Venus encoder and hotspot DNS fixes.** Stopping or closing the hardware video encoder after it sat idle for more than 2 seconds no longer crashes Venus until reboot (for example when a remote desktop disconnects on a still screen). A Wi-Fi hotspot shared from the phone now answers DNS through systemd-resolved, so Linux clients with systemd-resolved can resolve names when the upstream DNS refuses DNSSEC queries. Installed phones: `sudo apk update && sudo apk upgrade`, then reboot.
>
> **Since 14-r78: Linux 7.4 final.** The kernel moves from the 7.4-rc1 snapshot to the released Linux 7.4 (sdm845-linus), with every Z01R fix carried over, and enables nftables `redirect`. The device package also lets mDNS (`.local` names) through the Wi-Fi firewall, turns the panel off with the power key and restores the brightness afterwards, and sets `TERM` on the USB serial console. The recipes now include upstream pmaports up to 2026-12-21, and `postmarketos-mkinitfs` 2.12.2-r2 also rebuilds the initramfs when firmware in `/usr/lib/firmware` changes. Installed phones only need `sudo apk update && sudo apk upgrade` and a reboot.
>
> **Since 14-r75: the console shows "Welcome to Nura!" again** without reprinting the login prompt on network changes, and the initramfs package is merged with upstream 3.12.9.
>
> **Since 14-r73: USB-C hubs, wired networking and speaker volume fixed.** A powered USB-C hub no longer disconnects in a loop when its power is plugged in after the phone, the phone notices when the USB cable is removed, USB Ethernet adapters get an IPv4 address, the speaker is no longer far too quiet, and the panel really turns off with the screen. Installed phones only need `sudo apk update && sudo apk upgrade` and a reboot. [Details](docs/HARDWARE.en.md#fixed-in-14-r73-usb-c-hubs-unplug-detection-wired-networking-speaker-and-screen). For heavy transfers, connect the power supply of the hub.
>
> **Since 14-r69: USB networking uses NCM and recovers by itself after a Mac has slept.** Windows 10 needs its [NCM driver selected once by hand](docs/HARDWARE.en.md#usb-networking-uses-ncm-by-default-since-14-r69).
>
> **Since 14-r68: working hardware video encoding, faster and cooler charging.** Kernel p61-r33 fixes the Venus H.264 hardware encoder: on older kernels it produced no frames and then hung the whole phone at end of stream. Cause, symptoms and usage notes (NV12 input only, `video` group): [Hardware](docs/HARDWARE.en.md#venus-hardware-encoder-no-frames-then-the-whole-phone-hangs-at-the-end-fixed-in-14-r68). Since 14-r58 the kernel also requests 9 V from USB PD chargers, no longer stays at 500 mA when plugged into a computer, and lets the battery thermal service lower the charge current step by step and stop charging at 48°C while USB keeps powering the phone. Installed phones only need `sudo apk update && sudo apk upgrade` and a reboot. Details: [USB and charging](docs/porting/USB-POWER.md#userspace-battery-temperature-protection-14-r58).
>
> **Upgrade phones on 14-r52 or older to 14-r53 or later.** Older releases write about 5.5 GB a day to flash while idle (the system journal, amplified over a thousandfold by kernel huge pages); 14-r53 keeps the journal in RAM. Installed phones only need `sudo apk update && sudo apk upgrade` and a reboot, no reflash. Cause and how to check: [Hardware](docs/HARDWARE.en.md#problem-up-to-14-r52-about-55-gb-of-flash-writes-per-day-while-idle-fixed-in-14-r53).

## Installation and first login

Installing requires an unlocked bootloader, a USB data cable, and Android Fastboot. The installation erases all data on the phone's internal `userdata` partition. Back up your data before proceeding.

**Entering Fastboot:** while the system is running, run `reboot-bootloader` in the phone Console or over SSH (built in from 14-r49; a regular user is asked for the sudo password; on older images use `sudo systemctl reboot --reboot-argument=bootloader`). When the phone is off, hold Power and Volume Up. Then run `fastboot devices -l` on the computer to check the connection. The phone command is deliberately not called `fastboot`, so it does not clash with the Android `fastboot` tool on the computer.

**Connecting to Wi-Fi:** run `nmtui`; sudo is not needed. From 14-r49 the `netdev` group, which the default account is in, can manage networking from the phone Console, SSH or the USB serial console. For a static IP, set IPv4 to Manual; adding an address while leaving it on Automatic also keeps a DHCP address.

The first-login username is **`user`** and the initial password is **`00000000`** (eight zeros). Use `passwd` after signing in to change the password.

## Optional packages

The image boots to Nura Console. The packages below are optional. Packages marked `@z01r` come from this project's signed index on GitHub Pages; the rest come from the Nura and Alpine repositories.

### How to install

Run these in a terminal on the phone (Nura Console, SSH or the Xfce terminal):

1. **Connect to the network.** For Wi-Fi use `nmcli device wifi connect "<SSID>" --ask`, or use USB networking. Check with `ping -c 3 eyesblue.github.io`.
2. **Trust this project's signing key.** You only do this once. Check first with `ls /etc/apk/keys/pmos@local-6b100e92.rsa.pub`. If the file is missing, run:
   ```sh
   sudo wget -O /etc/apk/keys/pmos@local-6b100e92.rsa.pub https://eyesblue.github.io/z01r-linux/apk/pmos@local-6b100e92.rsa.pub
   ```
3. **Add the `@z01r` repository.** You only do this once. The 14-r112 image already has it in `/etc/apk/repositories.d/z01r.list`. If `grep -rs @z01r /etc/apk/repositories /etc/apk/repositories.d` prints nothing, run:
   ```sh
   sudo mkdir -p /etc/apk/repositories.d
   echo "@z01r https://eyesblue.github.io/z01r-linux/apk" | sudo tee /etc/apk/repositories.d/z01r.list
   ```
4. **Refresh the index.** Run `sudo apk update`. The output should list `eyesblue.github.io/z01r-linux/apk` and must not show `UNTRUSTED signature`.
5. **Install.** Use the commands in the table, for example `sudo apk add device-asus-z01r-board-profile-xfce4@z01r`. Keep the `@z01r` after the package name, or apk will not find the package.
6. **Check and remove.** `apk info -v <package>` shows the installed version. `sudo apk del <package>` removes it; you don't need `@z01r` there. Kernel and device packages take effect after a reboot.

To update everything later, connect to the network and run `sudo apk update && sudo apk upgrade`.

### Package list

| Package | What it does | Install |
| --- | --- | --- |
| Xfce desktop: `postmarketos-ui-xfce4`, `xf86-input-libinput` | Xfce on Xorg with LightDM. `xf86-input-libinput` is required, otherwise the touchscreen does nothing at the login screen. After installing, run `sudo systemctl set-default graphical.target` and reboot; set `multi-user.target` to return to the console. | `sudo apk add postmarketos-ui-xfce4 xf86-input-libinput` |
| `device-asus-z01r-board-profile-xfce4` (`@z01r`, 1-r7) | Keeps the touchscreen aligned with the Xfce display. `z01r-xfce-touch-rotation.py` listens for RandR events and re-maps the touchscreen with `xinput map-to-output` whenever the display is rotated, for example from Xfce Display settings. Automatic rotation from the accelerometer is optional and off by default: run `z01r-autorotate on` in an Xfce terminal on the phone screen to turn it on (it is remembered for later logins), `z01r-autorotate off` to keep the current rotation, `z01r-autorotate status` to check. Over SSH `on` only saves the setting, because iio-sensor-proxy lets only the session shown on the phone read the accelerometer. Up to 1-r4 automatic rotation was always on. | `sudo apk add device-asus-z01r-board-profile-xfce4@z01r` |
| `firefox-v4l2-z01r` (`@z01r`, 9.1-r0) | Firefox with hardware decoding of H.264 and VP9 (YouTube up to 4K60) by the Venus decoder. Needs a desktop. Start **Firefox (hardware video)** from the menu or run `firefox-v4l2`; the regular Firefox stays unchanged and shares the same profile. Close Firefox before switching between the two. Decoding takes about 0.1 CPU core instead of about 2; the page and compositing still use CPU, and some frames are dropped at 60 fps. 1440p is recommended, because 4K60 is at the decoder's limit. AV1 is turned off, as the SoC cannot decode it. [How it works](docs/porting/PACKAGES.md#firefox-hardware-decoding) | `sudo apk add firefox-v4l2-z01r@z01r` |
| `swclock-offset`, `swclock-offset-systemd`, `swclock-offset-z01r` (`@z01r`, 0.3.0-r2) | Keeps the system time across reboots. The Z01R RTC cannot be written, so the time is stored as an offset from it and restored early in boot, then corrected by NTP. Preinstalled in the 14-r58 image. From `device-asus-z01r-systemd` 14-r42 the three packages come with the device package and are enabled automatically, and the old `z01r-persistent-time` service is removed; no separate install is needed. | Comes with 14-r42: `sudo apk upgrade` |
| Kernel and device updates: `linux-asus-z01r`, `device-asus-z01r` (`@z01r`) | Newer kernels and device packages than the image, currently 7.4.0-r31 and 14-r112. They rewrite the boot partition; keep the phone on the charger and reboot afterwards. [What changed](docs/porting/PACKAGES.md) | `sudo apk upgrade` |

## Verified hardware

| Function | Handset results |
| --- | --- |
| USB 2.0 OTG | Direct keyboard, mouse and storage; phone-powered and powered hubs; verified file readback, card reader and RTL8153 Ethernet. USB SSH and charging recovered on returning to computer mode. |
| Charging and thermal protection | PMI8998 hardware and software JEITA, verified stop/recovery on Fuel Gauge loss, USB-C connector protection tested with injected software faults, and CPU throttling measured under load. |
| Display and storage | Touch, on-screen keyboard, optional Xfce and four-way rotation; internal UFS and independent microSD boot. |
| Communications and media | Wi-Fi, USB NCM (ECM optional)/ACM, Bluetooth input and A2DP, built-in speakers/mic, 3.5 mm playback and headset recording, Adreno graphics and tested Venus H.264 decoding. |
| Sensors and wake | Motion and raw optical sensing, power and volume keys, and selected RTC, power-key and USB Hub suspend/resume tests. |
