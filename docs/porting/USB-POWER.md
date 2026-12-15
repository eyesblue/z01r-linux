# USB OTG, battery charging and thermal protection

[繁體中文](USB-POWER.zh-TW.md) · [Hardware support](../HARDWARE.en.md) · [Driver history](KERNEL-DISPLAY-USB.md)

## USB OTG on the handset

The Z01R port supports USB 2.0 High-Speed OTG. USB data and power roles can differ. The phone acts as Host/Source when it powers a peripheral, Host/Sink with the tested externally powered hub, and Device/Sink when connected to the computer for ECM networking and ACM serial. High-Speed is up to 480 Mb/s at the bus level. A USB 3 drive enumerated in USB 2 mode on this board. ASUS's board DT limits the port to High-Speed; native DisplayPort/HDMI output is unavailable. [Published board DT][dt] · [Linux Type-C roles][typec]

| Test | Evidence |
| --- | --- |
| Early Gen1 RAM baseline, 2026-11-10 | Configured 5 V/500 mA Source. Direct Logitech mouse input worked. LX-1901 and cascaded hubs enumerated, including RTL8153, card reader and Sony storage. The stick reappeared after replug. RTL8153 data transfer was verified in the later #35 run. |
| 7.4 #35 direct OTG | The user operated a USB keyboard and mouse and used a Sony thumb drive. A 1 MiB write, sync and direct readback matched. |
| 7.4 #35, phone-powered hub | Host/Source was read back. Keyboard, mouse and Sony storage worked. A 16 MiB write/sync/direct readback matched byte for byte. |
| 7.4 #35, externally powered hub | Host/Sink was read back. Keyboard/mouse were usable, a Sony exFAT stick passed an 8 MiB write/read test, a replacement FAT32 card passed a 16 MiB SHA-256 comparison, and RTL8153 obtained an address and reached the LAN gateway. The hub's microSD slot also passed a direct read. |
| 7.4 #43 and #48, RAM boot | Moving from the Mac to the phone-powered hub changed Device/Sink to Host/Source. The Logitech recorded 3,111 events on #43 and 1,421 on #48. Reconnecting the Mac restored Device/Sink, charger online/Good, UDC configured and USB SSH. |
| 7.4 #48, installed slot A | Repeated the hub and return-to-Mac test on the installed system. The mouse recorded 2,958 input events. USB SSH and online/Good charging returned without changing the boot ID or either slot image. |
| Hub suspend and resume | In #35 RTC-triggered s2idle, Wi-Fi, RTL8153, mouse and USB storage recovered. One faulty USB keyboard showed enumeration/configuration errors; another Bluetooth test did not capture what triggered reconnection. Installed #48 resumed twice (2 and 16 seconds) with SSC, USB SSH and charging available after wake. |

An early card test used a 16 MiB partition with a FAT header claiming about 29.7 GiB and produced I/O errors. The replacement card and direct comparisons established the verified media results. Source and Sink current limits also describe different electrical paths. [OTG bring-up and suspend history](KERNEL-DISPLAY-USB.md) · [USB gadget and networking](CONNECTIVITY.md)

## USB-C connector protection

The first 500 mA baseline and the later 1.5 A configuration are distinct. An early RAM candidate with the ASUS 5 V/1.5 A setting verified Source/Host, VBUS enabled with a 1,500,000 µA configured limit, and operation of a low-power Logitech mouse. The published p61 DT retains the 1.5 A configuration. A selector readback verifies configuration; a 1.5 A sustained load has yet to be measured. [Published board DT][dt]

PMI8998 OTG fault interrupts, ASP1690 connector overtemperature and PM8998 VADC moisture detection feed the board's protection. The source shuts down and remains latched after a fault. When a dry/cool connector is recognized, Sink input can recover independently. The first automatic-moisture image misinterpreted a positive IIO success return as an error, which locked out Source on a dry connector. The corrected RAM test returned to normal operation. A separate lab image drove software fault paths and observed VBUS off, an unpowered mouse and a latched Source. After the dry sequence and reconnection to the Mac, it recovered Sink/Device, actual `Charging`, and ECM. The lab fault injection exercised software on the handset. Physical heat, moisture, short circuit and overcurrent thresholds were not tested.

In 7.4, the regulator was once visible before all safety dependencies initialized. The fix completes fallible setup and registers cleanup before exposing it. IRQ/work teardown, serialized connector recovery, and a durable PM retry preserve independent user and thermal constraints. A healthy Sink can report a sticky GEN1 VBUS-detect bit; the diagnostic is separate from an actual fault notifier. [7.4 protection and role changes](KERNEL-DISPLAY-USB.md#vbus-charging-and-protection)

## Battery temperature and charging policy

The published Z01R DT enables `asus,soft-jeita` for the PMI8998 SMB2 charger. An early candidate keyed the feature off the root compatible, which the bootloader rewrote to `qcom,sdm845-mtp`, so that image never activated the policy. The charger-node property fixed selection. The SMBX driver samples the PMI8998 fuel gauge for battery temperature and voltage and retains hardware hard JEITA. Battery charging enable is separate from connector, moisture, user and PM USB input restrictions. [Board DTS][dt] · [SMBX implementation][smbx] · [Fuel gauge][fg]

| Temperature before hysteresis | Software JEITA action |
| --- | --- |
| Below 0°C | Disable charging. |
| 0 to below 10°C | Limit fast-charge current (FCC) to 0.9 A. |
| 10 to below 20°C | Limit FCC to 1.5 A. |
| 20 to below 50°C | Up to 1.95 A at battery voltage ≤4.25 V, otherwise 1.5 A. |
| 50 to below 60°C | Limit FCC to 1.5 A and float voltage (FV) to 4.0575 V; disable charging at battery voltage ≥4.10 V. |
| 60°C or above | Disable charging. |

The driver's recovery hysteresis uses 3/13/23°C on the cold side and 47/57°C on the warm side for adjacent-band transitions. FCC and FV also respect the battery-information limits; the normal FV ceiling is 4.3575 V. When settings change, the worker disables charging, programs both limits, and re-enables only after successful writes and when the band allows it. If sensor data is missing/invalid or a write fails, it requests charging off and retries. Before the first valid band, the 30-second battery-registration grace suppresses the expected missing-gauge warning while the stop path stays active. A failed stop write still reports an error. [SMBX source][smbx] · [Linux power supply units][power]

### Handset and software evidence

- **7.1-derived battery thermal rev3, 2026-11-11.** At about 33°C, the handset reported band 3, FCC 1.5 A, FV 4.3575 V, `jeita_cfg=0x1f` and `enabled=1`. Earlier hardware reads showed 0°C/60°C hard JEITA settings. Removing the fuel-gauge driver moved the policy to `fcc_ua=0`, `enabled=0`; rebinding restored `1500000` and `enabled=1`. The first unload attempt had triggered an alignment exception because a notifier and delayed work outlived the old driver. The final test followed the fix, which unregisters the notifier, drains work, releases the supply reference and handles unsuccessful status reads.
- **Driver tests and 7.4 follow-up.** The historical software suite exercised 21 band/hysteresis and 19 worker cases. 7.4 #31 separately passed nine mocked error-path tests, three handset PM prepare/complete cycles with stop/readback/restore, and a normal internal boot reporting JEITA band 3 with charging enabled. Wake callbacks establish that operation, while charging throughout suspend and physical battery temperature extremes remain to be measured.
- **Reading the result.** `thermal_protection` shows the policy, limits and last commanded enable state. Actual charging is checked with the power-supply `status`, voltage/current and input readings. A register access failure can prevent software from confirming the stop command; the independent hardware limit stays enabled. Hardware hard JEITA status, six-band software behavior, and USB connector protection each use separate evidence. [SMBX implementation][smbx] · [Historical test sequence](HISTORY.md)

## Userspace battery temperature protection (14-r58)

The `qcom-battery` thermal zone has no trip points, so JEITA only acts while charging. `z01r-battery-thermal.service` (device 14-r28, charging part rewritten in 14-r58) reads the battery temperature every 5 s, or every second at level 2 and above:

| Battery temperature | Action |
| --- | --- |
| ≥41°C | Battery charge current ≤1.5 A |
| ≥43°C | Battery charge current ≤1.0 A; big cores ≤1.9968 GHz, GPU ≤596 MHz |
| ≥45°C | Battery charge current ≤0.5 A; big ≤1.4592 GHz, little ≤1.3248 GHz, GPU ≤414 MHz |
| ≥47°C | Big ≤1.056 GHz, little ≤0.9792 GHz, GPU ≤257 MHz |
| ≥48°C | Stop charging the battery while USB keeps powering the phone (not at or below 25 %; always resumed at 20 %, because the aged battery can brown out when low) |
| ≥60°C on three readings | Power off |

The three charge current steps are the stock ASUS `qcom,thermal-mitigation` table (1500/1000/500 mA), set through `charge_control_limit` (0-3), new in p61-r23. Charging stops through the `inhibit-charge` value of `charge_behaviour`. The temperatures follow other SDM845 phones: the Pixel 3 steps charging down from about 39-42°C and stops at 48°C, the OnePlus 6 drops to 750 mA at 45°C.

Up to 14-r57 charging paused at 41°C by suspending USB input. That made the battery carry the whole phone: at 45°C the battery discharged at about 1.3 A and cooled down slowly. With `inhibit-charge` USB keeps powering the phone, so the battery neither charges nor discharges.

Each step releases 2°C below its entry point. Three unreadable readings apply the 45°C CPU caps as a fail-safe, never a shutdown or a charge limit. Charging is reset to unlimited when the service starts and exits, so a crashed daemon cannot leave it limited. Current state: `cat /run/z01r-battery-thermal/state`; the limit the charger applies: `cat /sys/class/power_supply/pmi8998-charger/thermal_protection`.

Handset test (2026-12-14, p61-r23, 60 % battery, 9 V PD charger): setting `charge_control_limit` to 1/2/3 by hand gave 1.54/1.03/0.54 A of battery charge current; `inhibit-charge` gave about 0.01 A and `Not charging` with USB still `online=1`; restoring returned 1.54 A. The new thresholds come from the stock current table and other ports; the steps have not yet been fully retested under real heating.

## USB Power Delivery contract (p61-r15)

Up to p61-r14 the connector advertised a 5 V / 500 mA sink PDO, a placeholder from the first TCPM port, and negotiated PD 3.0. On a Mac USB-C port the source sent Soft_Reset about 36 ms after every PS_RDY, so the port renegotiated about 12 times a second and `tcpm-source-psy` produced about 23 uevents a second. The PMI8998 PD PHY received no message in that window (`msg-rx` stayed at four per cycle, `msg-rx-discarded` did not grow), and an earlier PD 2.0 test with the same Mac gave a stable contract.

Patch 0046 sets `pd-revision = [02 00 01 00]` and requests 5 V / 3 A with 15 W operating power, the first PDO of the stock ASUS `qcom,default-sink-caps` (5 V/3 A, 9 V/3 A, 12 V/2.25 A; the stock policy caps 9 V at 1.67 A). After the update the Mac contract is `rev2`, 5 V / 3 A, with no further resets and no `tcpm-source-psy` uevents; a VIA USB-C dock also stays stable.

Since p61-r18 the SMBX charger takes its input limit from the PD contract, or from a 1.5 A / 3 A Type-C Rp when there is no PD, and otherwise from APSD (SDP 500 mA, DCP/CDP 1.5 A). Patch 0049 also puts the PMI8998 in high-current mode; before, the chip stayed in USB 2.0 mode and ignored any limit above 500 mA. AICL still lowers the limit when the source voltage sags. Handset results: a 5 V / 3 A PD charger gave a 3 A limit, AICL settled near 2.3 A and the battery charged at 1.5 A (the JEITA fast-charge cap); a charger offering 5 V / 0.5 A over PD stays at 500 mA; one USB-A charger (BC1.2 DCP) stopped at 325 mA by AICL. The charger log line `input current limit … (BC1.2 …, Type-C …)` shows each decision. 

Since p61-r23 the connector also advertises 9 V / 1.67 A (the stock 9 V limit), still with 15 W operating power and PD 2.0. 12 V is not requested: the stock USB input range is 5-9 V, which p61-r23 also sets once at boot and never rewrites while a cable is attached (rewriting it during a connection restarts PMI8998 detection). Handset result: a PD charger that offers 9 V negotiates 9 V with a 1650 mA input limit. Staying on PD 2.0 matches the stock behaviour: the stock Qualcomm policy engine starts at PD 3.0 and falls back to PD 2.0 when the source has no PPS, so the stock system also runs PD 2.0 on a Mac.

p61-r23 also fixes charging that stayed at 500 mA on a computer. When BC1.2 detection (APSD) gave no result, the upstream driver reran it every second without limit, and each rerun dropped the input limit back to 500 mA. The stock ASUS driver skips APSD while a PD contract is active and otherwise reruns it once. p61-r23 treats the port as SDP once a PD contract is active or after two reruns without a result, so the PD contract or the Type-C Rp sets the limit. Hot-plugging a Mac now gives a 3000 mA limit with AICL near 2.4 A. The input limit is also re-applied when USB input resumes, so an old limit from before a pause is not kept.

## CPU, DDR, GPU, UFS and RF temperatures

| Path | Verified result and open boundary |
| --- | --- |
| CPU and DDR | The early test verified the cluster cooling mappings. A 96°C software-emulated CPU/DDR condition increased the cooling state and cleared back to baseline. 14-r26 uses a device systemd udev rule for CPU passive trips at 75°C and 78°C, retaining 2°C hysteresis and the 110°C critical trip. All eight zones read back correctly. The source-built 14-r26 handset under CPU load reached 81.8°C peak, reduced the large-cluster limit from 2.65 to 2.25 and about 2.00 GHz, and recovered the original limit when the workload stopped. |
| GPU | Each physical GPU top/bottom zone starts passive cooling at 85°C. With one zone emulated at 86°C, `devfreq` state moved 0→1 and the upper frequency limit changed 710→675 MHz, then restored. The test verifies the thermal path with an emulated input; sustained real GPU-load cooling remains open. |
| PMIC, UFS and RF PA | Sensible temperatures were read on the handset. The 65°C UFS/PA trips are notification events; the board DT does not assign storage or PA throttling through a cooling map. |
| Playback comparison | On 14-r25, 720p30 AV1 playback using the 75/78°C policy peaked at 68.3°C over almost five minutes and reported 0/8,985 dropped frames. Higher-quality playback briefly exceeded 80°C. The trips initiate cooling. The separate H.264 Venus hardware decoder test uses a different codec and measurement. |

[CPU workload and cool-down](../BUILD-R26.md#2026-12-02-自建映像實機驗收) · [Userspace rule][udev] · [Venus and graphics evidence](KERNEL-IO.md)

[dt]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/arch/arm64/boot/dts/qcom/sdm845-asus-zs620kl.dts#L5890-L5950
[typec]: https://docs.kernel.org/driver-api/usb/typec.html
[smbx]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/drivers/power/supply/qcom_smbx.c#L777-L877
[fg]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/drivers/power/supply/pmi8998_fg.c
[power]: https://docs.kernel.org/power/power_supply_class.html
[udev]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r/90-z01r-cpu-thermal.rules
