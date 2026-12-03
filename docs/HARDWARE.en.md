# Hardware support · ASUS ZenFone 5Z

[繁體中文](HARDWARE.md) · [Porting history](porting/README.md) · [Installation](INSTALL.en.md)

The results below apply to the ZS620KL/Z01R. The port has been tested with several kernel and userspace combinations. Use the version-specific test description when reproducing a result.

| Hardware | What has been verified |
| --- | --- |
| Display, touch and keyboard | Console with BuffyBoard on-screen keyboard. Xfce/LightDM was tested on 14-r25, with optional four-way X11 display rotation and corresponding touchscreen alignment. The 14-r27 manual Xfce installation needed `xf86-input-libinput` for touch. |
| Adreno 630 | Freedreno GBM rendering and Turnip Vulkan rendering have run on the phone. Venus format discovery and CPU AV1 playback are different tests from hardware decoding of a real media stream. |
| Internal UFS and microSD | Internal slot A and separate microSD images have booted. The integrated microSD slot has passed small read/write data comparisons. |
| Wi-Fi and USB to a computer | Local `nmtui` as a regular user, LAN SSH and Wi-Fi rejoin after reboot. USB ECM and ACM provide networking and serial console. NCM also ran in a particular handset/Mac combination. |
| USB OTG and hubs | USB 2.0 data. Tested direct keyboard, mouse and USB storage, phone-powered hubs, and a powered Hub with a card reader and RTL8153 Ethernet. Powered and phone-powered hub modes use different supply roles. |
| Bluetooth input and audio | Logitech M585/M590 and an Apple keyboard have paired and supplied actual input. QCY AilyPods played A2DP audio, reconnected on removal from the charging case, and played in the 14-r27 standard image after a tested unattended boot and a short s2idle wake. |
| Wired audio and microphone | The internal stereo speakers and phone microphone have been tested. The 3.5 mm output passed left/right audio and jack-detection tests. Headset mic, buttons and Bluetooth mic/PAN are separate open items. |
| Sensors, power and keys | Motion samples feed the optional Xfce rotation. Front light/proximity and rear RGB have been observed as raw readings. Basic USB-C charging, power-key shutdown, Xfce volume keys and selected RTC or physical-key wake cases have been exercised. |

Camera capture, flash, OIS, fingerprint recognition, cellular calls/SMS/data, GNSS and NFC are outside the verified feature set. The port has no native USB-C DisplayPort or HDMI output. Long suspend, fast-charge behavior, lux calibration and a broad peripheral/charger matrix need further testing. [Device tree](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/arch/arm64/boot/dts/qcom/sdm845-asus-zs620kl.dts) · [Display and USB evidence](porting/KERNEL-DISPLAY-USB.md)
