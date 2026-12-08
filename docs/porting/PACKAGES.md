# Userspace packages and dependency decisions

Nura Console combines the Z01R kernel, early userspace, device packages, and signed Nura/Alpine dependencies. The comparison below uses the Nura pmaports base `e28b230e5600e35403f63c14705df200ed052f06` and the public 14-r27 recipe commit `f075c9f6dc5e45093b85bcc3470a6dde2cbf840b`. The table gives recipe versions. 14-r27.1 and 14-r27.2 are image release names. [繁體中文](PACKAGES.zh-TW.md) · [14-r27 package tree][ports] · [Build record](../BUILD-R27.md)

## Package changes

| Package and revision | Why it changed and what it does |
| --- | --- |
| [`device-asus-z01r` 14-r27][device] | Defines the Android boot image format, device tree, command line and early modules. Adds board integration for USB, factory Wi-Fi, Bluetooth, modem helpers, time, power key, TTY and CPU cooling. Systemd and OpenRC have separate subpackages and service activation paths. |
| [`device-asus-z01r-board-profile` 1-r4][profile] | Generic ALSA UCM lacked a matching ASUS sound-card profile. Adds board-specific HiFi routing, the card-name link, accelerometer orientation and speaker calibration protection. Its optional Xfce subpackage provides display rotation and touchscreen alignment. |
| [`device-asus-z01r-sensors` 1-r5][sensors] | FastRPC and kernel IIO alone did not supply usable motion data. Prepares factory Sensor Core configuration, waits for sensor samples, integrates existing hexagonrpcd, libssc and iio-sensor-proxy, and exposes a separate raw optical reader. |
| [`firmware-asus-z01r` 5-r4][firmware] | Replaces the build-time dependency on a private OEM firmware archive. Generic firmware comes from Linux firmware. ASUS WLAN board data is generated on the device. An mkinitfs file list selects early Adreno firmware. |
| [`ath10k-bdencoder` 0_git20261112-r0][encoder] | Packages the existing Qualcomm board-data encoder. The file format is shared, while the calibration records used to build board-2.bin come from the device. |
| [`postmarketos-initramfs-z01r` 3.12.5.1-r4][initfs] | Gives the device-specific fork an explicit package identity after a higher upstream version displaced the local fix. Retains Nura initramfs logic with corrections for loop discovery, UUID matching, cleanup, and ext4 growth. |
| [`z01r-server-recovery` 2-r3][recovery] | Integrates the existing BusyBox hardware watchdog and init-specific recovery policy. The device guard checks the watchdog type before handing it to the daemon. |
| [`buffybox` 3.6.0-r1][buffy] | The udev input monitor was constructed but never enabled. Adds `udev_monitor_enable_receiving()` so the BuffyBoard subpackage can reopen input devices after hotplug. |
| [`msm-firmware-loader` 1.9.0-r2][loader] | A tmpfs mount was attempted before its target directory existed. Carries Barnabás Czémán’s fix to create the directory first. |
| [`postmarketos-mkinitfs` 2.12.2-r1][mkinitfs] | Module indexes copied from the full system could reference files omitted from a combined Z01R initramfs. Checks prerequisites and regenerates indexes with `depmod` against the selected modules. Retains the Nura generator, APK triggers and boot-deploy. |
| [`linux-asus-z01r` 7.4_rc1_git20261102_p61-r5][kernel] | Provides the kernel, DTB, modules and BTF. Its 26 patches are tracked separately. [Kernel patch inventory](KERNEL-PATCHSET.md) |

## Dependency resolution and service ownership

The device systemd APK's udev configuration changes CPU trip points. The core drivers and device tree handle battery JEITA, connector protection and OTG roles, while packages cover peripheral tools, USB gadget, and DHCP setup. [OTG and thermal evidence](USB-POWER.md)

- The main device package depends on existing Nura/Alpine integration for networking, Bluetooth, firmware, graphics and core boot components. It selects the iOS pairing utility through `cmd:idevicepair`, the existing APK provider.
- The systemd subpackage pins the tested kernel, firmware, initramfs, mkinitfs, board profile, sensors, BuffyBoard, qbootctl, rmtfs, and tqftpserv versions. It directly adds Bash, pipewire-pulse, pipewire-spa-bluez, wireplumber-systemd and the systemd BlueZ integration. Its preset leaves qbootctl disabled by default. The installation check decides when to mark slot A successful.
- OpenRC selects its matching networking, firmware, DHCP, Bluetooth, elogind and recovery subpackages. Its runlevel entries, zram policy and USB APK hook belong to that path. For example, the firmware OpenRC subpackage declares `install_if` for the matching firmware main package and OpenRC. Loader/FastRPC subpackages follow the matching init-specific dependencies.
- The optional Xfce subpackage adds Xfce, XInput, XRandR, XEV and IIO integration. A 14-r27 manual installation still lacked `xf86-input-libinput`; installing that driver restored touch. The published Xfce recipe has not yet declared that extra dependency. [Console and desktop](BOOT-SERVICES.md)

A successful build proves that an APK was produced. The installed APK version, ownership of the unit or script, and the initramfs extracted from the actual boot image establish which code ran. That distinction caught an upstream initramfs selected in place of a local build and an older kernel module packaged after a separate M= build.

## Evaluated Nura and Qualcomm alternatives

| Candidate | Evidence and decision |
| --- | --- |
| `swclock-offset 0.3.0-r0` | In the QEMU comparison, a normal counting RTC could restore the system time. Reset RTC, damaged state and rollback of a trusted clock failed Z01R criteria. Its hooks also added a second clock service. The device retains its persistent-time service. |
| `alsa-ucm-conf-sdm845 3-r0` | Resolved the virtual UCM dependency but still needed the ASUS profile. Headphone HPH mode sequences differed and the USB profile collection was smaller. Kept generic ALSA UCM with the ASUS profile. |
| PulseAudio versus PipeWire | Isolated APK transactions and virtual PCM playback/capture tested both backends. PipeWire plus WirePlumber successfully offered the PulseAudio protocol with one server. The older OpenRC/Xfce setup stayed on its tested PulseAudio backend. Systemd Console uses the existing PipeWire stack. |
| `soc-qcom 16-r0` | The signed index and APK metadata required bootmac, swclock-offset and tqftpserv. The solver could not install it with bootmac excluded, and OpenRC automatic subpackages also added service links. Selected the compatible common packages individually. |
| `soc-qcom-modem 16-r0` | Its OpenRC hooks enabled UIM selection, GNSS, voice and IMS together. Several paths assumed a fixed QRTR node or required unverified SIM and audio behavior. Retained rmtfs, tqftpserv, remoteproc and the kernel PD mapper. ModemManager was evaluated as a separate option. |
| `soc-qcom-qbootctl 16-r0` | Both its OpenRC service and the existing one could be enabled together. In a synthetic GPT test, an `_a` slot suffix alone allowed a temporary RAM boot to change metadata. Kept the shared binary and introduced a separate verification gate for persistent systemd installations. |

These comparisons included transitive dependencies, virtual providers, `replaces`, automatic subpackages and install hooks. They apply to the versions tested. [Nura soc-qcom recipe][qcom] · [SDM845 UCM sources][ucm] · [qbootctl][qbootctl] · [PipeWire compatibility documentation][pulse]

## Building, signing and updating

- Early CI failures included invalid APKBUILD formatting, executable source files, missing shallow-clone comparison refs, and incomplete chroot or repository ownership. The fixes retained the standard Nura checks. Executable test helpers are made executable in the unpacked test tree. The historical candidate passed 17 pytest cases, six initramfs cases and seven strict aports builds, independently of later revisions.
- The first local repository produced `UNTRUSTED signature` for some APKs because the builds and the repository index used different keys and the test client had only the index key. Comparing the APK signature members identified the missing public key. Both signatures then verified through the normal APK path.
- The fixed mkinitfs source and vendored Go dependencies must match the APKBUILD SHA-512 values. Generic Nura/Alpine dependencies come from the signed repository snapshot selected at build time, so a moving edge mirror can change package versions between image builds.
- 14-r27.1 embeds the mobile Fastboot shortcut and the `@z01r` repository configuration and public key. The first GitHub Pages index contained 33 signed APKs. An SD test verified index refresh and an optional package. Full images are in Releases. A kernel upgrade using APK, regenerated initramfs, persistent slot A and rollback still requires its own hardware validation.
- 14-r27.2 changes the first-login password in the downloadable root filesystem and retains the 14-r27.1 boot image. The exported accounts, filesystem and image pairing were checked. This complete image has yet to be reflashed for a new device acceptance run. [Image release](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2) · [Signed APK index](https://eyesblue.github.io/z01r-linux/apk/aarch64/APKINDEX.tar.gz)
- `linux-asus-z01r` p61-r6 and `device-asus-z01r` 14-r30 (2026-12-07, `@z01r` only, no new image): Venus decode clocking for 60 fps (patch 0027) and userspace battery temperature protection that pauses charging first and caps CPU/GPU next. [Recipes](https://github.com/eyesblue/z01r-linux/tree/z01r/battery-thermal/device/testing) · [Battery protection](USB-POWER.md#userspace-battery-temperature-protection-14-r30)
- `linux-asus-z01r` p61-r15 and `device-asus-z01r` 14-r41 (2026-12-08, `@z01r` only, no new image): patches 0028–0046 (SoC hardening from next-20261120, SPMI wake through the PDC, haptics driver and DT fixes, APR header-only packets, FastRPC SDSP region assigned once per boot, SLPI shutdown-ack, USB PD 2.0 with a 5 V / 3 A request) and `CONFIG_INPUT_QCOM_PMI8998_HAPTICS=m`, so the vibration motor works again. Device 14-r41 runs rmtfs without `-s` so shutdown never stops the modem. [Recipes](https://github.com/eyesblue/z01r-linux/tree/z01r/battery-thermal/device/testing) · [Patch inventory](KERNEL-PATCHSET.md) · [USB PD](USB-POWER.md#usb-power-delivery-contract-p61-r15)
- `device-asus-z01r` 14-r42 (2026-12-08, `@z01r` only): the systemd variant depends on `swclock-offset`, `swclock-offset-systemd` and `swclock-offset-z01r` 0.3.0-r2, so RTC time keeping ships with the device package. `z01r-persistent-time.service` and its preset are no longer shipped; on upgrade the postmarketos-base-systemd trigger removes the old enable link and presets the swclock units. The initramfs clock hook exits when swclock-offset is installed. OpenRC keeps `z01r-persistent-time`. On the handset, after upgrading and rebooting, the offset was written at shutdown and the time restored from the RTC at 6.7 s, then NTP synced.
- `device-asus-z01r` 14-r43 (2026-12-08, `@z01r` only): with a dock attached at boot the USB controller is in host mode and `a600000.usb` never appears, so `z01r-usb-gadget` waited 20 s, failed, and never retried after the dock was removed. The unit now has `ConditionPathExists` (skipped instead of failed in host mode), a udev rule starts it when the controller appears and stops it when it goes away, and stop no longer fails when the controller already unbound the gadget. On the handset, switching to device mode brought usb0 up within 2 s, and switching back to host mode stopped the unit cleanly with the mouse working again.
- `linux-asus-z01r` p61-r16 and `device-asus-z01r` 14-r44 (2026-12-08, `@z01r` only): patch 0047 stops turning on debug output in every audio codec driver. Two sdm845 Makefile lines for the TAS2557/TAS2559 drivers added `-DDEBUG` to the whole codecs directory, so tfa98xx, rt5663, wcd934x and others printed every register read and write while audio played. The define now applies only to those two drivers. Device 14-r44 only pins the new kernel. On the handset, no codec debug output is on after boot, and both speaker amplifiers still start.

[ports]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b
[device]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r
[profile]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-board-profile
[sensors]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-sensors
[firmware]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/firmware-asus-z01r
[encoder]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/ath10k-bdencoder
[initfs]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/postmarketos-initramfs-z01r
[recovery]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/z01r-server-recovery
[buffy]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/buffybox
[loader]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/msm-firmware-loader
[mkinitfs]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/postmarketos-mkinitfs
[kernel]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r
[qcom]: https://gitlab.nura.eco/nura/pmaports/-/raw/de1349cd985fbf47d7fc293ea0f2017a5ec78494/device/community/soc-qcom/APKBUILD
[ucm]: https://gitlab.com/sdm845-mainline/alsa-ucm-conf/-/tree/1b8d290e5aa2ca16b7f2fa8d74910ad19ef88b3a
[qbootctl]: https://github.com/linux-msm/qbootctl/tree/0.2.2
[pulse]: https://docs.pipewire.org/page_man_pipewire-pulse_1.html
