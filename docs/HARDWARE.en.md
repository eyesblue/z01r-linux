# Hardware support and test coverage · ASUS ZenFone 5Z

[繁體中文](HARDWARE.md) · [Installation](INSTALL.en.md) · [Complete port chronology](porting/HISTORY.md)

The port targets ZS620KL/Z01R. Each result below names the hardware or software path that was exercised. The public 14-r27.2 download passed image checks and uses the 14-r27.1 boot image. The hardware tests below span multiple development, installed and release images.

## USB, charging and thermal management

| Function | Verified on the handset | Additional coverage |
| --- | --- | --- |
| USB 2.0 OTG | 7.4 #35 verified direct keyboard/mouse/USB storage, phone-powered Hub (Host/Source) and externally powered Hub (Host/Sink). Storage passed validated readback, the powered hub card reader worked and RTL8153 obtained an IP and reached the router. #48 switched back from phone-powered OTG to a Mac and restored Device/Sink, charging and USB SSH in the same installed A boot. | USB 2.0 High-Speed. USB 3 devices can fall back to USB 2. The port has no native DisplayPort/HDMI output. |
| USB networking and serial | USB ECM networking/SSH and ACM console are functional. NCM was also tested on a handset/Mac combination. | Host acceptance, IP configuration and SSH are separate checks. |
| USB-C charging and connector protection | Basic charging and return to Sink after OTG were observed. Software fault tests on the handset disabled Source, held it latched, and restored Sink charging and ECM after the dry/reconnect path. A 5 V/1.5 A configuration powered a low-load mouse. | True overtemperature, moisture, short/overcurrent and sustained 1.5 A load remain untested. |
| Battery temperature protection | PMI8998 hard JEITA was read back and the six-band software JEITA runs through SMBX. Fuel Gauge loss in the handset test disabled charging; rebinding restored it. 7.4 #31 verified three charger PM stop/readback/restore cycles. Device 14-r30 adds userspace protection: charge pause at 41°C, CPU/GPU caps at 43/45/47°C, power-off at 60°C, verified with a fake sensor on the handset. | Physical battery hot/cold thresholds and sustained charging throughout suspend have not been exercised. |
| SoC thermal management | 14-r26 verified real CPU load throttling with 75/78°C passive trips and a 110°C critical trip. Earlier device tests exercised CPU/DDR and both GPU zones using temperature emulation; GPU limit changed 710→675 MHz and restored. PMIC, UFS and RF PA temperature readings were observed. | UFS/PA 65°C are notification trips. Sustained GPU load cooling and the full connector/charger matrix remain separate tests. |
| Suspend and electrical keys | s2idle resumed from RTC and from physical power-key testing. Selected runs verified touch/BLE, Wi-Fi, USB SSH, SSC, charging and powered-Hub devices after wake. Short-press blank/wake, long-press shutdown and Xfce volume keys were exercised. | Long idle, every Hub and cold/thermal combination, and power-restoration or watchdog reset are separate tests. |

[OTG, connector and JEITA test record](porting/USB-POWER.md) · [CPU workload](BUILD-R26.md#2026-12-02-自建映像實機驗收)

### Known kernel message: `dwc3 a600000.usb: remote wakeup not configured`

From 14-r51 on, this line can appear in `dmesg` and `journalctl -p err` while the phone is connected to a computer over USB and the computer sleeps. It is logged at error level and is harmless in itself. If it keeps appearing while the computer is awake, the USB link is stuck in suspend and USB networking is down; see "Known problem in 14-r51" below.

**Where it comes from**
- When the phone acts as a USB network adapter (ECM), the kernel's shared gadget network layer `drivers/usb/gadget/function/u_ether.c` can wake the host. Its source comment compares this to WOL (Wake-on-LAN).
- A sleeping computer suspends the USB bus. After that, whenever the phone has a packet to send, u_ether calls `usb_gadget_wakeup()` and asks the DWC3 USB controller to signal a remote wakeup.
- `dwc3_gadget_wakeup()` (`drivers/usb/dwc3/gadget.c`) first checks whether the host enabled remote wakeup. If it did not, DWC3 prints this line and does not wake the host.

**When it appears** (all three conditions at once)
1. The phone is connected to a computer in USB device mode.
2. The computer is asleep and has suspended the USB bus.
3. The phone has a packet to send on the USB network interface `usb0`. Examples are avahi mDNS announcements or replies, systemd-resolved LLMNR, IPv6 neighbour discovery and DHCP replies.

Until the USB port is resumed, the phone retries every time it has a packet to send, so the line keeps appearing: overnight on 2026-12-10/11 it was logged about every 20 seconds, 1148 times (see "Known problem in 14-r51" below). It does not appear without USB or on a charger.

**What remote wakeup is for**
- Remote wakeup lets a USB device wake a sleeping host when it has data. The host decides based on `bmAttributes` in the USB configuration descriptor:
  - `0x80` does not offer remote wakeup. This is the configfs and upstream postmarketOS default.
  - `0xa0` offers it, and the host enables it with the standard `SET_FEATURE(DEVICE_REMOTE_WAKEUP)` before sleeping.
- DWC3 prints the message to tell developers that a function driver asked for a wakeup the host had not enabled.

**What this port chose: both settings have a cost**

| Setting | Benefit | Cost |
| --- | --- | --- |
| `0xa0` (up to 14-r50) | After the computer sleeps, the phone wakes it as soon as it has a packet, so USB networking and the USB serial console keep working. | Every background packet from the phone wakes the computer. On 2026-12-10 a sleeping Mac was woken about 150 times in 3.5 hours; the USB network reconnected repeatedly and the USB serial getty restarted 156 times. |
| `0x80` (14-r51, upstream default) | The phone does not wake the computer. Overnight, the Mac logged 0 wakes from a USB device (`USB2_wake`). | After the computer has slept, USB networking and the USB serial console do not come back on their own (see the next section). The kernel also keeps logging this message. |

When `0xa0` was introduced on 2026-11-24, the stated goal was to silence this message. In practice it also kept USB networking alive through host sleep: the p61 test was still reachable over USB SSH after about four hours. 14-r51 returned to `0x80` without weighing this; the overnight test found it.

### Known problem in 14-r51: USB networking does not recover after the computer sleeps

**Symptoms**
- With the phone connected to a Mac over USB, after the Mac has slept once, the Mac's interface to the phone (for example `en40`) shows `status: inactive` with no IP, and `ssh user@172.16.42.1` times out. It stays that way after the Mac wakes and is in use.
- The USB serial console `/dev/cu.usbmodem…` uses the same USB link and is also unreachable.
- The phone looks fine: `usb0` is UP with carrier 1 and the UDC state is `configured`, but the kernel logs `remote wakeup not configured` about every 20 seconds.
- Test on 2026-12-10/11: the link dropped when the Mac went to sleep at 23:53 and was still down the next afternoon, hours after the Mac woke, until it was fixed by hand.

**Cause**
- A sleeping Mac suspends this USB device. With `0x80` the phone cannot request a wakeup and has to wait for the Mac to resume the device.
- In the test the Mac did not resume the device after waking. The phone's packets never left, the Mac never received the phone's link status, and the interface stayed inactive.
- With `0xa0` the phone resumes the bus as soon as it has a packet, so the link does not get stuck. That is the benefit in the `0xa0` row above.

**How to recover**, either of:
1. Unplug the USB cable and plug it back in.
2. Log in over Wi-Fi SSH or on the phone itself and run `sudo systemctl restart z01r-usb-gadget`. The phone reconnects to USB, and the computer detects it again and gets an IP.

The USB serial console uses the same cable, so it cannot be used while the link is down.

**Result after recovery**
Tested on 2026-12-11 with method 2: within about 15 seconds the Mac's `en40` was `active` again with 172.16.42.2, and USB SSH logins worked.

**Possible problems**
- If the phone is managed over USB only (no Wi-Fi), the connection is lost after the computer sleeps, and someone must replug the cable or use the phone directly.
- Reconnecting drops both USB networking and the USB serial console, so any USB SSH or serial session ends.
- The error-level line is frequent (1148 lines in one night) and pushes older messages out of the `dmesg` buffer. Filter it out when searching for errors with `journalctl -p err` or monitoring tools.
- Charging is unaffected: the battery stayed at 99 %, Full, overnight.
- This has only been observed with a Mac (macOS). Whether other host operating systems resume the device by themselves has not been tested.
- The fix has not been decided: return to `0xa0`, have the phone detect this state and reconnect automatically, or keep the current behaviour.

**Why the message is not removed**
- The message itself is harmless. Removing it without waking the computer would need a change to upstream u_ether or DWC3, so that they skip the wakeup request when the host has not enabled it. That would carry a kernel divergence for one log line and add work to every upstream sync.
- Whether to return to `0xa0` is a trade-off between letting the computer sleep and keeping USB networking up; it has nothing to do with this message.
- If upstream changes this behaviour, the message will go away with a kernel update.

### Problem up to 14-r52: about 5.5 GB of flash writes per day while idle (fixed in 14-r53)

**Symptom.** An idle phone wrote 140-280 MB an hour to its root partition, through the night too: about 5.5 GB a day, 2 TB a year, wearing out the internal UFS. Nothing else looked wrong, so it went unnoticed. Releases 14-r47 to 14-r52 (kernel p61-r18) are affected (measured on 14-r52; older releases were not measured).

**Measurement.** Comparing `write_bytes` in `/proc/<pid>/io` over 5 minutes (with `sudo`), the root partition took 44 MB, 40 MB of it from `systemd-journald`. Yet only about 55 lines were logged per hour, the journal files totalled 42 MB, and journald woke up twice in 30 s. One `logger` line caused about 6.4 MB of root partition writes, against 0.45 MB per 40 s with no logging.

**Cause.**
- Transparent huge pages (THP) are `always`, the mainline `mm/Kconfig` default; 72 of the 73 pmaports kernels with THP use `always`.
- Recent kernels let ext4 cache files in large folios, so journald's mmap'd journal files sit in 2 MB pages (`FileHugePages` was about 835 MB).
- One log line touches the header, data, hash tables and entry arrays, spread over several 2 MB folios, and writeback writes each folio whole: about 6 MB per line.
- Switching THP to `madvise` only reduced it to 0.5-1.5 MB per line.

**Fix** (`device-asus-z01r` 14-r53): keep the journal in RAM and leave THP at its default.
- `device-asus-z01r-systemd` ships `/usr/lib/systemd/journald.conf.d/90-z01r-volatile-journal.conf` (`Storage=volatile`, `RuntimeMaxUse=32M`), so logs live in `/run/log/journal` and are cleared at reboot. postmarketOS OpenRC (busybox syslogd `-C4048`, a 4 MB RAM buffer) and Android logcat keep logs in RAM too.
- After the change, five logged lines caused 0.3-0.6 MB per 40 s, the same as idle.

**Usage.**
- To debug a crash or boot problem, run `sudo z01r-persistent-log on` to keep logs in `/var/log/journal` across reboots, and `sudo z01r-persistent-log off` when done. `z01r-persistent-log status` shows the mode and the journal size in RAM and on disk.
- With RAM-only logs, `journalctl -b -1` and `journalctl --list-boots` only see old on-disk boots. Use `/proc/sys/kernel/random/boot_id` to detect reboots.
- Logs written before the upgrade stay in `/var/log/journal` and remain readable with `journalctl`.

**Check your phone.** Replace `loop0p2` below with the device name shown by `findmnt -no SOURCE /`, leave the phone alone for a minute, then run:

```sh
d(){ awk '$3=="loop0p2"{print $10}' /proc/diskstats; }
a=$(d); logger -t iotest test; sleep 40; b=$(d); echo "$(( (b-a)/2 )) KB"
```

Several MB means the phone is not on 14-r53 yet, or `z01r-persistent-log on` is active. About 8 KB/s (0.7 GB a day) of idle writes remain from other programs, unrelated to logging, and are still being watched.

## Display, storage, communications and peripherals

| Function | Verified on the handset | Additional coverage |
| --- | --- | --- |
| Display and touch | DSI LCD, backlight, FT8716 touch, Console/BuffyBoard, Xfce/LightDM and four-way X11 display plus touch alignment. | 14-r27 manual Xfce installation required `xf86-input-libinput`; installing it restored touch. |
| Graphics and video | Adreno 630 Freedreno GBM and Turnip Vulkan. Qualcomm Venus decoded 2560×1440 H.264 in a 30-frame hardware-only test, producing NV12 through `v4l2m2m-copy`. With p61-r6, 1080p60 H.264 plays smoothly in Parole (GStreamer `v4l2h264dec`, `xvimagesink`) with Venus at 200 MHz. 4K30 H.264 decodes at 37.6 fps with zero-copy DMABuf, but every tested display path (xvimagesink, glimagesink, mpv `v4l2m2m-copy`) reaches only 10–18 fps. | Tested mpv defaulted to software until hardware decode was explicitly enabled. Sustained decoding and other codecs have their own coverage. |
| UFS and microSD | Internal A boot with matched boot/root images and independent microSD boot. The internal microSD slot passed direct readback of data written and synced during testing. | Basic reads/writes were exercised separately from capacity or stress testing. |
| Wi-Fi | WCN3990, 2.4/5 GHz observations, regular-user local `nmtui`, LAN SSH, DHCP/DNS/HTTPS and saved profiles after reboot. Factory MAC and board data were checked. | Regulatory domain and hardware constraints depend on the region and AP; remote serial authorization may differ from a local seat. |
| Bluetooth | Logitech M585/M590 and Apple keyboard actual input and reconnection. QCY AilyPods A2DP played after case reconnection and after an unattended r27 standard-image reboot and short s2idle wake. | Bluetooth microphone and PAN still need functional validation. |
| Built-in and 3.5 mm audio | Internal left/right/stereo speakers heard on the handset, built-in microphone recording, 3.5 mm insertion/removal and left/right playback including an Apple headset. | Wired headset capture and buttons are open tests. WCD934x TX11 feedback is a different route from the tested microphone. |
| Motion, optical and vibration | SSC acceleration/gyro/magnetic/fused-orientation samples; accelerometer-driven Xfce rotation (optional and off by default from board-profile 1-r5; `z01r-autorotate on`); front light/proximity and rear RGB raw readings. The early Console test also observed BuffyBoard touch vibration stop when the screen blanked. | Calibrated lux, proximity events, compass accuracy and a complete haptics test remain open. |

[Display and USB kernel history](porting/KERNEL-DISPLAY-USB.md) · [Audio, graphics and sensor details](porting/KERNEL-IO.md) · [Userspace and connectivity](porting/CONNECTIVITY.md)

## Features still awaiting functional verification

Camera capture (main, wide and front), flash/OIS, fingerprint recognition, NFC, SIM service, calls, SMS, cellular data and GNSS remain outside the verified feature set. A binding, modem/QRTR enumeration or the presence of a vendor driver describes an integration stage. Normal filesystem sync/unmount and power-key shutdown were observed, with some builds also showing unexpected reboot; a long uninterrupted poweroff and actual watchdog/power-loss recovery are open. Use [the chronology](porting/HISTORY.md) to locate the software version and hardware method for each result.
