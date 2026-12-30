# 7.4 driver review and fixes (2026-12-23 to 30)

[繁體中文](CONCURRENCY-AUDIT.zh-TW.md) · [Porting history](README.md) · [Hardware status](../HARDWARE.en.md)

Problems found and fixed after 14-r81 in the speaker amplifier, hotspot DNS, charging, USB Type-C, dwc3, ADC, haptics, video codec, headset codec, SlimBus, audio DSP and display code. The Chinese edition carries the step-by-step CPU interleavings.

## Release state

All fixes below are in kernel `linux-asus-z01r` 7.4.0-r31 and device package 14-r112 (2026-12-30): source, `@z01r` packages and GitHub release 14-r112. The two amplifier fixes and the hotspot DNS fix were already in 7.4.0-r4 / 14-r83. Fixes 1 to 80 are listed one by one; the later ones are summarised under [Later rounds](#later-rounds-740-r17-to-r31), and every commit is in the [commit list](KERNEL-COMMITS-R31.md).

## Method and limits

The races were derived by reading the source: list every path that can run concurrently and every shared variable, and report only cases where a concrete two-CPU interleaving can be written. **Only fixes 43 and 58 were reproduced on the phone as races**; for the others, device tests show only that the changes did not break existing functions. "Reachability" is a judgement from the trigger conditions, not a measurement.

## Fixes

| # | Commit | Problem | Reachability |
| --- | --- | --- | --- |
| 1 | `92cf21b6e49e` | tfa98xx: init work re-queued the monitor after it was cancelled; a stopped amplifier kept being polled every 5 s | low |
| 2 | `fdc28ca8ae25` | tfa98xx: Stop control cancelled init work while holding the mutex that work takes (deadlock) | low |
| 3 | `89a960c44cfc` | a thermal poll racing suspend prepare left charging off and USB input suspended until the next suspend cycle or reboot | narrow, no fault needed |
| 4 | `fb84294d59cc` | a fault during wet sampling suspended input with no dry recovery | rare |
| 5 | `62b9a3d45b7d` | charge limit read twice; a write of 0 in between disabled charging and logged a false JEITA failure | self-recovering |
| 6 | `723eaf8bf12d` | the retry after a failed first resume called the JEITA worker directly; two instances could leave inhibit ineffective | needs a failed first resume |
| 7 | `2cc415ecb034` | sysfs writes could queue work on a charger being removed | manual unbind |
| 8 | `a71e64bfea63` | TCPM Hard Reset overwrote pending PORT_ERROR / VBUS events | narrow |
| 9 | `ab71f4ba9ded` | a `port_type` write made while sending Accept was overwritten | a few ms |
| 10 | `83c793e0bf6f` | sysfs could queue on the TCPM worker during unregister (NULL dereference) | manual unbind |
| 11 | `e620474d0d2f` | late PD RX interrupt re-enabled reception that had been turned off | narrow |
| 12 | `ecf9287b4a60` | invalid PD message size passed uninitialized data to TCPM and leaked the RX buffer | malformed packet |
| 13 | `44ca7e11f7ff` | dwc3 error recovery raced gadget removal, suspend and pullup | needs a command timeout or a bad event count |
| 14 | `a15d1d450122` | debugfs `mode` could queue drd work during teardown | root only |
| 15 | `b20e5ceeed7e` | early role request dropped, or VBUS override left on, at probe | boot window |
| 16 | `07360ab1cb14` | a late ADC interrupt let the next reader take an unfinished result | IRQ delayed over 100 ms |
| 17 | `d41a1b44f0d7` | error state not reset on gadget init; device mode rejected everything until reboot | low |
| 18 | `18b503020c49` | legacy glue could lock a core mutex before it was initialised | very low |
| 19 | `1a3d165b32e1` | unlocked DCTL update in run/stop could set Run/Stop again | low |
| 20 | `9debb6f12ca9` | SETUP completion lost between state check and reinit | low |
| 21 | `a60fd579674e` | recovery ran without a PM reference | manual runtime PM |
| 22 | `bc3a10d07e34` | wakeup handler raced a role change that removes xHCI | manual runtime PM |
| 23 | `5fd3be552416` | reading `select_usb_power_delivery` during removal could write `buf[-1]` | manual unbind |
| 24 | `c341b600cd56` | NCM kept a half-built NTB across disconnect; packets sat in the old NTB after replug until it filled (looks stalled at low traffic) | **medium** (unplug under traffic) |
| 25 | `69b6c109b433` | u_ether read `port_usb` after it could be cleared | very low |
| 26 | `fc49370ce93d` | u_serial read `port_usb` outside the lock before waking | very low |
| 27 | `a9ab3b59667d` | haptics close could cancel the stop and leave the motor module on | very low |
| 28 | `35395d46620c` | an effect could be started during suspend | very low |
| 29 | `7287fc4d79f9` | probe did not stop a motor left running (PMIC state retention unverified) | very low |
| 30 | `6899b0cee570` | a failed STOP write skipped module disable | SPMI error |
| 31 | `112be246f374` | Venus recovery disabled the IRQ twice and never re-enabled it; recovery ran while suspending | repeated firmware errors |
| 32 | `4d01fccdb7c1` | encoder queried buffer requirements after dropping power | very low |
| 33 | `f2c461766b3c` | decoder waited for firmware under `inst->lock` (also at session release), blocking the IRQ thread on resolution change; buffers returned while firmware still owned them | **low to medium** |
| 34 | `f77fd4553a5c` | encoder entered DRAIN after sending EOS | very low |
| 35 | `2b3f31cc1326` | get_property and flush shared one completion | needs two threads |
| 36 | `2e698f532599` | three narrow windows: IRQ and delayed work at close, DPB ownership at queueing | very low |
| 37 | `023903187f7f` | fuel gauge: the current-based fallback status had the sign reversed, so charging and discharging were swapped | **reproduced**: charger status unavailable, or gauge just bound |
| 38 | `e8b0c5331b8c` | device tree: an always-on `cam_ldo` node, identical to the Poco F1 one, held GPIO 99 high; on this phone that is the touch reset, which never took effect | **confirmed on the phone**, always |
| 39 | `0eb886359748` | device tree: battery node carried the Poco F1 values (4000 mAh / 4.40 V); now 3150 mAh / 4.3575 V from the vendor C11P1708 profile | display only; charging was already capped at 4.3575 V |
| 40 | `e9cf9d262dfb` | wcd934x: ten ADC/DMIC to MCLK routes listed twice | no effect |
| 41 | `7f22ec277590` | tfa98xx: missing `default:` let unsupported chip revisions continue probing | not on this phone (TFA9874) |
| 42 | `cf8e0418a293` | tfa98xx: start counter cleared outside its lock | no reachable interleaving found |
| 43 | `fe89127feb60` | slimbus ngd: transfer after the TX DMA buffer was freed; late DMA completion or reply writing to a returned stack frame; failed suspend left the device active without DMA | **reproduced** (panic at `0x78`): ADSP restart while the bus is idle |
| 44 | `87b48338bf99` | slimbus stream: port array leaked after a half failed prepare | low |
| 45 | `48a58c9e93a9` | pdr: services freed under the running indication work | ADSP restart during a protection domain restart |
| 46 | `0f6a7efe3f92` | apr: service freed under its RX callback | ADSP restart during playback |
| 47 | `470293d3852a` | wcd934x mfd: codec IRQ enabled before SlimBus has resumed | headset plugged while asleep |
| 48 | `9f4849001361` | wcd-mbhc: plug IRQ before start, deadlock and use-after-free in teardown | card bind and unbind |
| 49 | `bdb1642e0364` | wcd934x: channel lists changed without a lock; stream runtime never freed; stale mixer state after a card rebind | leak **confirmed** (100 allocated, 0 freed in 100 captures); lost microphone after rebind **reproduced** |
| 50 | `5bee042b115c` | q6adm: copp freed while the callback still wakes it; opcode published before the id | extremely narrow |
| 51 | `b404c87081c5` | q6asm: second open of a MultiMedia got the client of the first; late replies not checked | one application opening both directions |
| 52 | `728713f470be` | q6routing: port id cleared between the check and its use as an index | very low |
| 53 | `df832e93584f` | q6core: queried while being removed | ADSP restart |
| 54 | `f551ce8f64a9` | panel: a DSI error during disable left the panel marked enabled, so the next enable skipped the backlight | needs a DSI transfer error |
| 55 | `ce1202d48ce1` | dsi host: read-modify-write of the interrupt register acknowledged a pending command-done, causing a 200 ms timeout | narrow |
| 56 | `1c72220a50ae` | wled: short-circuit handler relit a backlight that was off; brightness-off deadlocked with the OVP handler | short-circuit interrupt; deadlock not on this phone |
| 57 | `4e9599c55fd7` | labibb: short-circuit recovery re-enabled the panel supplies after the panel had turned them off | short-circuit interrupt |
| 58 | `f70982f19eb7` | dpu: the pending frame was counted after the kickoff, so an early completion interrupt was lost and disable waited for a timeout | **reproduced** |
| 59 | `2e1f23bc3ae9` | touch: contacts held while suspending with power off stayed pressed | finger on the screen at suspend |
| 60 | `34a242fb85dd` | ath10k: interrupt state derived from the recovery flag, left disabled after a firmware restart | modem restart while the interface is down |
| 61 | `894755ab5baf` | ath10k: recovery count never cleared when a stop interrupts it; work cancelled in the wrong order | interface stopped during recovery |
| 62 | `60635056fe0c` | ath10k: QMI event work still running at unregister | driver removal only |
| 63 | `019b71b20e78` | hci_qca: timers armed again by the pre-shutdown command, partial frame kept across power-off | Bluetooth off and on within 2 s |
| 64 | `e4655ccc00ea` | hci_qca: memdump timer pending when its memory is freed | firmware crash plus driver removal |
| 65 | `098885df47ea` | hci_qca: skb leaks on memdump error paths | firmware crash |
| 66 | `081ff93e56e3` | fastrpc: buffers, contexts and sends outlive the rpmsg device | sensor DSP restart |
| 67 | `b42126f56a32` | qcom pas: proxy votes released twice | DSP start timeout after handover |
| 68 | `6aea2ccd7ea9` | glink: removal waits for a work that waits for tx room, recovery hangs | DSP dies with the tx fifo full |
| 69 | `419291ebb214` | sysmon: endpoint freed while another remoteproc sends an event | two DSPs restarting together |
| 70 | `1381a530e778` | cpufreq-hw: throttle interrupt disabled twice, enabled once | CPU cluster taken offline while throttled |
| 71 | `1604dbcc43c1` | ath10k: start() clears the crash flag that a waiting restart_work has just set, so commands to the halted firmware time out one by one while holding the RTNL | interface opened just after a firmware restart, **seen on r13** |
| 72 | `68c7227172bd` | ath10k: a wedged device could never be started again; the state was also set without the mutex | four failed recoveries |
| 73 | `22a037c21471` | slimbus ngd: the RX callback requeued its buffer while the channel was torn down and the buffers freed | SlimBus suspend or ADSP restart while a message arrives |
| 74 | `de580b881d16` | spmi-pmic-arb: apid range updated without a lock, so an interrupt could be left uncleared; cleared unmapped interrupts are logged again | concurrent PMIC driver probes |
| 75 | `b93b2c834c0e` | ipa: modem stop called `ipa_stop()` without the RTNL; a second `napi_disable()` never returns | closing `rmnet_ipa0` while the modem stops |
| 76 | `b6ad67bbb31e` | adreno: jobs could run with the GPU clocks off, on resume and when suspending during a recovery | suspend with GPU jobs held back |
| 77 | `d1a0e5a89314` | adreno: timestamp read from an unpowered GPU | forced reboot with user space running |
| 78 | `7fcc8f282976` | ath10k: start() on a running device failed for good, like 72 | two processes toggling the interface during a firmware restart |
| 79 | `50b192632d49` | ath10k: cooling device leaked after a failed start; stale temperature reported across a restart | driver unbind; restart during a read |
| 80 | `21f687773aa1` | ath10k: firmware WLAN.HL.2.0 never answers the temperature request; stop asking after two timeouts if it never answered (verified in 7.4.0-r16) | every read of `temp1_input` |

Fixes 37 to 42 were found while documenting the code, not by the concurrency audit.

Also in 14-r83: the hotspot dispatcher now runs `reset-failed systemd-resolved` before restarting it, so repeated hotspot toggling no longer hits the start limit.

## Later rounds (7.4.0-r17 to r31)

From 2026-12-25 to 30 every driver that the phone uses was read again, not only for races but also for error handling, runtime PM, object lifetime and the lengths of data received from the DSPs and firmware. Hardware parameters were compared with the ASUS kernel and the vendor data on the phone. This gave more than 200 commits, see the [commit list](KERNEL-COMMITS-R31.md). Most problems were found by reading and never happened on the phone; the commit messages say which ones were reproduced.

### Measurable on the phone

| Symptom | Cause | Fix | Before → after |
| --- | --- | --- | --- |
| After an audio DSP restart the DSP sometimes refused every stream; a cold boot runs the same code | the firmware sometimes answers an old version query, and the kernel took the firmware version for an API version and used a format the firmware rejects | `fe80b86f0daa` | about 3 % → 0 of 100 |
| `vcodec0_gdsc status stuck at 'off'` on resume when suspended during video coding | the power domain was still under hardware control when it was turned on again | `fc02abf72558` | 16/16 warnings → 0/16 |
| Stopping the sensor DSP took 5 s longer | the firmware had already signalled the shutdown by interrupt, the kernel waited for a reply that never comes | `f1ff8d71fec4` | about half timed out → 0 of 20, 0.03 to 0.06 s |
| No PD messages after a PD hard reset, charging stayed at the default current | the hard reset was not really sent and the PD PHY was not restarted | `00e583ed69ec`, `9f58e8bd9db3`, `9daf388638eb`, `4663f83a6c0b` | hard reset provoked by dropping messages: contract back in 1.8 to 3.4 s |
| Input limit stayed at 500 mA when PS_RDY was lost while the hub got its power supply | charging was not started again after a broken off role swap | `554485241dde` | 500 mA → 1650 mA |
| VBUS and role followed the CC lines during a power role swap | the phone did not hold its own role | `8ab89e044e3d`, `5a3ca3039341` | 5 of 5 removals of the hub power supply: phone supplies VBUS again within 1.8 s |

### ASUS hardware parameters

| Part | Before | Now (ASUS value) |
| --- | --- | --- |
| Vibration motor | 3.6 V at full strength, 4878 µs period | 2.52 V, 4255 µs (`f56f6c98f12c`, `c33b9fe93172`), and at most 15 s at a time |
| Flash LED | two channels, 1500/500 mA | one channel, 800 mA flash, 200 mA torch (`e0e0aad3aeac`) |
| Battery charge voltage | always 4.3575 V | falls with the time of use: 4.3575 V new, 4.30 V after 12 months, 4.25 V after 18 months. The kernel offers the setting (`3eb9d4340165`), and `z01r-battery-thermal` picks it from the time of use that ASUS recorded in the `batinfo` partition. Without a valid record the kernel default of 4.30 V stays |

### User space (device package 14-r112 and others)

- Clean power-off when the battery still drains for about 30 s at 1 % and below 3.6 V, or below 3.3 V.
- The battery daemon looks again for the charger and frequency limits if their drivers appear later, and leaves no limit behind when it is stopped.
- Wired headphones take priority over the speaker while plugged in, both ears are equally loud, and the wired headset microphone is available (`device-asus-z01r-board-profile` 1-r7).
- The watchdog is fed from early boot on and the feeder restarts if it is killed (`z01r-server-recovery` 2-r5). The phone reboots 10 s after a kernel panic.
- Firmware for RTL815x USB Ethernet adapters (`linux-firmware-rtl_nic`).
- The phone tells the USB host that it draws up to 500 mA instead of 2 mA.

### Tests on the phone (7.4.0-r30, 2026-12-29 and 30)

7.4.0-r31 differs from r30 in one thing: the PD PHY driver of r30 had test module parameters that drop messages on purpose, and r31 does not. These are the r30 results.

- **Mac**: 5 V / 3 A in both orientations, USB networking 37 MB/s up and 41 MB/s down with matching content, ping 200/200.
- **USB PD charger (9 V / 1.67 A)**: contract in 0.8 s in both orientations; PS_RDY dropped 5 times, back within 1.8 s each time; about 48 minutes connected without a hard reset.
- **Hub with its own power supply**: connected 3 times with dropped messages and twice without, 9 V each time and USB stayed connected; 5 removals of the hub power supply, the phone supplied VBUS again after about 1.8 s.
- **Phone as source**: cable pulled 14 times, VBUS went off every time; USB storage read back correctly in both orientations.
- **Audio**: speaker, headphones and built-in microphone started and stopped repeatedly without a failure; an Apple four-pole headset was plugged and unplugged, also while recording, and its middle button works.
- **Other**: Bluetooth, sensors, Wi-Fi, suspend, video encoding and decoding without a failure or kernel warning; boot in 22.6 s.

The volume buttons of the Apple headset give no signal because they are not resistive. Volume buttons of Android headsets and three-pole headphones were not tested.

## Device verification (7.4.0-r5 to r16)

Test builds 7.4.0-r5 to r8 and r10 to r12 (device 14-r84 to r87 and r89 to r91) were installed with apk and rebooted; no whole-image flash. Fixes 59 to 70 are in 7.4.0-r13 (device 14-r92), installed the same way. Storage (UFS clock gating, timeout and error handling; SD power interrupt and runtime PM) was read without finding anything to fix. Static checks (W=1, sparse, smatch, coccicheck, project rules) added no warnings on the changed files.

- Charging: 1800 charge-limit toggles, 100 inhibit/auto toggles, 6 suspend cycles. Real charge current at low battery not measured.
- USB / Type-C: repeated UDC reconnect, role and `port_type` switching, unbind/bind, suspend. Cable replug, OTG storage and 9 V PD were tested for the first TCPM/dwc3 round only.
- Haptics: vibration measured with the accelerometer (idle 0.005, running 0.027), kill -9, suspend, unbind.
- Venus: 1080p encode/decode, VP9, killed clients, parallel sessions, idle close, suspend while encoding. Firmware-crash recovery not exercised.
- Fuel gauge, r8 against r10: status read after rebinding, before the first charger event, on USB and on battery. Reversed on r8, correct on r10.
- Touch, r8 against r10: 3 screen off/on cycles, rebind, suspend; 5 more suspends with the screen off on r10. GPIO 99 never went low during probe on r8 and does on r10. Finger input on the console and the power key were checked by hand on r10; the graphical session was not.
- Audio, r8 against r10: capture alone, 1 kHz playback recorded by the microphone, 5 interrupted playbacks. Similar recorded level. The left speaker is much quieter than the right on both builds; cause unknown.
- Codec and QDSP6, r10 against r11: 100 captures freed 0 streams on r10 and 100 on r11; the microphone survives a card rebind; restarting an idle ADSP panicked r10 and not r11; capture after 3 suspends. Headset plugging not tested.
- Display, r10 and r11 against r12: about 16 screen cycles while three threads change the brightness and the console redraws. r10 left 4 frames pending with 3 timeouts, r11 had 2 timeouts, r12 none (113 kickoffs, 113 completions). The error paths of fixes 54 to 57 (DSI error, short-circuit interrupt) were not triggered.

- Wi-Fi, r12 against r13: modem restarted while the interface is down. On r12 `ip link up` times out and Wi-Fi stays unusable (**fix 60 reproduced**); r13 reconnects within 4 s, 2 of 2, and recovers from a restart while connected.
- Bluetooth, off and on again within 1.8 s: 20 cycles on r12, 40 on r13, all succeed. Broken frames 4 against 1 and 3 per 20 cycles: too close to show an effect of fix 63.
- DSPs: 10 SLPI and 18 ADSP restarts on both builds, and 6 simultaneous restarts of three DSPs on r13, all recover. CPU clusters offline and online, suspend and UFS readback unchanged. The triggers of fixes 59, 61, 62, 64 to 70 were not reproduced.
- r14: 10 interface close/open cycles, 20 Bluetooth cycles, 18 ADSP and 10 SLPI restarts, CPU hotplug, 4 suspends and UFS readback pass. The Wi-Fi lockup behind fixes 71 and 72 was **not reproduced again**: that needs a modem stop, which can reset the phone. 
- r15 (fixes 73 to 79): the same set passes, plus 6 suspends with the GPU rendering (`kmscube`), which kept rendering after each resume. None of the original races were reproduced; 75 needs a modem stop and was not exercised.

Fixed in device 14-r93 (sensors package 1-r7): after an ADSP restart the compass disappeared. The generic iio-sensor-proxy udev rules tag both fastrpc nodes, so the SLPI sensors were bound to `fastrpc-adsp` and removed with it. `92-z01r-sensors-slpi.rules` clears that tag; 3 ADSP and 10 SLPI restarts and a suspend keep the compass and accelerometer.

## Known and not fixed

- Stopping the modem by hand shortly after boot with Wi-Fi connected can reset the phone (2 times on r12, 3 on r13, so not caused by fixes 59 to 70; some attempts did not reset). UFS requests stall first, the reset follows about 6 s later without a panic record. Normal use never stops the modem.
- Restarting the ADSP at 3 s intervals logs many SlimBus write errors (-121) while it stops; recording works afterwards. Also present on r11 and r12.
- **Fixed** by `92c48795d457`: FastRPC buffers of the ADSP and CDSP could not be freed safely after their device was removed. Nothing on the phone uses these two.
- **Fixed** by `fe80b86f0daa`: the DSP refused every stream after one of 18 ADSP restarts (`DSP returned error[1]`), see [Later rounds](#later-rounds-740-r17-to-r31).
- DSI transfers check the power state before taking the lock, and host power switching does not take the command mutex; needs a second DSI command source, which this phone does not have.
- labibb over-current path can unbalance its interrupt enable count (not enabled in this device tree); `msm_mdss_destroy` removes the interrupt domain before the handler (teardown only).
- **Fixed** by `fc02abf72558`: `vcodec0_gdsc status stuck at 'off'` on resume when suspended while encoding.
- `ffmpeg -c:v h264_v4l2m2m` segfaults at 720p, garbles pictures whose width is not a multiple of 128, and turns 1080p into 1088 lines. This is a bug in the ffmpeg 9.1 encoder, not in the kernel: it ignores the stride and height that the driver reports. ffmpeg master has fixed the first two (`b8f1598`), 9.1 has not. GStreamer `v4l2h264enc` is not affected. To avoid the crash, pad the height to a multiple of 32: `-vf "format=nv12,pad=iw:ceil(ih/32)*32"`. Decoding a stream that changes resolution can still hang in user space.
- A `35b5:3500` cdc_ether adapter on a PD hub stops passing traffic after suspend, also on the older kernel; an RTL8153 passes 12/12. `ip link down/up` recovers.
- Fixed in configuration (board-profile 1-r6, device 14-r96): the headphone volume element only drove `RX1 Digital`, so the left ear was 41 dB louder; both sides are now fixed at 72 (-12 dB) with software volume. Headphones now outrank the speaker, so plugging them in switches the default sink and unplugging switches back. Both checked by ear.
- Bluetooth earbuds reconnect on their own after resume (BlueZ, 3 of 3, about 3 s). An earlier miss was the earbuds being put back in their case.
- The WLAN.HL.2.0 firmware never answers the temperature request, so `temp1_input` of `ath10k_hwmon` has no value. Up to r15 every read waits 5 s with `conf_mutex` held; fix 80 limits this to the first two reads (verified in 7.4.0-r16: 5.0 s, 5.1 s, then 0 s with `-EOPNOTSUPP`, also after 10 interface toggles).
- Input limit stays at 500 mA after unbinding and rebinding `pmic-typec`, and `serial-getty@ttyGS0` can hit its start limit after repeated disconnects; neither compared with the older kernel.
- `tcpm_queue_vdm_unlocked` is not covered by fix 10 and DP altmode unbind has a use-after-free; unreachable without a port altmode, but must be addressed before upstreaming.
- Venus: completion of a non-blocking flush, `delayed_process` not cleared on stream stop, EOS buffer tag 0, and a narrow window between recovery notification and `m2m_ctx` release; unreachable or extremely narrow.
- SlimBus device status updates are not serialized: a late capability exchange could race with the codec probe. By code reading only; a plain lock would deadlock with the codec child probe.
- Side observation: the NCM TX timer restarts every 300 µs while the host does not receive; power impact not measured.
