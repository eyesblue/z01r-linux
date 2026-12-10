# Boot, console, and desktop integration

[繁體中文](BOOT-SERVICES.zh-TW.md) · [Package inventory](PACKAGES.md)

## Boot and installation

| Symptom | Cause, change and verification |
| --- | --- |
| A test boot reached initramfs but could not find the phone's root filesystem | The boot image came from a VM export and its `pmos_boot_uuid` and `pmos_root_uuid` identified that VM's filesystems. Rebuilding the test image with the phone's UUIDs restored boot. Subsequent exports checked the Android header, DTB and ramdisk, both GPT tables, and both ext filesystem UUIDs. Internal userdata uses a nested 4 KiB-sector GPT; the SD image has its own GPT and UUIDs. Early `system_b` experiments should be read in their original context. [Device settings][device] |
| Loop device appeared while the root partition was still missing | Kernel loop partition nodes can arrive after the loop parent. Immediate detach discarded a valid candidate. The Z01R initramfs waits within a bounded window and matches UUID and loop backing device before using the partitions. Stale chroot bind mounts encountered during repeated builds were a separate failure. Closing the affected pmbootstrap work directory and re-exporting resolved that case. [Initramfs][initfs] |
| A clean install used the upstream initramfs and reintroduced the loop failure | The resolver selected upstream `3.12.6-r0` over the locally built version. The device now depends on the named `postmarketos-initramfs-z01r` fork, with explicit replacement and provider metadata. Six testlib cases ran, and a clean image was inspected for both the active package and the actual ramdisk code. [Initramfs][initfs] |
| Fresh userdata remained near 1.2 GiB | e2fsprogs 1.47.4 refused offline growth because the last full check predated the previous mount. Retained the Nura second-stage fsck and enabled the existing post-mount growth phase only for the verified internal root `p2`. Both the 4 KiB-sector QEMU case and the 14-r22 handset grew to about 108 GiB. [Resize change][resize] · [14-r22 hardware result](../CONSOLE-R22.md#乾淨安裝與首次開機) |
| Early modules could not be found in a merged initramfs | Indexes from the complete system did not describe the modules actually packed together. On Z01R merged images, mkinitfs verifies that selected modules and dependencies exist, filters the order list, runs kmod `depmod -b`, and replaces the archive indexes. The generator still uses the standard boot-deploy flow. [mkinitfs patch][reindex] |
| A first boot or RAM test could affect the wrong A/B state | An early OpenRC one-shot fixed a misleading daemon-style `crashed` status but could still see `_a` during a RAM boot. Both an upstream candidate and the early local service could write during a synthetic no-write test. The current systemd preset disables automatic qbootctl. The installer checks serial, actual A slot, userdata backing, both UUIDs, physical `boot_a` digest and `multi-user.target`, then sets a per-boot marker and starts the existing qbootctl service. r24/r25 and 14-r27 have persistent A-slot results. One 14-r22 initial boot lacked the success mark and has incomplete logs. [Slot guard][slots] · [Installation verification](../INSTALL.md#3-完成-a-槽安裝) |

## System services

### Time, firmware loading and boot diagnostics

- **Clock reset to 1970.** The live DT contained `allow-set-time`, but the PM8998 firmware access policy still rejected the SPMI write. The device retained its off-line persistent-time helper and stopped relying on direct RTC set-time. An early cleanup hook waits for RTC initialization and restores previously validated time. Network time supplies the normal correction after connectivity. The handset restored time on an offline reboot while the raw RTC still read 1970. The common swclock-offset candidate failed reset, damaged-state and trusted-clock tests. [Device package][device] · [Dependency comparison](PACKAGES.md#evaluated-nura-and-qualcomm-alternatives)
- **Time restore ran more than once per boot.** `swclock-offset-boot.service` is a oneshot unit in `sysinit.target.wants` without `RemainAfterExit`. After it finished it was inactive again, so later transactions that pulled in `sysinit.target` (such as the udev-started `systemd-backlight@` instance) ran it two or three times, and systemd-resolved logged `Clock change detected`. `swclock-offset 0.3.0-r2` sets `RemainAfterExit=yes`; on the phone it ran once, at 6.06 s, with no clock-change message. Update with `sudo apk update && sudo apk upgrade`. [Recipe](https://github.com/eyesblue/z01r-linux/tree/z01r/swclock-offset-r2/main/swclock-offset)
- **Early firmware tmpfs mount.** The loader mounted `/run/msm-firmware-loader` before creating it. The adopted upstream patch creates the directory first, retaining the same firmware and service architecture. The fix was verified on the r8 boot path. From 14-r50 the upstream msm-firmware-loader 1.10.0-r1, which includes the fix, replaces the fork. [Loader patch][loader]
- **Duplicate swap service.** OpenRC saw both physical swap and zram advertise `swap`. The existing service override removes zram's duplicate virtual provider while preserving the separate zram service. The r8 dependency cache was checked after the change. [Device package][device]
- **BPF filesystem restriction failed under systemd.** p61-r4 provided BPF and BPF LSM, but the booted image lacked vmlinux BTF. p61-r5 follows Nura's SDM845 DWARF5/pahole approach for vmlinux and modules. The test allowed ext4 and denied tmpfs, and the build contained 1,175 BTF-bearing modules. [Core verification](../RELEASE.md#驗收證據)

### tty1 and BuffyBoard

1. **Mouse reconnected without a cursor.** BlueZ and evdev had recovered; the running BuffyBoard process still had no open fd for the new mouse node. The 3.6.0 input code created a udev monitor, installed filters and added it to epoll, but omitted `udev_monitor_enable_receiving()`. Adding that call and retaining the existing error cleanup let the same BuffyBoard process reopen the node. Bluetooth power-cycle and powered USB Hub replug were tested with 3.6.0-r1. [BuffyBox patch][buffy]
2. **An alternate gpm path also failed.** gpm kept a deleted event fd after a reconnect. Its 16-byte evdev read assumption also matched the observed `EINVAL` on the 24-byte AArch64 input ABI. The project removed gpm and the trial polling helper. BuffyBoard intentionally draws its pointer in the keyboard area. [Upstream BuffyBoard][buffy-upstream]
3. **Initial keyboard layout was absent or covered by tty1.** Nura ordered BuffyBoard after `getty@tty1`, but `Type=idle` could report startup before agetty actually opened the tty. The device override uses `Type=exec` for tty1, retaining the existing resize and redraw path. Another display helper could acquire the VT as its controlling terminal and introduce SIGHUP; the two VT opens were changed to `O_NOCTTY`. [Getty ordering][getty] · [No controlling tty][noctty]
4. **Repeated login prompts.** Link/IP updates could re-evaluate the empty `/etc/issue`. The util-linux 2.42.3 fix covered a populated issue buffer; 2.42.4 still had the empty-issue case. tty1 now uses `--noissue` with `--noclear`. Serial getty is independent. SD cold-boot checks showed a complete keyboard and a single prompt. [Getty issue change][issue]

### USB ACM and shutdown

Before 14-r22, PID 1 could wait roughly 15 seconds in kernel `gs_close` during ttyGS0 cleanup. A device-specific serial-getty override gives agetty ownership of the terminal and keeps existing udev activation. A signed APK transaction with a separately mounted `/boot` and real ACM login/sudo verified the change. The 14-r22 poweroff test still saw USB return and a new boot ID; removing the serial delay did not explain that reboot. Later tests collected filesystem sync and unmount evidence, but the final root unmount or prolonged poweroff was not directly captured in all runs. [ACM fix][acm] · [14-r22 shutdown](../CONSOLE-R22.md) · [14-r26 shutdown and thermal limits](../../CONSOLE-R26.md#關機與溫控)

### Display blanking, Plymouth, LightDM and Xfce

- **Black VT with the backlight still on.** VT blank, framebuffer blank and WLED power are distinct. A brightness-only test could interpret the first short press incorrectly. The board helper checks these states, restores backlight and the framebuffer, then redraws BuffyBoard. The r8 idle change uses the kernel backlight power interface and preserves configured brightness. Physical input and six early wake-event cases were exercised. This is display blanking, independent of system suspend. [Backlight change][backlight]
- **Plymouth/LightDM timing.** A 14-r19 `plymouth quit` SIGSEGV lacked a core dump. A separate SD test had an old LightDM setup stalled on quit-wait. 14-r20 used the Nura `kernel-cmdline.d` path to suppress splash and request Console. 14-r26 removed the fixed `systemd.unit=` argument and selects `multi-user.target` as the default so a graphical target can be used. The device's LightDM drop-in runs the existing Plymouth quit action. [14-r26 device settings][device] · [Console and graphical boot](../../CONSOLE-R26.md#consolexfce-與旋轉)
- **Xfce touch and rotation.** 14-r27 had touch events at the kernel level but lacked `xf86-input-libinput` in the manually installed Xorg setup. Adding it restored touch at login. Board profile 1-r4 uses a mount matrix and IIO orientation with XRandR and XInput, so the touchscreen coordinates follow the display. 14-r25 was tested in all four orientations. [Board profile][profile]
- **Power key and watchdog.** Nura Console disables logind's default power-key handling. The port reused its evdev helper as a systemd service, retaining the verified OpenRC path and the roughly four-second long-press request to power off. DPMS and Xfce screensaver activity were checked independently when the screen lit without a visible unlock dialog. The server-recovery package uses a guarded BusyBox watchdog. Software state and ordinary boots do not confirm an actual watchdog reset or power-restoration boot. [Device services][device] · [Recovery package][recovery]

### CPU cooling

The systemd udev rules configure CPU trip points. Separate kernel paths own six-band battery JEITA and connector protection. Each has different hardware and emulation evidence. [Battery and SoC thermal verification](USB-POWER.md#battery-temperature-and-charging-policy)

14-r26 udev rules apply 75°C/78°C passive CPU trip points and retain 2°C hysteresis and 110°C critical protection. In the 14-r26 source-built handset test, a full CPU workload increased cooling state and lowered maximum frequency. Removing the workload restored the limit. The earlier 14-r25 AV1 playback test is a separate workload. Passive trip points begin throttling; the highest observed temperature can exceed them. [14-r26 hardware results](../BUILD-R26.md#2026-12-02-自建映像實機驗收)

[device]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r
[initfs]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/postmarketos-initramfs-z01r
[resize]: https://github.com/eyesblue/z01r-linux/commit/650928fc180f
[reindex]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/postmarketos-mkinitfs/0001-z01r-reindex-merged-initramfs-modules.patch
[slots]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r/90-z01r-installed-boot.conf
[loader]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/msm-firmware-loader/0001-fix-tmpfs-mounting.patch
[buffy]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/buffybox/0001-enable-udev-input-monitor.patch
[buffy-upstream]: https://gitlab.postmarketos.org/postmarketOS/buffybox/-/tree/3.6.0/buffyboard
[getty]: https://github.com/eyesblue/z01r-linux/commit/45c0054399ae
[noctty]: https://github.com/eyesblue/z01r-linux/commit/5e295f9e1990
[issue]: https://github.com/eyesblue/z01r-linux/commit/0d451f250abe
[acm]: https://github.com/eyesblue/z01r-linux/commit/6721bb25ac9e
[backlight]: https://github.com/eyesblue/z01r-linux/commit/a3e5499eb9a7
[profile]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-board-profile
[recovery]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/z01r-server-recovery
