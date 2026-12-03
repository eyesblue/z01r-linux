# ASUS ZenFone 5Z · Nura Linux

[繁體中文](README.zh-TW.md) · [Installation guide](docs/INSTALL.en.md) · [Porting documentation](docs/porting/README.md)

This project provides a Linux 7.4-based Nura Console test image for the ASUS ZenFone 5Z (ZS620KL/Z01R). It boots to a text console with an on-screen keyboard. The Xfce desktop is available as an optional installation.

## Download 14-r27.2

| File | Size | Purpose |
| --- | ---: | --- |
| [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.2/boot.img) | 33.9 MB | Kernel and boot image |
| [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.2/asus-z01r.img) | 996.2 MB | Nura Console system image |
| [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.2/SHA256SUMS) | 155 B | SHA-256 checksum manifest |

[Release notes](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2) · [Installation instructions](docs/INSTALL.en.md)

## Installation and first login

Installing requires an unlocked bootloader, a USB data cable, and Android Fastboot. The installation erases all data on the phone's internal `userdata` partition. Back up your data before proceeding.

The first-login username is **`user`** and the initial password is **`00000000`** (eight zeros). Use `passwd` after signing in to change the password.

## Hardware and development

- [Hardware support and test coverage](docs/HARDWARE.en.md)
- [Porting history, kernel fixes and userspace package changes](docs/porting/README.md)
- [Build Nura Console with pmbootstrap](docs/BUILD-R27.en.md) · [Nura package recipes](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27)
- [Kernel source](https://github.com/eyesblue/z01r-linux/tree/z01r/integration) · [p61-r5 patch inventory](docs/porting/KERNEL-PATCHSET.md)
