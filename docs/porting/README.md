# ZenFone 5Z porting history

[繁體中文](README.zh-TW.md) · [Project homepage](../../README.md) · [Installation](../INSTALL.en.md)

This record covers the ASUS ZenFone 5Z (ZS620KL/Z01R), from the first SDM845 mainline boots through kernel p61-r5 and the public Nura Console 14-r27.2 image. The chapters describe the observed failures, the cause supported by the evidence, the changes made, and the tests that followed. A stationary hardware capability, an experiment, an implemented change and a verified release can have different version histories.

[Complete port chronology](HISTORY.md) follows the first Android header and DTBO tests through the public images, including discarded routes and their physical controls.

## Technical chapters

| Chapter | Topics |
| --- | --- |
| [Userspace packages and dependencies](PACKAGES.md) | All 11 changed recipes, including 10 userspace/early-boot recipes; Nura alternatives, dependencies, install hooks, APK signing and image releases. |
| [Boot, console and desktop](BOOT-SERVICES.md) | Android boot formats, UUID matching, loop races, ext4 growth, module indexes, A/B success, time, getty, BuffyBoard, Xfce and shutdown. |
| [Firmware, connectivity and media services](CONNECTIVITY.md) | WLAN calibration and MAC, SSH, USB networking, Polkit, Bluetooth bonding and audio, PipeWire/ALSA, SSC and Qualcomm services. |
| [Kernel display, USB-C, charging and suspend](KERNEL-DISPLAY-USB.md) | DPU handoff, DSI runtime PM, clock experiments, GEN1 Type-C, regulator lifetime, fault handling and hardware test limits. |
| [Kernel communications, audio, sensors and storage](KERNEL-IO.md) | WCN3990, QRTR, GLINK, internal speakers, headset detection, SlimBus, optical data, SD, UFS and SPMI. |
| [OTG, battery and thermal evidence](USB-POWER.md) | The three USB host arrangements, #35/#43/#48 regression, connector fault tests, JEITA, gauge loss, and SoC cooling. |
| [Kernel patch inventory](KERNEL-PATCHSET.md) | All 26 p61-r5 recipe patches, linked to the exact source files and public source base. |
| [7.4 driver review](CONCURRENCY-AUDIT.md) | Races, error handling and hardware parameters of every driver the phone uses, fixed in 7.4.0-r31 / 14-r112, with test results and open items. |
| [Kernel commits in 7.4.0-r31](KERNEL-COMMITS-R31.md) | The 320 commits of the review, grouped by subsystem. |

## Milestones and corrections

| Stage | What failed, what changed and what was verified |
| --- | --- |
| Initial 7.1-development boots | Early `mkbootimg` lacked boot header offsets. The handset also needed the device DTB appended to the kernel and its Android overlay differed from the mainline description. Added device settings and an early pstore/ramoops console to see boot progress. The early Android DTBO isolation was a diagnostic experiment; current installation uses the published A-slot procedure. |
| First complete Nura userspace | A 512-byte GPT assumption prevented mounting internal userdata from a UFS path using 4 KiB logical sectors. Corrected the image geometry and entered the full OpenRC rootfs. A console/pstore path exposed why some boots showed a logo with no text. Built-in `uinput`, the on-screen keyboard service, zram support and nftables configuration completed the early usable system. Merely registering a UDC did not create ECM; that required configfs and userspace policy. |
| Early hardware and input | Brought up Qualcomm remote processors and WLAN service discovery, then localized the WLAN crash beyond initial wiphy/firmware setup. Early Bluetooth mouse pairing worked before all applications consumed HID events. UHID and actual evdev events were checked before debugging userspace reopening. microSD detection required a DTS polarity fix, and a card inserted before boot helped expose the independent loop wait race. |
| Early error and power diagnosis | Android persistent RAM contents were interpreted with a different ECC layout. Dropping the incompatible ramoops ECC setting kept pstore and stopped that repeated header diagnostic in the tested image. Missing early udev modules, an ext2 check warning and RTC denied writes were treated separately. Real s2idle wake was verified later than ordinary display blanking. |
| 7.4 board integration | Re-established the board DTB and found DPU firmware scanout was using old IOMMU addresses. Fixed startup display handoff, rebuilt USB/charging protections, and verified actual audio, input and selected USB workloads. The experimental clock/OPP series and some Type-C policy variants stayed outside the release when the proof or regression scope was insufficient. |
| p61-r3 → r4 → r5 | Compared the actual boot/module payload and captured GLINK on the handset. r4 replaced RX wake handling with the author's v2 change; r5 rebuilt the same logic with kernel and module BTF to support systemd restrictions. |
| Nura Console 14-r16 through r27 | Closed systemd dependency gaps, separated tty1 ordering from duplicate login prompts, moved USB serial terminal ownership to agetty, gated A/B marking, and reconciled Plymouth/LightDM and Xfce behavior. Adreno firmware, ALSA routes, touch input and suspend results each have their own test evidence. |
| Public 14-r27 through 14-r27.2 | 14-r27 validated internal A-slot boot/cold boot and USB SSH. 14-r27.1 verified its added updater/index and phone-side Fastboot path on SD. 14-r27.2 validates the repackaged account, filesystems, boot pairing and published checksums; it awaits a separate flash-and-boot test. |

## Established results and remaining coverage

OTG device/host recovery, connector software fault handling, battery gauge-loss shutdown, real CPU throttling and the emulated GPU cooling path have documented results. Venus passed a real 1440p H.264 decode case. Each remains on the hardware acceptance list for its tested version.

The documentation distinguishes a build, a synthetic fault test, an external review, a RAM/SD boot, and a persistent installation on the handset. The selected evidence does not cover every display handoff, Hub resume, hardware charging fault, long-term poweroff or watchdog reset. Camera capture, the full mobile-network stack, fingerprint, NFC, GNSS, and headset microphone paths still need functional evidence. See the hardware and release guides for the conditions attached to individual results. [Hardware status](../HARDWARE.en.md) · [Detailed historical notes in Chinese](../PORTING.md) · [Published source commit map](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv)
