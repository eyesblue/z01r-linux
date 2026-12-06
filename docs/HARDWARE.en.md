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

## Display, storage, communications and peripherals

| Function | Verified on the handset | Additional coverage |
| --- | --- | --- |
| Display and touch | DSI LCD, backlight, FT8716 touch, Console/BuffyBoard, Xfce/LightDM and four-way X11 display plus touch alignment. | 14-r27 manual Xfce installation required `xf86-input-libinput`; installing it restored touch. |
| Graphics and video | Adreno 630 Freedreno GBM and Turnip Vulkan. Qualcomm Venus decoded 2560×1440 H.264 in a 30-frame hardware-only test, producing NV12 through `v4l2m2m-copy`. With p61-r6, 1080p60 H.264 plays smoothly in Parole (GStreamer `v4l2h264dec`, `xvimagesink`) with Venus at 200 MHz. 4K30 H.264 decodes at 37.6 fps with zero-copy DMABuf, but every tested display path (xvimagesink, glimagesink, mpv `v4l2m2m-copy`) reaches only 10–18 fps. | Tested mpv defaulted to software until hardware decode was explicitly enabled. Sustained decoding and other codecs have their own coverage. |
| UFS and microSD | Internal A boot with matched boot/root images and independent microSD boot. The internal microSD slot passed direct readback of data written and synced during testing. | Basic reads/writes were exercised separately from capacity or stress testing. |
| Wi-Fi | WCN3990, 2.4/5 GHz observations, regular-user local `nmtui`, LAN SSH, DHCP/DNS/HTTPS and saved profiles after reboot. Factory MAC and board data were checked. | Regulatory domain and hardware constraints depend on the region and AP; remote serial authorization may differ from a local seat. |
| Bluetooth | Logitech M585/M590 and Apple keyboard actual input and reconnection. QCY AilyPods A2DP played after case reconnection and after an unattended r27 standard-image reboot and short s2idle wake. | Bluetooth microphone and PAN still need functional validation. |
| Built-in and 3.5 mm audio | Internal left/right/stereo speakers heard on the handset, built-in microphone recording, 3.5 mm insertion/removal and left/right playback including an Apple headset. | Wired headset capture and buttons are open tests. WCD934x TX11 feedback is a different route from the tested microphone. |
| Motion, optical and vibration | SSC acceleration/gyro/magnetic/fused-orientation samples; accelerometer-driven Xfce rotation; front light/proximity and rear RGB raw readings. The early Console test also observed BuffyBoard touch vibration stop when the screen blanked. | Calibrated lux, proximity events, compass accuracy and a complete haptics test remain open. |

[Display and USB kernel history](porting/KERNEL-DISPLAY-USB.md) · [Audio, graphics and sensor details](porting/KERNEL-IO.md) · [Userspace and connectivity](porting/CONNECTIVITY.md)

## Features still awaiting functional verification

Camera capture (main, wide and front), flash/OIS, fingerprint recognition, NFC, SIM service, calls, SMS, cellular data and GNSS remain outside the verified feature set. A binding, modem/QRTR enumeration or the presence of a vendor driver describes an integration stage. Normal filesystem sync/unmount and power-key shutdown were observed, with some builds also showing unexpected reboot; a long uninterrupted poweroff and actual watchdog/power-loss recovery are open. Use [the chronology](porting/HISTORY.md) to locate the software version and hardware method for each result.
