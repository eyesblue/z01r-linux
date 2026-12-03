# Kernel display, USB-C, charging and suspend

[繁體中文](KERNEL-DISPLAY-USB.zh-TW.md) · [Kernel patch inventory](KERNEL-PATCHSET.md) · [Kernel I/O and communications](KERNEL-IO.md)

## Display and power management

### From the first black screen to a usable first frame

1. **Initial 7.4 port.** The first boot of the 7.1-development MR !150 material on the 7.4 base returned Fastboot OKAY, but the screen stayed black and there was no usable kernel diagnostic. That run did not identify a panic. Comparison with the proven 7.1 image, and later changing only the board DTB on a matching 7.4 kernel/initramfs, established that the kernel could enter initramfs. Board rails, the DSI panel configuration and the existing storage/USB bring-up were carried forward from the specific Z01R baseline. [MR !150][mr150] · [Initial integration][initial]
2. **Persistent black screen after the kernel started.** DPU INTF1 was still scanning the bootloader's framebuffer when Linux switched the IOMMU mapping. The trace showed faults at the old framebuffer IOVA, DSI FIFO/HS underflow, a busy command/DMA path, and a roughly 4.2-second first panel initialization. The fix detects inherited DSI timing on Z01R, stops output before attaching the Linux IOMMU, and waits for the disabled frame boundary when inherited output is present. The board-specific test used a 20 ms wait for the 60 Hz panel. A later change confines pending CTL reset to the recognized handoff and leaves unaffected controllers alone. [Inherited DPU scanout][scanout] · [DPU reset scoping][ctl] · [Verified timing check][timing]
3. **Alternatives that did not fix it.** Delaying DSI video until panel preparation, latching the pixel clock configuration, and quiescing the DSI host alone did not cure the original issue. A userspace fb blank/unblank cycle could recover the display but concealed the first initialization failure. The unconditional reset was removed; the runtime Console service still recovers a genuinely blank display. A short bootloader-to-kernel black interval remained visible. The traced candidate reported first DCS initialization in 0.168 s, power/signal modes `0x9c`/`0x80`. The clean successor booted twice from RAM and once normally, with fb0 at about 1.28 s on the normal boot. [Earlier technical record](../PORTING.md) · [DPU source history][source]

### Suspend, interconnect and DSI lifecycle

| Issue | Correction and evidence |
| --- | --- |
| MDSS power and idle bandwidth votes | Stopping and resuming display exposed an interconnect dependency. An experiment keeping MDSS GDSC on was withdrawn. The retained SDM845 `mdp1-mem` idle vote is bounded to the relevant path; later fixes release the votes and unwind a failed resume's second stage. [Idle vote][icc] · [Vote unwind][unwind] |
| Link/PHY failure or register reads with the controller suspended | Limit register reads to a successful runtime-PM acquisition. Error exits balance the acquired reference or link state. A bridge power sequence should stop after PHY setup has failed, instead of continuing to issue panel traffic. Shutdown synchronizes pending DSI error work before the host powers down. [Runtime-PM reads][pm] · [Error work][shutdown] · [PHY failure][phy] |
| Backlight transfer failure and false vblank waits | Panel driver restores the saved DSI low-power flags after a failed transfer. The DPU bypasses a stale flush wait only while the encoder is already disabled, retaining timeout checks for real in-flight work. [Panel LPM][lpm] · [Disabled encoder flush][flush] |
| Pixel-PLL, OPP, CCF and RCG experimental series | A reviewed 10 nm bonded-clock change had a later revert; it could not be treated as accepted simply because a review tag existed. Board supply, PLL bias, clock parent and host lifetime were evaluated separately. With the failed clock transfer path, OPP votes may be shared by the host rather than owned by an individual transfer. A one-line rollback or rate-zero change could drop an existing vote. R31–R36 reached different build and native test stages; R35/R36 traced actual registered calls and reproduced the old failure against proposed fixes. The independent broad candidate was kept out of the published baseline. These tests do not replace first-frame or board resume tests. [Porting timeline](../PORTING.md) · [Public commit map][map] |

## USB 2.0 data, Type-C and role changes

### Bring-up, diagnostic counterexamples and final direction

- **Early gadget timeouts.** A USB-only QMP PHY auxiliary-clock bridge helped early probe but exposed a separate gadget handoff/rebind race. Known-good v28 restored normal PHY load order and correct gadget service ownership. Boot failures from early Gen1 TCPM experiments r18–r20 were initially interpreted as a new Type-C failure, but the test base also differed from the known-good v28/pairing. Re-establishing the correct boot/rootfs worked before the isolated Phase A candidate was assessed.
- **GEN1 PMI8998 roles.** The board uses the verified Gen1 path plus Z01R-specific QUSB2 pin/ADC setup. A flattening experiment confirmed Device/Sink and real USB host connectivity on selected cables, but role and supply policy are different responsibilities. The shipping work retains TCPC/TCPM and regulator ownership. General Try.SNK selection experiments were withdrawn. A sticky VBUS-detect error in an otherwise healthy Sink/Device state is diagnostic. True fault notifications and TCPM recovery are kept. [Z01R source][source] · [GEN1 diagnostic change][gen1]
- **DWC3 notifications and removal.** Role switching crosses worker context, suspend and callback lifetime. The selected deferred role path serializes notifications in a sleepable/freezable context. Role switch unregister blocks new callbacks before teardown. TCPM drains its discovery timer around worker destruction, because a callback that saw the old registered state could enqueue after an earlier cancel. Local adaptations preserve the reviewed order and current 7.4 cleanup. Broad prototype alternatives were evaluated separately. [DWC3 role change][dwc] · [Role switch unregister][role] · [TCPM timer cleanup][tcpm]
- **USB console disconnect.** A disconnected ACM request could still be owned by an in-flight completion or console. The two gadget patches preserve request ownership through unbind, stop new console I/O and retire pending requests before freeing resources. The userspace gadget separately limits rollback to the UDC it successfully claimed. This is distinct from the PID 1 ttyGS0 cleanup delay fixed in the device package. [Request ownership][request] · [Pending I/O][pending] · [ACM service history](BOOT-SERVICES.md#usb-acm-and-shutdown)

### VBUS, charging and protection

The 500 mA baseline, 1.5 A configuration with a low-load mouse, separate software fault image, gauge-loss shutdown and installed #48 role switch each have direct records. [OTG, battery and temperature acceptance](USB-POWER.md)

The VBUS provider once published a regulator before all fallible protection setup had succeeded. When probing deferred, cleanup and consumers could race with partly registered sysfs and outstanding references. The corrected sequence completes prerequisites, installs cleanup, requests IRQs without auto-enable, publishes the regulator only when ready, and quiesces workers/IRQs before release. The fault-injection matrix covered 20 points, with 19 failing before publication, plus fixed and generic regulator path checks. [Provider change][vbus]

ASP1690 protection preparation can fail. The board keeps Source inhibited on failure and does not permit work to touch half-initialized resources. Connector recovery is serialized; Sink monitoring remains active after an OTG fault. SMBX keeps DCIN and charger-state IRQs under the upstream-compatible binding, preserves the board current fallback, and synchronizes PM recovery without overriding independent thermal or user votes. Early battery/JEITA startup may wait briefly for a usable gauge band while charging remains blocked. The unused firmware BSOC IRQ is quiesced. Routine successful messages were reduced while error reporting and retries stayed visible. Callback-based stop/readback/resume was tested on the handset. Software fault injection did not test physical moisture, overcurrent, heat or every USB-PD charger. [VBUS and charging patch list](KERNEL-PATCHSET.md) · [Reviewed charger IRQ change][smbx]

### Peripheral and suspend test limits

The known USB 2.0 OTG baseline exercised attached input and storage. Later #35 tests separately confirmed powered Hub Host/Sink with RTL8153 and storage, direct OTG, and phone-powered Hub Host/Source. Tests used written and read-back temporary data, not only enumeration. An old card with a 16 MiB partition and a FAT header claiming about 29.7 GiB was a media/layout error and was replaced for write testing. The phone's USB-C port does not provide native DisplayPort/HDMI output. [Hardware scope](../HARDWARE.md)

An RTC-triggered s2idle test with the powered Hub recovered Wi-Fi, wired networking, mouse and storage. One USB keyboard had `-71`/`-32` enumeration or configuration errors and was already known to have faults; it was excluded from the pass claim. Bluetooth mouse resume did not automatically reconnect within one observation window; it worked later, with the exact trigger unobserved. Other tests covered an approximately 44-second RTC wake on earlier p61 builds. A passed timed wake does not establish universal Hub support, unrestricted Source power, or a long-term deep-idle result. [Hardware scope](../HARDWARE.md) · [USB and power test record](../PORTING.md)


## Experimental patches and cases excluded from the release

The early candidate survey recorded 413 entries. That was a search corpus containing duplicates, already-integrated changes, superseded revisions and patches for other hardware. A later 51-item tracked list had 20 changes integrated in that batch, 10 present in the base, one local fix retained, one superseded by the adopted v3, 11 reference-only, three with no matching change found, and five blocked. One separate DSI runtime-PM error-path fix brought the then-current Testing branch to 21 commits, while an earlier APK still carried 20. These counts are from that development stage. The shipping p61 recipe is the separately itemized 26-file series.

- **RCG read failure followed by an unsafe model state.** The experimental R31 provider stopped on an EIO before registering a new rate; its standalone cases and full build passed. In the coupled test, however, the CCF caller returned success to OPP even though the hardware model remained at the old high rate. OPP then lowered domain votes. This was a demonstrated cross-layer error propagation problem in the model. No electrical failure on this handset was established, and the provider fix was kept out as a standalone release change.
- **CCF runtime PM error lost before the checked get.** A registered QEMU clock test made the dynamic parent-rate calculation recurse into `clk_recalc()`. An unchecked speculative resume returned `-EIO`; the later checked get then returned `-EINVAL` from the latched runtime error. R36 moves the target provider's checked PM acquisition before calculation and balances it on calculation failure. With the same signed test module, ramdisk and fixture DTB, the older R33 kernel failed that case while R36 passed all 19 registered-clock cases. The fixture executed kernel OPP/CCF/regmap/genpd paths, with synthetic provider and register side effects. It did not execute physical DSI MMIO/DMA/IRQ, board power sequencing or real RPMh communication.
- **DWC3 `run_stop` override during Device → Host.** In an isolated MR !155 prototype test, legacy glue cleared an override in the pre-role callback while the previous UDC remained eligible to reconnect. A soft reconnect before `gadget_exit` could restore the override. One of 16 eligibility/PM combinations reproduced the policy mismatch in the controlled model. The normal USB failure was not proven to be caused by that path. The reviewed deferred-role v3 was validated independently, and the broad prototype did not replace the shipping path. Upstream debugfs ordering already releases endpoint entries with their parent alive. Moving the whole debugfs teardown earlier would discard that protection. [DWC3 historical fix](https://github.com/torvalds/linux/commit/2a042767814bd0edf2619f06fecd374e266ea068) · [Published integration sources][source]

[mr150]: https://gitlab.com/sdm845-mainline/linux/-/merge_requests/150
[source]: https://github.com/eyesblue/z01r-linux/tree/z01r-v0.1.0-test2
[map]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv
[initial]: https://github.com/eyesblue/z01r-linux/commit/c51d3972a644
[scanout]: https://github.com/eyesblue/z01r-linux/commit/ed7971c24ac3
[ctl]: https://github.com/eyesblue/z01r-linux/commit/a28d24b18013
[timing]: https://github.com/eyesblue/z01r-linux/commit/5b1b50968889
[icc]: https://github.com/eyesblue/z01r-linux/commit/36894906356e
[unwind]: https://github.com/eyesblue/z01r-linux/commit/a1d05515fee3
[pm]: https://github.com/eyesblue/z01r-linux/commit/e770fc3918a7
[shutdown]: https://github.com/eyesblue/z01r-linux/commit/5a89eeba2112
[phy]: https://github.com/eyesblue/z01r-linux/commit/520863dd0673
[lpm]: https://github.com/eyesblue/z01r-linux/commit/0eed0c6f1fd6
[flush]: https://github.com/eyesblue/z01r-linux/commit/5a736ac3e935
[gen1]: https://github.com/eyesblue/z01r-linux/commit/91edc09cd9b0
[dwc]: https://github.com/eyesblue/z01r-linux/commit/305b79fe942f
[role]: https://github.com/eyesblue/z01r-linux/commit/36412bcfd53d
[tcpm]: https://github.com/eyesblue/z01r-linux/commit/1b4a17851415
[request]: https://github.com/eyesblue/z01r-linux/commit/8107f2264d3c
[pending]: https://github.com/eyesblue/z01r-linux/commit/2294bde65d23
[vbus]: https://github.com/eyesblue/z01r-linux/commit/d6f65cd5f35c
[smbx]: https://git.kernel.org/pub/scm/linux/kernel/git/sre/linux-power-supply.git/commit/?id=275c40e43b0d3671d79fa143e664eb4fc0bed96f
