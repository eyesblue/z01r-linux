# ASUS ZenFone 5Z · Nura Linux

> [!WARNING]
> This is a test image and may contain bugs. Understand the flashing procedure and risks before downloading or installing. Flashing erases internal userdata. Back up your data. The project author accepts no responsibility for losses caused by using this image.

[繁體中文](README.zh-TW.md)

This project provides a Linux 7.4-based Nura Console test image for the ASUS ZenFone 5Z (ZS620KL/Z01R). It boots to a text console with an on-screen keyboard. The Xfce desktop is available as an optional installation.

## Table of contents

- **Download and install** · [Download 14-r27.3](#download-14-r273) · [Installation and first login](#installation-and-first-login) · [Step-by-step installation guide](docs/INSTALL.en.md)
- **Hardware and testing** · [Verified hardware](#verified-hardware) · [Hardware support by version](docs/HARDWARE.en.md) · [USB OTG, charging and thermal protection](docs/porting/USB-POWER.md)
- **Porting history** · [Complete chronology](docs/porting/HISTORY.md) · [Technical chapters by subsystem](docs/porting/README.md) · [Userspace packages and dependencies](docs/porting/PACKAGES.md)
- **Build and source code** · [Build with pmbootstrap](docs/BUILD-R27.en.md) · [Nura package recipes](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27) · [Kernel source](https://github.com/eyesblue/z01r-linux/tree/z01r/integration) · [Kernel patch inventory](docs/porting/KERNEL-PATCHSET.md)
- **Technical references** · [Kernel build and provenance (Chinese)](docs/RELEASE.md) · [Patch sources (Chinese)](docs/PATCHES.md) · [AI handoff](docs/porting/AI-HANDOFF.md)

## Download 14-r27.3

| File | Size | Purpose |
| --- | ---: | --- |
| [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.3/boot.img) | 33.9 MB | Kernel and boot image |
| [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.3/asus-z01r.img) | 1001.8 MB | Nura Console system image |
| [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.3/SHA256SUMS) | 155 B | SHA-256 checksum manifest |

[Release notes](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.3) · [Installation instructions](docs/INSTALL.en.md)

## Installation and first login

Installing requires an unlocked bootloader, a USB data cable, and Android Fastboot. The installation erases all data on the phone's internal `userdata` partition. Back up your data before proceeding.

The first-login username is **`user`** and the initial password is **`00000000`** (eight zeros). Use `passwd` after signing in to change the password.

## Verified hardware

| Function | Handset results |
| --- | --- |
| USB 2.0 OTG | Direct keyboard, mouse and storage; phone-powered and powered hubs; verified file readback, card reader and RTL8153 Ethernet. USB SSH and charging recovered on returning to computer mode. |
| Charging and thermal protection | PMI8998 hardware and software JEITA, verified stop/recovery on Fuel Gauge loss, USB-C connector protection tested with injected software faults, and CPU throttling measured under load. |
| Display and storage | Touch, on-screen keyboard, optional Xfce and four-way rotation; internal UFS and independent microSD boot. |
| Communications and media | Wi-Fi, USB ECM/ACM, Bluetooth input and A2DP, built-in speakers/mic, 3.5 mm playback, Adreno graphics and tested Venus H.264 decoding. |
| Sensors and wake | Motion and raw optical sensing, power and volume keys, and selected RTC, power-key and USB Hub suspend/resume tests. |
