# Hardware support and test coverage · ASUS ZenFone 5Z

[繁體中文](HARDWARE.md) · [Installation](INSTALL.en.md) · [Complete port chronology](porting/HISTORY.md)

The port targets ZS620KL/Z01R. Each result below names the hardware or software path that was exercised. The public 14-r27.2 download passed image checks and uses the 14-r27.1 boot image. The hardware tests below span multiple development, installed and release images.

## USB, charging and thermal management

From 2026-12-23 to 30 every driver that the phone uses was reviewed and fixed; everything is in kernel 7.4.0-r31 / device package 14-r112. Fixes, test results and known issues are in the [driver review](porting/CONCURRENCY-AUDIT.md).

| Function | Verified on the handset | Additional coverage |
| --- | --- | --- |
| USB 2.0 OTG | 7.4 #35 verified direct keyboard/mouse/USB storage, phone-powered Hub (Host/Source) and externally powered Hub (Host/Sink). Storage passed validated readback, the powered hub card reader worked and RTL8153 obtained an IP and reached the router. #48 switched back from phone-powered OTG to a Mac and restored Device/Sink, charging and USB SSH in the same installed A boot. | USB 2.0 High-Speed. USB 3 devices can fall back to USB 2. The port has no native DisplayPort/HDMI output. |
| USB networking and serial | USB NCM networking/SSH (default since 14-r69, ECM optional) and ACM console are functional. | Host acceptance, IP configuration and SSH are separate checks. |
| USB-C charging and connector protection | Basic charging and return to Sink after OTG were observed. Software fault tests on the handset disabled Source, held it latched, and restored Sink charging and ECM after the dry/reconnect path. A 5 V/1.5 A configuration powered a low-load mouse. | True overtemperature, moisture, short/overcurrent and sustained 1.5 A load remain untested. |
| Battery temperature protection | PMI8998 hard JEITA was read back and the six-band software JEITA runs through SMBX. Fuel Gauge loss in the handset test disabled charging; rebinding restored it. 7.4 #31 verified three charger PM stop/readback/restore cycles. Userspace protection was added in device 14-r30; since 14-r58 it lowers the battery charge current in steps at 41/43/45°C, stops charging at 48°C, caps CPU/GPU at 43/45/47°C and powers off at 60°C. Since 14-r112 it also lowers the charge voltage with the time of use, from 4.3575 V to 4.30/4.25 V after 12/18 months, and powers off cleanly when the battery is empty. | Physical battery hot/cold thresholds and sustained charging throughout suspend have not been exercised. |
| SoC thermal management | 14-r26 verified real CPU load throttling with 75/78°C passive trips and a 110°C critical trip. Earlier device tests exercised CPU/DDR and both GPU zones using temperature emulation; GPU limit changed 710→675 MHz and restored. PMIC, UFS and RF PA temperature readings were observed. | UFS/PA 65°C are notification trips. Sustained GPU load cooling and the full connector/charger matrix remain separate tests. |
| Suspend and electrical keys | s2idle resumed from RTC and from physical power-key testing. Selected runs verified touch/BLE, Wi-Fi, USB SSH, SSC, charging and powered-Hub devices after wake. Short-press blank/wake, long-press shutdown and Xfce volume keys were exercised. | Long idle, every Hub and cold/thermal combination, and power-restoration or watchdog reset are separate tests. |

[OTG, connector and JEITA test record](porting/USB-POWER.md) · [CPU workload](BUILD-R26.md#2026-12-02-自建映像實機驗收)

### Known kernel message: `dwc3 a600000.usb: remote wakeup not configured`

From 14-r51 on, this line can appear in `dmesg` and `journalctl -p err` while the phone is connected to a computer over USB and the computer sleeps. It is logged at error level and is harmless in itself. It still appears with NCM in 14-r69. If it keeps appearing while the computer is awake, the USB link is stuck in suspend and USB networking is down; see "Known problem in 14-r51" below.

**Where it comes from**
- When the phone acts as a USB network adapter (ECM or NCM), the kernel's shared gadget network layer `drivers/usb/gadget/function/u_ether.c` can wake the host. Its source comment compares this to WOL (Wake-on-LAN).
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

### Fixed in 14-r73: USB-C hubs, unplug detection, wired networking, speaker and screen

Kernel p61-r37 (patches 0056-0061) and device package 14-r73 fix the problems below. Installed phones only need `sudo apk update && sudo apk upgrade` and a reboot.

| Symptom | Cause | Fix |
| --- | --- | --- |
| With the hub plugged into the phone first and its power supply connected afterwards, USB disconnected and reconnected about every 2 seconds | During the power role swap (PR_SWAP) both ends are briefly sinks. The PMI8998 Type-C hardware treated that as a detach and forgot the plug orientation, so PS_RDY from the phone got no reply, the connection was reset and the swap started again | Patch 0060 holds the CC pin in software while attached, like the stock driver. 0056-0059 also add the stock register unlock, 500 ms discharge wait, CC debounce and slow 5 V start; those four alone do not stop the disconnects |
| After the cable to a computer was removed, the phone still reported `configured`, `usb0` kept its carrier and `remote wakeup not configured` was logged again and again | `dwc3-qcom-legacy` kept the VBUS override. Nothing cleared it on boards that use a USB role switch, so the controller never saw the disconnect | Patch 0061 drops the override when the USB role becomes none |
| A computer connected after a hub (or after booting with one) only got `169.254.x.x` | Restarting the USB network service did not start `unudhcpd@usb0`, which hands out the address | `z01r-usb-gadget.service` now has `Wants=unudhcpd@usb0.service` |
| Some USB Ethernet adapters got IPv6 but no IPv4 | postmarketOS gives wired adapters a virtual MAC by default; some chips using the generic `cdc_ether` driver only accept frames sent to their factory MAC | `21-factory-ethernet-mac.conf` keeps the factory MAC on wired adapters. The router sees the real MAC |
| The speaker was very quiet even at 100% | With 24-bit audio (`S24_LE`, chosen by PipeWire) the QDSP6 playback path is about 48 dB too quiet | A WirePlumber rule keeps the built-in sound card on 16-bit. This is a workaround; the 24-bit path in the kernel is not fixed |
| With the screen off only the backlight was off while the panel kept running; after suspend the backlight stayed on without a picture | Stopping the on-screen keyboard switched the console, and the kernel turned the panel on again | `z01r-power-key.py` turns the panel off again when it finds it still on. Power use of the whole phone with the screen off fell from about 0.58 W to 0.32 W (unplugged, Wi-Fi on) |

**Tested** on 2026-12-17 and 18 with a Mac and two externally powered hubs: all 12 recorded power swaps failed before; with the fix they succeed on the first try in about 0.7-0.9 seconds and the hub stays connected, in both plug orientations. With hub power, a 100M adapter ran at full load in both directions for 55 minutes without a disconnect (p61-r35). After physically unplugging, the UDC reports `not attached`. A night connected to a sleeping Mac (5 hours) had no disconnects, and networking was back within 3 seconds of each wake (p61-r36).

**Limits:**

- Powered only by the phone, the same hub disconnected once after about 45 seconds of full load in both directions and recovered by itself. The cause is not known. Connect the power supply of the hub for heavy transfers.
- After the power supply of a hub is removed, the phone supplies power again after about 1.8 seconds, and the devices on the hub are back after about 2-7 seconds.
- Sourcing more than 1.5 A has not been tested. A desktop (Xorg) turns the screen off in a different way, which was not changed.

### USB networking uses NCM by default since 14-r69

With ECM (14-r51 to 14-r68), USB networking did not recover after a Mac had slept (see the next section). Since 14-r69 both the initramfs and `z01r-usb-gadget` use NCM. `bmAttributes` stays at `0x80`, so the phone does not wake the computer.

**Tested:** a 30 minute Mac sleep on 2026-12-12 with a temporary setting, and a sleep of about 2 minutes on 2026-12-16 with the released 14-r69 packages. USB networking came back by itself both times, without replugging. On 2026-12-17 a Mac slept overnight (about 6 hours; macOS woke briefly 24 times, the longest unbroken sleep was about 17 minutes). After every wake USB networking was stable within 12 seconds without replugging.

**Computer support:** macOS and Linux work right away. **Windows 10 does not pick its NCM driver by itself**; select it once by hand:

1. In Device Manager, right-click the NCM device without a driver and choose "Update driver".
2. Choose "Browse my computer for drivers", then "Let me pick from a list of available drivers on my computer", then "Network adapters".
3. Select Microsoft as the manufacturer and "UsbNcm Host Device" as the model, and accept the warning.

Tested on a Windows 10 computer on 2026-12-18: it then got `172.16.42.2`, and ping and SSH to the phone worked. A ping from the phone to the computer gets no answer, which is the default of the Windows firewall.

**Switching back to ECM** (for other computers without an NCM driver; Windows has no built-in ECM driver, so this does not help there): run this over Wi-Fi SSH or on the phone itself.

```sh
sudo mkdir -p /etc/conf.d
echo 'z01r_usb_network=ecm' | sudo tee /etc/conf.d/z01r-usb-gadget
sudo reboot
```

Delete the file and reboot to return to NCM. The setting only affects the service in the running system; the initramfs still uses NCM for the first seconds of boot. With ECM, the sleep problem below returns. On 2026-12-17 a phone flashed with the 14-r69 image was switched to ECM as described: the Mac connected by itself, USB SSH worked (about 40 MB/s phone to Mac) and the serial port stayed; deleting the file and rebooting returned to NCM.

### Known problem in 14-r51: USB networking does not recover after the computer sleeps

> Solved in 14-r69 by switching to NCM. The text below applies to 14-r51 through 14-r68, and to phones switched back to ECM.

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
- Example: while chasing the [Venus encoder crash](#venus-hardware-encoder-no-frames-then-the-whole-phone-hangs-at-the-end-fixed-in-14-r68) on 2026-12-14, `z01r-persistent-log on` was enabled beforehand, so after a forced power-off `journalctl -b -1` still showed what happened before the hang. If the failure stalls storage, as this interrupt storm did, the journal only reaches the point where storage stopped; later messages, including the shutdown, are lost. With RAM-only logs nothing survives.
- Logs written before the upgrade stay in `/var/log/journal` and remain readable with `journalctl`.

**Check your phone.** Replace `loop0p2` below with the device name shown by `findmnt -no SOURCE /`, leave the phone alone for a minute, then run:

```sh
d(){ awk '$3=="loop0p2"{print $10}' /proc/diskstats; }
a=$(d); logger -t iotest test; sleep 40; b=$(d); echo "$(( (b-a)/2 )) KB"
```

Several MB means the phone is not on 14-r53 yet, or `z01r-persistent-log on` is active. About 8 KB/s (0.7 GB a day) of idle writes remain from other programs, unrelated to logging, and are still being watched.

### Problems up to 14-r57: 5 V only charging, 500 mA on computers, battery discharging during a thermal charge pause (fixed in 14-r58)

14-r58 (kernel p61-r23) fixes the five problems below. The full thermal table and PD settings are in [USB, charging and thermal protection](porting/USB-POWER.md#userspace-battery-temperature-protection-14-r58).

#### 1. PD chargers only used 5 V

**Symptom.** A PD charger that offers 9 V still negotiated 5 V, so the input was at most 5 V / 3 A and the charger's fast charging went unused.

**Cause.** To stop the Mac PD 3.0 reset loop, p61-r15 reduced the connector's sink PDOs to a single 5 V / 3 A entry. The stock ASUS settings list 5 V / 3 A, 9 V / 3 A and 12 V / 2.25 A, and the stock policy caps 9 V at 1.67 A.

**Fix** (patches 0050, 0051):
- The connector also advertises 9 V / 1.67 A, with 15 W operating power, the same as the stock 9 V cap.
- The driver applies the PD contract current at any voltage; before, only at 5 V.
- **12 V is not requested.** The stock USB input range (PMI8998 `USBIN_ADAPTER_ALLOW_CFG`, 0x1360) is 5-9 V (value `0x08`), set once at boot and never changed. We do the same.
- **A pitfall during development.** An intermediate build rewrote this range on every plug (5 V only when unplugged, 5-9 V when a PD charger attached). Every rewrite made the PMI8998 restart charger type detection, which never finished on a Mac, so the current stayed at 500 mA. Setting it only at boot and never while a cable is attached fixed it.
- PD stays at revision 2.0. The stock Qualcomm policy engine also starts at PD 3.0 and falls back to 2.0 when the source has no PPS, so the stock system also runs PD 2.0 on a Mac. Mainline TCPM has no such fallback, and PD 3.0 brings back the Mac reset loop fixed in p61-r15.

**Result.** A PD charger that offers 9 V negotiates 9 V with a 1650 mA input limit. Unplugging, attaching the Mac and plugging the PD charger back renegotiated 9 V within 2 s.

#### 2. Hot-plugging a computer (Mac) often stayed at 500 mA

**Symptom.** On a Mac USB-C port the PD contract was 5 V / 3 A, but the input limit stayed at 500 mA and the battery took only about 0.4 A. `usb_type` stayed `Unknown`.

**How it was found.** Logging the charger state every 2 s showed that charger type detection (BC1.2 APSD) never produced a result. The driver reran it every second, and every rerun reset the input limit to the USB 2.0 500 mA, so the step that applies the 3 A PD contract was never reached.

**Cause.** When APSD reports no result (`-EAGAIN`), upstream `qcom_smbx` reruns it every second without limit. The stock ASUS driver (`smb-lib.c`) disables APSD while a PD contract is active and lets PD set the current; otherwise it reruns APSD only once in specific cases (QC/HVDCP, micro-USB, an explicit request).

**Fix** (patch 0052). No rerun while a PD contract is active, and at most two reruns without PD. After that the port is treated as SDP and the PD contract or the Type-C Rp sets the limit. The counter resets when USB is unplugged.

**Result.** Hot-plugging the Mac gave a 3000 mA input limit; AICL settled at about 2375 mA for what the Mac supplies (was 500 mA), and the battery charged from 82 % to 90 %.

#### 3. After a thermal charge pause, the input limit kept its old value

**Symptom.** When charging resumed after a thermal pause, the input limit stayed at 1650 mA instead of the 3000 mA of the Mac then attached. 1650 mA was left over from an earlier 9 V PD charger.

**Cause.** While paused, USB input is suspended and the driver treats USB as absent, so it skips setting the current. On resume it did not recompute the limit, and it skips the write when the cached last value matches, so the old value stayed. This time the old value was lower and did no harm. The other way round (a 3 A charger, swapped during the pause for a 500 mA computer port) could leave a 3 A limit, relying on the chip's AICL to back off.

**Fix** (patch 0053). Whenever USB input resumes (thermal, user or suspend), the input limit is recomputed and applied after 100 ms, and the cached limit is cleared when USB goes offline so the next write always happens.

**Result** (real overheating, 2026-12-14). Charging paused at 41.0°C; during the pause the Mac was replaced by a PD charger; at 38.8°C charging resumed and within about 10 s the kernel logged `input current limit 1650 mA (… PD at 9000 mV)` for the new charger.

#### 4. During a thermal charge pause the battery powered the whole phone

**Symptom.** From 14-r30 to 14-r57 the thermal service paused charging at 41°C. In a real overheating test the battery discharged for the whole 20-minute pause, still at about 1.3 A at 45°C, dropping from 97 % to 88 %, and cooled down slowly. Stopping charging entirely at 41°C while CPU throttling only began at 43°C was also the wrong order: charging went from full speed to zero with no steps in between.

**Cause.** The old service stopped charging by suspending USB input (writing `status`, which sets USBIN suspend). With USB input off the battery supplies everything, and discharging heats the battery too, so the pause made it hotter. Stock ASUS, Pixel and other phones **stop charging the battery but keep USB powering the phone**, and step the charge current down first.

**Fix.**
- The kernel (patch 0054) adds the two standard Linux charge controls:
  - `charge_control_limit` (0-3) steps the battery charge current down, using the stock ASUS `qcom,thermal-mitigation` values: none/1500/1000/500 mA;
  - `inhibit-charge` in `charge_behaviour` stops charging the battery while USB input keeps powering the phone.
  - Both are applied by the software JEITA worker, taking the lower of these and the temperature-band limits. `thermal_protection` shows the current `charge_limit` and `charge_inhibit`.
- `z01r-battery-thermal` (device 14-r58) uses them: 1.5/1.0/0.5 A at 41/43/45°C, battery charging stopped at 48°C, CPU throttling still at 43/45/47°C, and power-off at 60°C as before. The thresholds follow other SDM845 phones (Pixel 3 steps down from about 39-42°C and stops at 48°C; OnePlus 6 drops to 750 mA at 45°C). The stock `thermal-engine` configuration in the `vendor` partition is encrypted, so the stock thresholds could not be read directly.
- Charging is not inhibited at or below 25 % and always resumes at 20 %, because the aged battery can brown out carrying the phone when low.

**Result** (2026-12-14, 60 % battery, 9 V PD charger):

| Setting | Charge limit | Measured battery current | State |
| --- | --- | --- | --- |
| No limit | 1.5 A (JEITA fast-charge cap) | 1.54 A | Charging |
| `charge_control_limit` 2 | 1.0 A | 1.03 A | Charging |
| `charge_control_limit` 3 | 0.5 A | 0.54 A | Charging |
| `inhibit-charge` | — | 0.01 A | `Not charging`, USB still `online=1` |
| Restored | 1.5 A | 1.54 A | Charging |

With charging inhibited the battery current is near zero instead of a discharge. The steps have not yet been fully retested under real heating.

#### 5. Debugging note: do not read the PMIC regmap debugfs

While chasing problem 2, a single `grep` over `/sys/kernel/debug/regmap/*/registers` (every PMIC register) reset the phone at once. Reading some PMIC registers has side effects (clearing status or triggering hardware actions), so bulk reads are unsafe. To see register values, log the specific registers from the driver with `dev_dbg`/`dev_info`.

## Display, storage, communications and peripherals

| Function | Verified on the handset | Additional coverage |
| --- | --- | --- |
| Display and touch | DSI LCD, backlight, FT8716 touch, Console/BuffyBoard, Xfce/LightDM and four-way X11 display plus touch alignment. | 14-r27 manual Xfce installation required `xf86-input-libinput`; installing it restored touch. |
| Graphics and video | Adreno 630 Freedreno GBM and Turnip Vulkan. Qualcomm Venus decoded 2560×1440 H.264 in a 30-frame hardware-only test, producing NV12 through `v4l2m2m-copy`. With p61-r6, 1080p60 H.264 plays smoothly in Parole (GStreamer `v4l2h264dec`, `xvimagesink`) with Venus at 200 MHz. 4K30 H.264 decodes at 37.6 fps with zero-copy DMABuf, but every tested display path (xvimagesink, glimagesink, mpv `v4l2m2m-copy`) reaches only 10–18 fps. | Tested mpv defaulted to software until hardware decode was explicitly enabled. Sustained decoding has its own coverage. Hardware **encoding** works from p61-r33 (14-r68) with NV12 input; see [Venus hardware encoder](#venus-hardware-encoder-no-frames-then-the-whole-phone-hangs-at-the-end-fixed-in-14-r68). |
| UFS and microSD | Internal A boot with matched boot/root images and independent microSD boot. The internal microSD slot passed direct readback of data written and synced during testing. | Basic reads/writes were exercised separately from capacity or stress testing. |
| Wi-Fi | WCN3990, 2.4/5 GHz observations, regular-user local `nmtui`, LAN SSH, DHCP/DNS/HTTPS and saved profiles after reboot. Factory MAC and board data were checked. | Regulatory domain and hardware constraints depend on the region and AP; remote serial authorization may differ from a local seat. |
| Bluetooth | Logitech M585/M590 and Apple keyboard actual input and reconnection. QCY AilyPods A2DP played after case reconnection and after an unattended r27 standard-image reboot and short s2idle wake. | Bluetooth microphone and PAN still need functional validation. |
| Built-in and 3.5 mm audio | Internal left/right/stereo speakers heard on the handset, built-in microphone recording, 3.5 mm insertion/removal and left/right playback including an Apple headset. | Since 14-r112 a wired headset can record (level checked, the recording was not listened to), its middle button works, and the output switches when headphones are plugged in. Volume buttons of Android headsets and three-pole headphones are untested; the volume buttons of Apple headsets are not resistive and do nothing. WCD934x TX11 feedback is a different route from the tested microphone. |
| Motion, optical and vibration | SSC acceleration/gyro/magnetic/fused-orientation samples; accelerometer-driven Xfce rotation (optional and off by default from board-profile 1-r5; `z01r-autorotate on`); front light/proximity and rear RGB raw readings. The early Console test also observed BuffyBoard touch vibration stop when the screen blanked. | Calibrated lux, proximity events, compass accuracy and a complete haptics test remain open. |

[Display and USB kernel history](porting/KERNEL-DISPLAY-USB.md) · [Audio, graphics and sensor details](porting/KERNEL-IO.md) · [Userspace and connectivity](porting/CONNECTIVITY.md)

### Venus hardware encoder: no frames, then the whole phone hangs at the end (fixed in 14-r68)

Venus H.264 hardware encoding works from p61-r33 (device 14-r68). Kernels up to 14-r58 (p61-r23 and earlier) still have this problem; upgrade before using the encoder.

#### Symptom

- Encoding NV12 with GStreamer `v4l2h264enc` (for example `videotestsrc ! video/x-raw,format=NV12,width=1920,height=1080 ! v4l2h264enc`) produces no frame; it just appears to wait.
- About a minute later (when GStreamer times out and sends end of stream) the phone becomes very slow (load average above 20), shutdown hangs (the screen shows a Bluetooth `memdump timeout`), and only a long press on the power key turns it off.
- Hardware **decoding** is not affected.

Log (2026-12-14, p61-r23, `z01r-persistent-log on`):

```
arm-smmu 15000000.iommu: Unhandled context fault: fsr=0x402, iova=0xdd757700, fsynr=0x33, cbfrsynra=0x10b0, cb=9
qcom-venus aa00000.video-codec: no valid instance(pkt session_id:ff, pkt:21001)
qcom-venus-encoder aa00000.video-codec:video-core1: enc: event session error 0
qcom-venus aa00000.video-codec: SFR message from FW: Exception: TID = Unknown IP = 0x91e0 FA = 0xdfc00058 cause = 0x10
```

Then: the Venus interrupt (GIC 206) at about 49,000 per second, 43 % IO pressure, a stopped I2C bus, `blk_mq_timeout_work` and an RCU stall. The journal stops after the RCU stall because storage is stuck. A OnePlus 6T (also SDM845) on a 7.4 mainline kernel faults at the same address, so this is a mainline Venus driver problem with SDM845 encoding, not the ASUS firmware (`VIDEO.VE.5.2-00051`, the same family as linux-firmware venus-5.2).

#### Cause

Three mainline driver problems add up:

1. **CAPTURE (output) buffers too small, all rejected by the firmware.** The driver sized the output buffers from the application's request: 2,076,672 bytes for 1080p from GStreamer. The firmware's buffer requirement (bufreq) is 2,088,960 bytes. The firmware answers every undersized buffer with `SESSION_ERROR 0x1008` (`HFI_ERR_SESSION_UNSUPPORTED_SETTING`), and mainline treats that error as non-fatal: it is neither printed nor acted on. The firmware takes three input frames and stops, with no output at all.
2. **End of stream with a fake address.** At end of stream the driver sends the firmware an empty EOS buffer at the hard-coded address `0xdeadb000`, which is not mapped in the SMMU. The firmware dereferences it, reports `SESSION_FATAL 0x1001`, triggers an SMMU fault and crashes. The decoder has long used a real, mapped buffer; only the encoder still used the fake address.
3. **The interrupt storm after the crash takes the phone down.** The Venus interrupt is level triggered and stays asserted while the firmware is dead. The hard IRQ handler runs tens of thousands of times per second and saturates CPU0; block I/O work on CPU0 starves, UFS requests time out, RCU stalls and the whole phone hangs.

#### How it was found

A series of test-only kernels (p61-r24 to r32, never published) added tracing step by step: every HFI command and property sent to the firmware, every event and error code it returned, and each buffer requirement. r26 showed four `0x1008` errors. r27 showed that all twenty-odd encoder properties were accepted and that the four rejections matched the four output buffers. With larger output buffers r28 got H.264 out of the firmware, then at end of stream saw `0x1001` with data `0xdeadb000` followed by the SMMU fault, matching the 2026-12-14 hang.

#### Fix

Kernel patch `0055-media-venus-fix-encoding-with-the-SDM845-v4-firmware.patch` (p61-r33):

- Output buffers are at least the size the firmware requires.
- End of stream uses a real, mapped buffer, as the decoder does.
- A rate guard at the very start of the Venus interrupt handler disables the interrupt above 20,000 per second. Video then needs a reboot to come back, but the phone is no longer taken down. Normal encoding raises a few hundred interrupts per second, far below the limit. The guard never fired in testing; it is a safety net.

#### Test results (2026-12-15)

- Release kernel p61-r33 (only 0055), as a regular user in the `video` group: 60 NV12 frames each at 1920×1080, 1080×2246 (portrait) and 2246×1080 (landscape), two rounds. All frames came out as H.264 Baseline, ffmpeg decoded them with 0 errors, end of stream completed, no SMMU or firmware errors, 839 Venus interrupts in total.
- Test kernels with the same fix: about 137 fps with 1080×2246 NV12 fed straight into the encoder; 3 h 9 min of continuous encoding at 30 fps (329,516 frames) without errors.

#### Usage notes

- **Permission.** A regular account needs the `video` group to open `/dev/video*`. The image's `user` is not in it by default: run `sudo addgroup user video` and log in again (systemd user services only get the new group after a reboot).
- **Input must be NV12.** The SDM845 firmware does not take RGB input. With RGBA8888 it answers the buffer requirement query with `0x1002` and hits `Err_Fatal` (the driver recovers, but encoding fails). Qualcomm's downstream driver never sends RGB to the firmware either; it converts in userspace. Convert screen or camera RGB to NV12 first:
  - CPU: GStreamer `videoconvert n-threads=2` with a `queue` before and after: about 126 fps at 1080×2246, only about 76 fps without the queues.
  - GPU: import the source DMA-BUF into EGL and let a shader write straight into the encoder's NV12 buffers exported with `VIDIOC_EXPBUF` (Y as `R8`, UV as `GR88`): about 130 fps at 1080×2246 with about 1 ms of CPU per frame.
  - Example: the V4L2 encoder path of wayvnc/neatvnc 1.0.4 only sends RGB; it logs `Failed to find a proper pixel format` and falls back to uncompressed transfer.
- **Input buffers are aligned.** NV12 stride is aligned to 128 and Y lines to 32 (at 1080×2246: stride 1152, 2272 Y lines, UV starting at 2,617,344 bytes). Programs that use V4L2 directly must set the real picture size with `VIDIOC_S_SELECTION` (`V4L2_SEL_TGT_CROP`) on the OUTPUT queue; otherwise the stream is coded at the aligned size with a green border on the right and bottom.
- **Buffer count.** `VIDIOC_REQBUFS` may allocate more CAPTURE buffers than requested; use the returned `count` (neatvnc 1.0.4 sizes its array from the request, writes past it and crashes).
- **Frame rate limit 480.** GStreamer caps with a higher framerate (for example `1000/1`) fail with not-negotiated.
- **X11 screen capture speed.** Under Xorg (modesetting + glamor) `ximagesrc` reaches only about 25 fps at 1080×2246. The limit is reading the picture back from the GPU, not the encoder. Faster capture needs a zero-copy path (DRI3 pixmap DMA-BUF converted on the GPU).

## Features still awaiting functional verification

Camera capture (main, wide and front), flash/OIS, fingerprint recognition, NFC, SIM service, calls, SMS, cellular data and GNSS remain outside the verified feature set. A binding, modem/QRTR enumeration or the presence of a vendor driver describes an integration stage. Normal filesystem sync/unmount and power-key shutdown were observed, with some builds also showing unexpected reboot; a long uninterrupted poweroff and actual watchdog/power-loss recovery are open. Use [the chronology](porting/HISTORY.md) to locate the software version and hardware method for each result.
