# Kernel communications, audio, sensors and storage

[繁體中文](KERNEL-IO.zh-TW.md) · [Kernel patch inventory](KERNEL-PATCHSET.md) · [Firmware and services](CONNECTIVITY.md)

## Qualcomm communications and Wi-Fi

### WCN3990 appeared and disappeared

The early 7.1-side investigation showed a registered wiphy and successful QMI/HTT/WMI startup before `wlan_process` faulted. The host later reported WMI vdev `-11` and QMI config timeout during recovery. The board data had to be corrected, but using ASUS BDF alone did not stop the crash. rmtfs, tqftpserv, PD mapping and WLFW publication had separately been verified. Those observations ruled out a simple failure to register the driver.

In later comparisons, the HL3.2 firmware advertised quiet-mode capability but the WMI quiet command could crash the subsystem. Command tracing isolated that path. The retained change uses the model-specific check and logging level from the ath10k proposal. Other vendor 5 GHz workarounds have different conditions. Interface survival and application-level Wi-Fi/DHCP tests were both needed. The factory MAC and regulatory domain are separate paths. [ath10k fix][quiet] · [Author's proposal][quiet-upstream] · [Firmware and regulatory details](CONNECTIVITY.md)

### QRTR delays and stale-module false negatives

On 7.4, the remote endpoint's HELLO could arrive before the local HELLO had been sent. A service announcement hit the new gate and failed with `-EAGAIN`; the announcement list was dropped. Some boots showed a modem failure around 40 seconds and Wi-Fi only after 107–153 seconds. A local delayed retry was useful as a diagnostic, but the first module-only test accidentally used an old packaged module: `M=` had generated output in the source tree while the boot payload came from `O=`. The test was repeated after checking the actual symbol, signature and ramdisk.

The local retry and modem polling workaround were withdrawn. Joonhoe Kim's reviewed path reannounces local services after the local HELLO is sent. On the later test path Wi-Fi could associate in roughly 21–27 seconds. Occasional announcement messages without sufficient errno/destination evidence were kept visible. QRTR service publication, usable Wi-Fi, and mobile-network features have separate acceptance criteria. [Public QRTR integration][qrtr] · [Upstream QRTR change][qrtr-upstream]

### GLINK cold-boot panic

An early 14-r11 cold boot with p61-r3 captured an Oops during RX wake in the SMEM IRQ. Matching the PC/offset to the deployed build led to a dereference of an endpoint device before `ept.rpdev` was available. p61-r4 carried the author's GLINK v2 patch 1/2, keeping endpoint access and callback locking consistent and using the endpoint device's hard-wake interface. The separate rpmsg-char patch was not part of this change. The test first used the older SD rootfs to isolate the kernel, then exercised the integrated build. Warm and cold boots, GLINK/QRTR channel readback and an RTC wake passed without the same panic. p61-r5 reused the same logic and changed BTF build configuration. [Public GLINK fix][glink] · [Original v2][glink-upstream]

## WCD934x, internal speakers and SlimBus

| Symptom or concern | Investigation, fix and hardware evidence |
| --- | --- |
| 3.5 mm detection was inconsistent | MBHC conversion results and status registers represented live measurements and could be read stale from regmap cache. Marked the relevant registers uncached and used ASUS-specific ADC thresholds. The 7.4 headset path verified insertion, removal, left/right output, and Apple four-pole headset playback. Headset microphone and button behavior are separate. [MBHC registers][mbhc] · [Board thresholds][threshold] |
| PCM appeared to play but the internal speakers were silent | Identified two TFA9874 amplifiers, retained each one's calibration protection, and tested the real QUAT MI2S board wiring. The SD0 control had no audible output in the comparison. Using the OEM SD1 route, 48 kHz/24-bit PCM with 32-bit slots, produced audible left, right and stereo test segments. Added distinct channel widgets and the ASUS UCM paths. Re25 calibration readback remained protected; software playback state alone could not demonstrate sound. [Speaker integration][speaker] · [Board audio profile][profile] |
| Firmware and IRQs outlived the amplifier component | Delaying publication until initialization completes and synchronizing IRQ/work/firmware callbacks before freeing state corrects component lifetime. Handle failure to queue firmware and preserve calibration readback while blocking programming. [TFA initialization][tfa] · [IRQ lifetime][tfa-irq] |
| Rebinding or DSP down broke SlimBus | Repeated QMI UP, child removal and DSP DOWN led to stale callback, work and DMA ownership. Keep the bus available while clients unbind, serialize teardown, drain callbacks and DMA before freeing buffers, and unregister only if registration succeeded. WCD934x removes child devices before powering off and releases per-bus regmap/IRQ resources. DAPM context detachment clears stale route caches. #40 captured an Oops in route cache lookup; #41 avoided the Oops but lacked an ALSA jack after rebind; #42 reset card-bind state. Testing needs mixer controls and PCM in addition to a clean log. [SlimBus/DMA lifecycle][slim] · [DAPM adjustment][dapm] · [Card rebind][card] |
| TX11 capture route remained unverified | TX9/10/13 and sidetone routes were matched to the ASUS/Qualcomm inputs. TX11 attempts using alternate decimators produced fixed samples, while the TX13 control varied. The speculative TX11 routes were disabled. The internal mic was verified separately through ADC1 → DEC0 → TX0 → SLIMBUS_0_TX, with a 40-second recording. OEM code describes feedback options, but the physical VI input and correct production HAL configuration were not confirmed. Two TX11 mux warnings remain. [ADC routes][adc] · [TX11 boundary][tx11] |

## Sensors, storage and remaining diagnostics

- **Optical sensors.** CM36656 needed a settling interval before using a new sample. For TCS3400 the driver clears AEN, waits for integration and a fresh AVALID, then reads the data, avoiding a stale sample. Cover/uncover and color-card changes were tested through raw values. Calibrated lux and complete proximity-event integration require additional work. The separate SSC motion path reports accelerometer and other sensor samples to userspace and feeds Xfce orientation. [Optical patch][optical] · [Hardware results](../HARDWARE.md)
- **MicroSD and UFS.** Early microSD detect used the wrong polarity; correcting the DTS enabled insertion/removal and read tests. An internal UFS investigation verified the board's rails and described VCCQ2 on the always-on S4 rail. Rootfs loop discovery and `/boot` filesystem checks are separate from UFS link/power. Later ext2 checks used an unmounted filesystem, backups and the normal fsck path. A short read/write comparison is not a whole-device stress test. [UFS rail][ufs] · [Boot and resize](BOOT-SERVICES.md#boot-and-installation)
- **GPU power and IPA diagnostics.** A630 power domains are managed by the GMU. Kept regulator acquisition for legacy GPU families and avoided redundant legacy lookup on A630. Matched the IPA v3.5.1 command TRE count to the effective ring size. These probe and ring changes are separate from early ZAP placement and mobile-data functionality. [Patch 0023](KERNEL-PATCHSET.md)
- **SPMI diagnostics.** The arbiter acknowledged interrupt bits with no Linux mapping, but the handler could fail to count an acknowledgement as handled, leading to a parent IRQ report. Count the acknowledged events and preserve diagnostics for genuinely unhandled interrupts. Occasional IRQ 84 log entries still occur; the IRQ number alone does not identify an APID or prove the same fault. [SPMI change][spmi]
- **Other device status.** FT8716 touch shutdown handling and bindings were carried forward, and USB role and display resume were exercised in separate rounds. The presence of camera, actuator, haptics or audio bindings is evidence of source integration, not proof of physical camera capture, autofocus, fingerprint, NFC, or a validated cellular path. Venus subsequently passed a separate real decode test described below. [Supported hardware and limits](../HARDWARE.md)

## Venus hardware video decoding

On November 17 the handset's mpv configuration was empty and the tested player defaulted to `hwdec=no`, although local elogind ACLs already allowed the Venus device. The explicit `v4l2m2m-copy` path, with software fallback disabled, decoded 30 frames each from 320×240 and 2560×1440 H.264 controls and an actual 2560×1440 clip. MPV/FFmpeg selected `h264_v4l2m2m`, `qcom-venus` and NV12. The same file defaulted to software and yuv420p. A player option enabled the existing hardware path. Sustained playback, other codecs and long-run thermal measurements are separate tests.

[quiet]: https://github.com/eyesblue/z01r-linux/commit/4ad6b59c5368
[quiet-upstream]: https://lists.infradead.org/pipermail/ath10k/2026-April/016893.html
[qrtr]: https://github.com/eyesblue/z01r-linux/commit/116368798c7d
[qrtr-upstream]: https://git.kernel.org/netdev/net/c/743b5c86276b
[glink]: https://github.com/eyesblue/z01r-linux/commit/12062334271e
[glink-upstream]: https://lore.kernel.org/all/20261122-rpmsg-qcom-glink-v2-1-d60419793095@ixit.cz/
[mbhc]: https://github.com/eyesblue/z01r-linux/commit/7188630297c2
[threshold]: https://github.com/eyesblue/z01r-linux/commit/52eda1dec810
[speaker]: https://github.com/eyesblue/z01r-linux/commit/5eb5fd57c73f
[profile]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-board-profile
[tfa]: https://github.com/eyesblue/z01r-linux/commit/1e3ec56c56be
[tfa-irq]: https://github.com/eyesblue/z01r-linux/commit/b23b19ea46f9
[slim]: https://github.com/eyesblue/z01r-linux/commit/4530387c1aad
[dapm]: https://github.com/eyesblue/z01r-linux/commit/2072e5e48c90
[card]: https://github.com/eyesblue/z01r-linux/commit/1daeaa2b9937
[adc]: https://github.com/eyesblue/z01r-linux/commit/9b03287e58f0
[tx11]: https://github.com/eyesblue/z01r-linux/commit/f1fb8d518f0e
[optical]: https://github.com/eyesblue/z01r-linux/commit/c443cf07b858
[ufs]: https://github.com/eyesblue/z01r-linux/commit/31bea22cd441
[spmi]: https://github.com/eyesblue/z01r-linux/commit/7ab1f3a3cff6
