# Kernel commits in 7.4.0-r31 since 7.4.0-r4 · 核心提交清單

[Driver review](CONCURRENCY-AUDIT.md) · [驅動檢查紀錄](CONCURRENCY-AUDIT.zh-TW.md) · [Kernel patch inventory](KERNEL-PATCHSET.md)

Generated from git: the 320 commits `2cc415ecb034..554485241dde` of [`z01r/linux-7.4`](https://github.com/eyesblue/z01r-linux/tree/z01r/linux-7.4), oldest first in each group. Each commit message states the problem, how it can happen and whether it was ever seen on the phone. "(hardening)" marks a cheap safeguard for a case that is not known to occur.

由 git 產生：`z01r/linux-7.4` 分支上 `2cc415ecb034..554485241dde` 的 320 個提交，各組由舊到新。每個提交的說明都寫了問題、發生條件，以及是否在手機上出現過。標示 (hardening) 的是便宜的防呆，沒有已知的發生情況。

## USB Type-C and USB PD (28)

- [`a71e64bfea63`](https://github.com/eyesblue/z01r-linux/commit/a71e64bfea63) usb: typec: tcpm: do not drop pending events on Hard Reset
- [`ab71f4ba9ded`](https://github.com/eyesblue/z01r-linux/commit/ab71f4ba9ded) usb: typec: tcpm: keep a state change made while sending Accept
- [`83c793e0bf6f`](https://github.com/eyesblue/z01r-linux/commit/83c793e0bf6f) usb: typec: tcpm: reject requests once the port is unregistering
- [`e620474d0d2f`](https://github.com/eyesblue/z01r-linux/commit/e620474d0d2f) usb: typec: qcom: pdphy: do not re-enable reception from a late RX interrupt
- [`ecf9287b4a60`](https://github.com/eyesblue/z01r-linux/commit/ecf9287b4a60) usb: typec: qcom: pdphy: drop a message with an invalid size
- [`5fd3be552416`](https://github.com/eyesblue/z01r-linux/commit/5fd3be552416) usb: typec: tcpm: unregister power delivery after the port
- [`4b0dbbcf0a20`](https://github.com/eyesblue/z01r-linux/commit/4b0dbbcf0a20) usb: typec: qcom-pmic: keep PD reception off until TCPM asks for it
- [`c4cd5ce9c2b6`](https://github.com/eyesblue/z01r-linux/commit/c4cd5ce9c2b6) usb: typec: tcpm: do not activate AVS on an unregistered port
- [`00e583ed69ec`](https://github.com/eyesblue/z01r-linux/commit/00e583ed69ec) usb: typec: qcom-pmic: send a hard reset as a hard reset
- [`9f58e8bd9db3`](https://github.com/eyesblue/z01r-linux/commit/9f58e8bd9db3) usb: typec: qcom-pmic: report a sent hard reset to TCPM
- [`b37054099b69`](https://github.com/eyesblue/z01r-linux/commit/b37054099b69) usb: typec: qcom-pmic: drop a PD message shorter than its header says
- [`9daf388638eb`](https://github.com/eyesblue/z01r-linux/commit/9daf388638eb) usb: typec: qcom-pmic: restart the PD PHY after a hard reset
- [`49aea1a0cadf`](https://github.com/eyesblue/z01r-linux/commit/49aea1a0cadf) usb: typec: qcom-pmic: do not ignore a failed frame filter write
- [`5d63d7753967`](https://github.com/eyesblue/z01r-linux/commit/5d63d7753967) usb: typec: qcom-pmic: end a transmission that a hard reset stopped
- [`dddf983d644b`](https://github.com/eyesblue/z01r-linux/commit/dddf983d644b) usb: typec: tcpm: forget messages from before a hard reset
- [`719830aa1459`](https://github.com/eyesblue/z01r-linux/commit/719830aa1459) usb: typec: tcpm: forget pending requests on a hard reset and a detach
- [`22b8893dce26`](https://github.com/eyesblue/z01r-linux/commit/22b8893dce26) usb: typec: tcpm: report a role swap that did not happen
- [`b87c95e97c4f`](https://github.com/eyesblue/z01r-linux/commit/b87c95e97c4f) usb: typec: tcpm: do not skip the detach if CC still looks connected
- [`5f80f17949d0`](https://github.com/eyesblue/z01r-linux/commit/5f80f17949d0) usb: typec: tcpm: tell the TCPC about a hard reset as sink
- [`4663f83a6c0b`](https://github.com/eyesblue/z01r-linux/commit/4663f83a6c0b) usb: typec: qcom-pmic: gen1: stay attached during a hard reset
- [`f6ac74f1d4f3`](https://github.com/eyesblue/z01r-linux/commit/f6ac74f1d4f3) usb: typec: tcpm: start over when a power role swap breaks off
- [`b8ac81358618`](https://github.com/eyesblue/z01r-linux/commit/b8ac81358618) usb: typec: tcpm: notice a detach at the end of a power role swap
- [`8ab89e044e3d`](https://github.com/eyesblue/z01r-linux/commit/8ab89e044e3d) usb: typec: tcpm: tell the TCPC to keep its role in a power role swap
- [`5a3ca3039341`](https://github.com/eyesblue/z01r-linux/commit/5a3ca3039341) usb: typec: qcom-pmic: gen1: keep the role in a power role swap
- [`914fd9adb04a`](https://github.com/eyesblue/z01r-linux/commit/914fd9adb04a) usb: typec: tcpm: always wait for PS\_RDY with a timeout
- [`210402d45649`](https://github.com/eyesblue/z01r-linux/commit/210402d45649) usb: typec: tcpm: do not let a message replace a detach
- [`e483066dd316`](https://github.com/eyesblue/z01r-linux/commit/e483066dd316) usb: typec: tcpm: finish any AMS when the port starts as a source
- [`554485241dde`](https://github.com/eyesblue/z01r-linux/commit/554485241dde) usb: typec: tcpm: charge again after a power role swap that broke off

## USB controller and gadget (25)

- [`44ca7e11f7ff`](https://github.com/eyesblue/z01r-linux/commit/44ca7e11f7ff) usb: dwc3: gadget: exclude error recovery from removal, suspend and pullup
- [`a15d1d450122`](https://github.com/eyesblue/z01r-linux/commit/a15d1d450122) usb: dwc3: remove debugfs before tearing down the current mode
- [`b20e5ceeed7e`](https://github.com/eyesblue/z01r-linux/commit/b20e5ceeed7e) usb: dwc3: qcom-legacy: do not lose or override an early role request
- [`d41a1b44f0d7`](https://github.com/eyesblue/z01r-linux/commit/d41a1b44f0d7) usb: dwc3: gadget: reset the error state on gadget init
- [`18b503020c49`](https://github.com/eyesblue/z01r-linux/commit/18b503020c49) usb: dwc3: qcom-legacy: only touch a fully probed core
- [`1a3d165b32e1`](https://github.com/eyesblue/z01r-linux/commit/1a3d165b32e1) usb: dwc3: gadget: lock the DCTL update in run/stop
- [`9debb6f12ca9`](https://github.com/eyesblue/z01r-linux/commit/9debb6f12ca9) usb: dwc3: gadget: arm the SETUP completion under the lock
- [`a60fd579674e`](https://github.com/eyesblue/z01r-linux/commit/a60fd579674e) usb: dwc3: gadget: hold a PM reference during error recovery
- [`bc3a10d07e34`](https://github.com/eyesblue/z01r-linux/commit/bc3a10d07e34) usb: dwc3: qcom-legacy: wait for wakeup handlers before a role change
- [`c341b600cd56`](https://github.com/eyesblue/z01r-linux/commit/c341b600cd56) usb: gadget: f\_ncm: drop the pending NTB on disconnect
- [`69b6c109b433`](https://github.com/eyesblue/z01r-linux/commit/69b6c109b433) usb: gadget: u\_ether: read the link properties under dev->lock
- [`fc49370ce93d`](https://github.com/eyesblue/z01r-linux/commit/fc49370ce93d) usb: gadget: u\_serial: take port\_usb under port\_lock before waking
- [`9a2e77ebc592`](https://github.com/eyesblue/z01r-linux/commit/9a2e77ebc592) Z01R: explain the reasons behind the concurrency fixes
- [`f8a681adbc71`](https://github.com/eyesblue/z01r-linux/commit/f8a681adbc71) Z01R: document the reasons behind the local changes
- [`f606e3d6a088`](https://github.com/eyesblue/z01r-linux/commit/f606e3d6a088) usb: dwc3: fix the order of the debugfs removal
- [`21606ad49687`](https://github.com/eyesblue/z01r-linux/commit/21606ad49687) usb: dwc3: qcom-legacy: disable runtime PM before releasing the clocks
- [`a2a5706bdaa0`](https://github.com/eyesblue/z01r-linux/commit/a2a5706bdaa0) usb: gadget: f\_ncm: set netdev before the port gets connected
- [`8c4d475c197a`](https://github.com/eyesblue/z01r-linux/commit/8c4d475c197a) usb: gadget: u\_ether: do not use the port after dropping the lock
- [`b0ff1b5cc151`](https://github.com/eyesblue/z01r-linux/commit/b0ff1b5cc151) usb: gadget: u\_serial: fix races between a disconnect and the tty
- [`b07d27df073a`](https://github.com/eyesblue/z01r-linux/commit/b07d27df073a) usb: gadget: f\_ncm: drop datagrams larger than the NTB — Jaegyun Lee (upstream)
- [`dba1c0254bf4`](https://github.com/eyesblue/z01r-linux/commit/dba1c0254bf4) usb: gadget: f\_ncm: check pending NTB tailroom before appending — Jaegyun Lee (upstream)
- [`2f881c0b4f99`](https://github.com/eyesblue/z01r-linux/commit/2f881c0b4f99) usb: dwc3: gadget: clear the gadget pointer on exit
- [`30a7cc6c5066`](https://github.com/eyesblue/z01r-linux/commit/30a7cc6c5066) usb: gadget: u\_serial: do not push input twice after a resume
- [`f9f32c07a36a`](https://github.com/eyesblue/z01r-linux/commit/f9f32c07a36a) usb: gadget: u\_ether: stop the queue when there is no request left
- [`f38e8345d084`](https://github.com/eyesblue/z01r-linux/commit/f38e8345d084) usb: gadget: f\_ncm: reject an NDP that does not fit into its block

## Charging, battery, regulators and PMIC (22)

- [`07360ab1cb14`](https://github.com/eyesblue/z01r-linux/commit/07360ab1cb14) iio: adc: qcom-spmi-adc5: check EOC after the completion too
- [`023903187f7f`](https://github.com/eyesblue/z01r-linux/commit/023903187f7f) power: supply: pmi8998\_fg: fix the sign in the current-based status
- [`4e9599c55fd7`](https://github.com/eyesblue/z01r-linux/commit/4e9599c55fd7) regulator: qcom-labibb: Do not re-enable a rail the consumer turned off
- [`de580b881d16`](https://github.com/eyesblue/z01r-linux/commit/de580b881d16) spmi: pmic-arb: update the apid range under the domain mutex
- [`3eb9d4340165`](https://github.com/eyesblue/z01r-linux/commit/3eb9d4340165) power: supply: qcom\_smbx: z01r: lower the float voltage of an aged battery
- [`5d49c07b8d12`](https://github.com/eyesblue/z01r-linux/commit/5d49c07b8d12) power: supply: pmi8998\_fg: report 0 % and 100 %
- [`be69ea68732a`](https://github.com/eyesblue/z01r-linux/commit/be69ea68732a) power: supply: pmi8998\_fg: add a read-only view of the SRAM
- [`671809bdc4cf`](https://github.com/eyesblue/z01r-linux/commit/671809bdc4cf) power: supply: qcom\_smbx: keep the uevent while detection runs
- [`0265aae72a91`](https://github.com/eyesblue/z01r-linux/commit/0265aae72a91) power: supply: z01r: only send charger events on a change
- [`345b3d679d29`](https://github.com/eyesblue/z01r-linux/commit/345b3d679d29) regulator: qcom\_usb\_vbus: say that OTG stays off after a fault
- [`b7c499cc3164`](https://github.com/eyesblue/z01r-linux/commit/b7c499cc3164) power: supply: qcom\_smbx: look for a late charger detection result
- [`11b506619426`](https://github.com/eyesblue/z01r-linux/commit/11b506619426) power: supply: pmi8998\_fg: read the first status through the event work
- [`cc0a5fcc07d6`](https://github.com/eyesblue/z01r-linux/commit/cc0a5fcc07d6) regulator: qcom-labibb: disable the short circuit interrupt only once
- [`fdcc653a5d28`](https://github.com/eyesblue/z01r-linux/commit/fdcc653a5d28) spmi: pmic-arb: clear an unmapped interrupt before printing
- [`19f7496e9b15`](https://github.com/eyesblue/z01r-linux/commit/19f7496e9b15) regulator: qcom\_usb\_vbus: do not latch the guard on one failed read
- [`f018610a7cf9`](https://github.com/eyesblue/z01r-linux/commit/f018610a7cf9) regulator: qcom\_usb\_vbus: retry a failed ASP1690 access at probe
- [`ee89680ea2a5`](https://github.com/eyesblue/z01r-linux/commit/ee89680ea2a5) regulator: qcom-labibb: count short circuit read errors per event
- [`e8abfdfca425`](https://github.com/eyesblue/z01r-linux/commit/e8abfdfca425) regulator: qcom-labibb: watch a rail again after giving up on a short
- [`2c457bc2cc25`](https://github.com/eyesblue/z01r-linux/commit/2c457bc2cc25) power: supply: pmi8998\_fg: drop a leftover SRAM request at probe
- [`74c121739cf3`](https://github.com/eyesblue/z01r-linux/commit/74c121739cf3) power: supply: qcom\_smbx: keep the uevent when the USB input ADC fails
- [`6a137b7117b5`](https://github.com/eyesblue/z01r-linux/commit/6a137b7117b5) iio: adc: qcom-spmi-adc5: stop a conversion that timed out (hardening)
- [`ae75561fbe87`](https://github.com/eyesblue/z01r-linux/commit/ae75561fbe87) spmi: pmic-arb: repeat a failed interrupt ack or mask once (hardening)

## Audio, SlimBus and APR (53)

- [`e9cf9d262dfb`](https://github.com/eyesblue/z01r-linux/commit/e9cf9d262dfb) ASoC: wcd934x: drop the duplicated capture MCLK routes
- [`7f22ec277590`](https://github.com/eyesblue/z01r-linux/commit/7f22ec277590) ASoC: tfa98xx: reject unsupported chip revisions
- [`cf8e0418a293`](https://github.com/eyesblue/z01r-linux/commit/cf8e0418a293) ASoC: tfa98xx: reset the start counter under its lock
- [`fe89127feb60`](https://github.com/eyesblue/z01r-linux/commit/fe89127feb60) slimbus: ngd: fix transfers racing with DMA teardown and timeouts
- [`87b48338bf99`](https://github.com/eyesblue/z01r-linux/commit/87b48338bf99) slimbus: stream: free the ports of a half prepared stream
- [`0f6a7efe3f92`](https://github.com/eyesblue/z01r-linux/commit/0f6a7efe3f92) soc: qcom: apr: wait for running callbacks on service removal
- [`470293d3852a`](https://github.com/eyesblue/z01r-linux/commit/470293d3852a) mfd: wcd934x: keep the IRQ off while the bus sleeps
- [`9f4849001361`](https://github.com/eyesblue/z01r-linux/commit/9f4849001361) ASoC: wcd-mbhc: fix the start and teardown races
- [`bdb1642e0364`](https://github.com/eyesblue/z01r-linux/commit/bdb1642e0364) ASoC: wcd934x: fix channel list races and card rebind
- [`5bee042b115c`](https://github.com/eyesblue/z01r-linux/commit/5bee042b115c) ASoC: qdsp6: q6adm: fix copp lifetime against responses
- [`b404c87081c5`](https://github.com/eyesblue/z01r-linux/commit/b404c87081c5) ASoC: qdsp6: q6asm: fix audio client sharing and late replies
- [`728713f470be`](https://github.com/eyesblue/z01r-linux/commit/728713f470be) ASoC: qdsp6: q6routing: use one port id while opening a stream
- [`df832e93584f`](https://github.com/eyesblue/z01r-linux/commit/df832e93584f) ASoC: qdsp6: q6core: protect the global instance on removal
- [`22a037c21471`](https://github.com/eyesblue/z01r-linux/commit/22a037c21471) slimbus: qcom-ngd-ctrl: stop the RX callback before freeing its buffers
- [`6091948f3c85`](https://github.com/eyesblue/z01r-linux/commit/6091948f3c85) ASoC: wcd-mbhc: turn the button current source on after recording
- [`7d5d3baa543f`](https://github.com/eyesblue/z01r-linux/commit/7d5d3baa543f) ASoC: wcd934x: tie the clock to the device that owns its memory
- [`0594cb7da0fd`](https://github.com/eyesblue/z01r-linux/commit/0594cb7da0fd) ASoC: codecs: tfa98xx: reset the sync count after init\_work has ended
- [`17ce7b03d1d1`](https://github.com/eyesblue/z01r-linux/commit/17ce7b03d1d1) slimbus: do not lose or repeat the up notification of a device
- [`4c6935d0ebd9`](https://github.com/eyesblue/z01r-linux/commit/4c6935d0ebd9) slimbus: qcom-ngd: do not rely on the state to bring the bus up
- [`bb36a5dce1b9`](https://github.com/eyesblue/z01r-linux/commit/bb36a5dce1b9) soc: qcom: apr: take received buffers off the list with the lock held
- [`fe80b86f0daa`](https://github.com/eyesblue/z01r-linux/commit/fe80b86f0daa) ASoC: qdsp6: q6core: a legacy service version is not an API version
- [`8280c679cb4e`](https://github.com/eyesblue/z01r-linux/commit/8280c679cb4e) ASoC: tfa98xx: check the container lengths before running the CRC
- [`29f576dfe5c5`](https://github.com/eyesblue/z01r-linux/commit/29f576dfe5c5) ASoC: tfa98xx: validate the offsets and lengths stored in the container
- [`f23972e265ca`](https://github.com/eyesblue/z01r-linux/commit/f23972e265ca) ASoC: tfa98xx: keep the controls off amplifiers that failed to probe
- [`8b14d1a08f7d`](https://github.com/eyesblue/z01r-linux/commit/8b14d1a08f7d) ASoC: tfa98xx: keep an amplifier off when configuring it failed
- [`492e5657a2e9`](https://github.com/eyesblue/z01r-linux/commit/492e5657a2e9) ASoC: tfa98xx: do not program an MTP row from a failed read
- [`b1d4bfe216d2`](https://github.com/eyesblue/z01r-linux/commit/b1d4bfe216d2) ASoC: tfa98xx: report calibration reads and writes that did not happen
- [`b0b41d50e60d`](https://github.com/eyesblue/z01r-linux/commit/b0b41d50e60d) ASoC: tfa98xx: forget the start count when Stop stops all amplifiers
- [`591eafe88171`](https://github.com/eyesblue/z01r-linux/commit/591eafe88171) ASoC: tfa98xx: give every start its full number of retries
- [`cce1cd6eaf0b`](https://github.com/eyesblue/z01r-linux/commit/cce1cd6eaf0b) ASoC: tfa98xx: do not let a signal shorten the power up and down waits
- [`bbcaef3af0c4`](https://github.com/eyesblue/z01r-linux/commit/bbcaef3af0c4) ASoC: tfa98xx: leave low power mode settings as found when MTP fails
- [`2ff288d9c8d9`](https://github.com/eyesblue/z01r-linux/commit/2ff288d9c8d9) ASoC: qdsp6: q6voice-dai: give the voice PCM a buffer
- [`964aa9b68362`](https://github.com/eyesblue/z01r-linux/commit/964aa9b68362) ASoC: qdsp6: q6afe-dai: limit the SLIMbus channel map to the array size
- [`ea0aee8423a3`](https://github.com/eyesblue/z01r-linux/commit/ea0aee8423a3) ASoC: qdsp6: check response sizes and indexes sent by the ADSP
- [`650b7e7cdea2`](https://github.com/eyesblue/z01r-linux/commit/650b7e7cdea2) ASoC: qdsp6: q6afe-dai: clear the started flag once the port is stopped
- [`480e0a811863`](https://github.com/eyesblue/z01r-linux/commit/480e0a811863) ASoC: qdsp6: q6afe-dai: stop the AFE port when starting it fails
- [`411bf104a61d`](https://github.com/eyesblue/z01r-linux/commit/411bf104a61d) ASoC: qdsp6: q6asm-dai: close the DSP stream when opening it times out
- [`1dbce4a544da`](https://github.com/eyesblue/z01r-linux/commit/1dbce4a544da) ASoC: tfa98xx: finish the calibration sequence while MTP is write protected
- [`b4914dbf1376`](https://github.com/eyesblue/z01r-linux/commit/b4914dbf1376) ASoC: tfa98xx: match the error value tfa\_reg\_write() returns
- [`eb6435b929da`](https://github.com/eyesblue/z01r-linux/commit/eb6435b929da) ASoC: qdsp6: q6routing: Fix memory leak on probe failure — Tang Bin (upstream)
- [`c5b0c924e813`](https://github.com/eyesblue/z01r-linux/commit/c5b0c924e813) ASoC: qdsp6: q6routing: keep routing\_data until the component is gone
- [`7f70f6c02f0b`](https://github.com/eyesblue/z01r-linux/commit/7f70f6c02f0b) ASoC: qdsp6: q6routing: fail the stream open when the matrix map fails
- [`a3a9c1ce278c`](https://github.com/eyesblue/z01r-linux/commit/a3a9c1ce278c) slimbus: qcom-ngd: fail the runtime resume which got no DMA
- [`51b2604b8c15`](https://github.com/eyesblue/z01r-linux/commit/51b2604b8c15) ASoC: codecs: wcd9335: drop the interface device reference once
- [`68e0b9311d9a`](https://github.com/eyesblue/z01r-linux/commit/68e0b9311d9a) slimbus: core: retry the probe when the driver cannot bring the device up
- [`f0d566a7dcef`](https://github.com/eyesblue/z01r-linux/commit/f0d566a7dcef) slimbus: qcom-ngd: bring the bus up when QMI appears too late (hardening)
- [`7029c2e1655e`](https://github.com/eyesblue/z01r-linux/commit/7029c2e1655e) slimbus: check the length of a received reply (hardening)
- [`418b0eb7c6ef`](https://github.com/eyesblue/z01r-linux/commit/418b0eb7c6ef) slimbus: stream: fail the prepare when a port cannot be connected
- [`eee5c5bc10d4`](https://github.com/eyesblue/z01r-linux/commit/eee5c5bc10d4) soc: qcom: apr: accept packets which are only a header (hardening)
- [`d4ceee6be4f5`](https://github.com/eyesblue/z01r-linux/commit/d4ceee6be4f5) ASoC: wcd-mbhc: drop MIC BIAS2 if the plug type work never ran (hardening)
- [`6e331063bdc3`](https://github.com/eyesblue/z01r-linux/commit/6e331063bdc3) ASoC: wcd-mbhc: do not take a failed ADC measurement for a voltage
- [`91be31bca646`](https://github.com/eyesblue/z01r-linux/commit/91be31bca646) ASoC: wcd934x: fix the overflow in the mono/stereo plug detection
- [`09f806940913`](https://github.com/eyesblue/z01r-linux/commit/09f806940913) ASoC: wcd934x: do not set up ports without an interface device address (hardening)

## Video codec (Venus) and media (29)

- [`112be246f374`](https://github.com/eyesblue/z01r-linux/commit/112be246f374) media: venus: keep the recovery IRQ disable count balanced
- [`4d01fccdb7c1`](https://github.com/eyesblue/z01r-linux/commit/4d01fccdb7c1) media: venus: venc: query buffer requirements before dropping power
- [`f2c461766b3c`](https://github.com/eyesblue/z01r-linux/commit/f2c461766b3c) media: venus: vdec: do not wait for the firmware under inst->lock
- [`f77fd4553a5c`](https://github.com/eyesblue/z01r-linux/commit/f77fd4553a5c) media: venus: venc: enter DRAIN before sending the EOS buffer
- [`2b3f31cc1326`](https://github.com/eyesblue/z01r-linux/commit/2b3f31cc1326) media: venus: serialise get\_property and blocking flush
- [`2e698f532599`](https://github.com/eyesblue/z01r-linux/commit/2e698f532599) media: venus: close two small races at close and DPB queueing
- [`b6b0e38bfa20`](https://github.com/eyesblue/z01r-linux/commit/b6b0e38bfa20) media: v4l2-mem2mem: cancel the job work before freeing the device
- [`ba08751d99a8`](https://github.com/eyesblue/z01r-linux/commit/ba08751d99a8) media: venus: fix races with runtime PM, close and probe
- [`8e272af73d7b`](https://github.com/eyesblue/z01r-linux/commit/8e272af73d7b) media: venus: disable recovery work before HFI teardown — Myeonghun Pak (upstream)
- [`4c90cee07c09`](https://github.com/eyesblue/z01r-linux/commit/4c90cee07c09) media: venus: hfi: disable IRQ before freeing HFI device — Myeonghun Pak (upstream)
- [`918829fcb718`](https://github.com/eyesblue/z01r-linux/commit/918829fcb718) media: venus: venc: avoid modulo by zero when computing B-frames — Shirong Zhao (upstream)
- [`37ce521a9c20`](https://github.com/eyesblue/z01r-linux/commit/37ce521a9c20) media: venus: do not send decoder CAPTURE buffers before the queue is started
- [`97f6da161b80`](https://github.com/eyesblue/z01r-linux/commit/97f6da161b80) media: venus: do not walk the live ready list when sending CAPTURE buffers
- [`77ccfe9d6c07`](https://github.com/eyesblue/z01r-linux/commit/77ccfe9d6c07) media: venus: vdec: do not overwrite a newer state when the drain ends
- [`6b73ef3ad812`](https://github.com/eyesblue/z01r-linux/commit/6b73ef3ad812) media: venus: vdec: free returned DPB buffers before allocating new ones
- [`e8abaa6ca002`](https://github.com/eyesblue/z01r-linux/commit/e8abaa6ca002) media: venus: vdec: resume when CAPTURE is restarted with the same buffers
- [`dd7e38021be3`](https://github.com/eyesblue/z01r-linux/commit/dd7e38021be3) media: venus: venc: let the encoder start again after one queue was stopped
- [`a79dc11f77d1`](https://github.com/eyesblue/z01r-linux/commit/a79dc11f77d1) media: venus: end the session when SESSION\_START fails
- [`cfc6a681ef27`](https://github.com/eyesblue/z01r-linux/commit/cfc6a681ef27) media: venus: end a session without initialised buffers on close
- [`893c5b3c66a9`](https://github.com/eyesblue/z01r-linux/commit/893c5b3c66a9) media: venus: do not end a streaming session when buf\_count touches zero
- [`ff53c03bbcaa`](https://github.com/eyesblue/z01r-linux/commit/ff53c03bbcaa) media: venus: venc: refuse a new frame size while the session has buffers
- [`301aacc97dd3`](https://github.com/eyesblue/z01r-linux/commit/301aacc97dd3) media: venus: vdec: only reuse CAPTURE buffers after a mid-stream change
- [`69989b33847e`](https://github.com/eyesblue/z01r-linux/commit/69989b33847e) media: venus: hfi: keep the SFR string inside its buffer
- [`5d038c8c3c47`](https://github.com/eyesblue/z01r-linux/commit/5d038c8c3c47) media: venus: core: do not use a codec device which has not probed
- [`1bd07c261b56`](https://github.com/eyesblue/z01r-linux/commit/1bd07c261b56) media: venus: hfi: act on the firmware watchdog interrupt
- [`54c06e923122`](https://github.com/eyesblue/z01r-linux/commit/54c06e923122) media: venus: fail the sessions after an interrupt storm
- [`f13aa604afc4`](https://github.com/eyesblue/z01r-linux/commit/f13aa604afc4) media: venus: refuse new sessions while the core is removed
- [`081e0e283c6a`](https://github.com/eyesblue/z01r-linux/commit/081e0e283c6a) media: venus: hfi: do not ring the doorbell of a suspended core
- [`329a184b5bd1`](https://github.com/eyesblue/z01r-linux/commit/329a184b5bd1) media: venus: hfi: order the write index before reading rx\_req

## Display and GPU (42)

- [`f551ce8f64a9`](https://github.com/eyesblue/z01r-linux/commit/f551ce8f64a9) drm/panel: auo-h618dax01: Do not fail disable on a DSI error
- [`ce1202d48ce1`](https://github.com/eyesblue/z01r-linux/commit/ce1202d48ce1) drm/msm/dsi: Do not clear pending interrupts when changing a mask
- [`1c72220a50ae`](https://github.com/eyesblue/z01r-linux/commit/1c72220a50ae) backlight: qcom-wled: Fix races between the IRQ handlers and turning off
- [`f70982f19eb7`](https://github.com/eyesblue/z01r-linux/commit/f70982f19eb7) drm/msm/dpu: Count the pending frame before the kickoff
- [`b6ad67bbb31e`](https://github.com/eyesblue/z01r-linux/commit/b6ad67bbb31e) drm/msm/adreno: do not run jobs while the GPU is suspended
- [`d1a0e5a89314`](https://github.com/eyesblue/z01r-linux/commit/d1a0e5a89314) drm/msm/adreno: do not read the timestamp of an unpowered GPU
- [`b2e456801a80`](https://github.com/eyesblue/z01r-linux/commit/b2e456801a80) drm/msm/dsi: mask the interrupts in the DSI before disabling the IRQ
- [`4cfb2bae142f`](https://github.com/eyesblue/z01r-linux/commit/4cfb2bae142f) drm/msm/dsi: power the PHY while taking a snapshot of it
- [`0e37b3f1082b`](https://github.com/eyesblue/z01r-linux/commit/0e37b3f1082b) drm/msm/dpu: wait for the vblank work before detaching the encoder
- [`066e3bef8392`](https://github.com/eyesblue/z01r-linux/commit/066e3bef8392) backlight: qcom-wled: set up the OVP interrupt first
- [`052ae4296c35`](https://github.com/eyesblue/z01r-linux/commit/052ae4296c35) drm/msm: fix races around GPU recovery
- [`60dd3e674299`](https://github.com/eyesblue/z01r-linux/commit/60dd3e674299) Revert "backlight: qcom-wled: set up the OVP interrupt first"
- [`66aa3ee88be2`](https://github.com/eyesblue/z01r-linux/commit/66aa3ee88be2) Revert "backlight: qcom-wled: Fix races between the IRQ handlers and turning off"
- [`6a0fc02451d6`](https://github.com/eyesblue/z01r-linux/commit/6a0fc02451d6) backlight: qcom-wled: Cancel delayed work on probe failure — Lee Jones (upstream)
- [`17e29f0d79bf`](https://github.com/eyesblue/z01r-linux/commit/17e29f0d79bf) backlight: qcom-wled: Manage teardown via devres and remove wled\_remove() — Lee Jones (upstream)
- [`4213f9591db0`](https://github.com/eyesblue/z01r-linux/commit/4213f9591db0) backlight: qcom-wled: Check for auto-detection callback in wled\_ovp\_irq\_handler() — Lee Jones (upstream)
- [`759a99952348`](https://github.com/eyesblue/z01r-linux/commit/759a99952348) backlight: qcom-wled: Avoid AB-BA deadlock in wled\_module\_enable() — Lee Jones (upstream)
- [`0fb52c4c0333`](https://github.com/eyesblue/z01r-linux/commit/0fb52c4c0333) backlight: qcom-wled: do not light up again after a turn-off
- [`cd440c8e4023`](https://github.com/eyesblue/z01r-linux/commit/cd440c8e4023) drm/msm: do not touch a GPU that cannot be powered up in recovery
- [`9ec9fdc1d3ca`](https://github.com/eyesblue/z01r-linux/commit/9ec9fdc1d3ca) drm/msm/submit: make fence\_id u32 and split idr error handling
- [`2841dbd9b33f`](https://github.com/eyesblue/z01r-linux/commit/2841dbd9b33f) drm/msm: validate a VM\_BIND VM before arming the submit
- [`5d351242e7a3`](https://github.com/eyesblue/z01r-linux/commit/5d351242e7a3) drm/msm: limit the number of cmds in a submit
- [`f9705afdc04c`](https://github.com/eyesblue/z01r-linux/commit/f9705afdc04c) drm/msm: keep the VM\_BIND prealloc in\_flight count balanced
- [`56434dd1b29b`](https://github.com/eyesblue/z01r-linux/commit/56434dd1b29b) drm/msm: Wait for VM\_BIND jobs in msm\_gem\_vm\_close()
- [`d84fd609571f`](https://github.com/eyesblue/z01r-linux/commit/d84fd609571f) drm/msm: Put the VM\_BIND queue last when freeing a VM\_BIND job
- [`6d4d6bf7caf2`](https://github.com/eyesblue/z01r-linux/commit/6d4d6bf7caf2) drm/msm: release the pins and ops of a VM\_BIND job which never ran
- [`1effa009ddf0`](https://github.com/eyesblue/z01r-linux/commit/1effa009ddf0) drm/msm: Destroy the VM\_BIND entities before their scheduler
- [`9ded0994c4e2`](https://github.com/eyesblue/z01r-linux/commit/9ded0994c4e2) drm/msm: Hold the VM\_BIND queue until the end of the ioctl
- [`60df8357567e`](https://github.com/eyesblue/z01r-linux/commit/60df8357567e) drm/msm: do not signal unqueued jobs when recovery has no power
- [`9229f0b0e1e9`](https://github.com/eyesblue/z01r-linux/commit/9229f0b0e1e9) drm/msm: handle a failed power-up after the GPU reset
- [`b4b9d2fa24ad`](https://github.com/eyesblue/z01r-linux/commit/b4b9d2fa24ad) drm/msm: do not write to a GPU which failed to power up for a submit
- [`4d2622032e6f`](https://github.com/eyesblue/z01r-linux/commit/4d2622032e6f) drm/msm: stop the hangcheck and deadline timers on GPU teardown
- [`9a524d910081`](https://github.com/eyesblue/z01r-linux/commit/9a524d910081) drm/msm: do not take disabled runtime PM for an active GPU
- [`9948b4746384`](https://github.com/eyesblue/z01r-linux/commit/9948b4746384) drm/msm: check for power under the lock which system suspend takes
- [`384fec3e0c6d`](https://github.com/eyesblue/z01r-linux/commit/384fec3e0c6d) drm/msm: compare deadline fences as serial numbers
- [`5e85332baef6`](https://github.com/eyesblue/z01r-linux/commit/5e85332baef6) drm/msm: do not leave the SQE halted after a debugfs state dump
- [`5f00ff7f764a`](https://github.com/eyesblue/z01r-linux/commit/5f00ff7f764a) drm/msm/a6xx: keep the completion interrupt on after a hang interrupt
- [`961264f2e1e7`](https://github.com/eyesblue/z01r-linux/commit/961264f2e1e7) drm/msm/a6xx: only read registers of a powered GPU on an SMMU fault
- [`7f3d115abf4c`](https://github.com/eyesblue/z01r-linux/commit/7f3d115abf4c) drm/fb-helper: keep blanked outputs off across restores
- [`c00c92d2ee8e`](https://github.com/eyesblue/z01r-linux/commit/c00c92d2ee8e) drm/fb-helper: keep blanked outputs off across pans
- [`81c95ee1b510`](https://github.com/eyesblue/z01r-linux/commit/81c95ee1b510) drm/msm/snapshot: Do not keep an error pointer as the atomic state — Anton Protopopov (upstream)
- [`9b6a0bbb9617`](https://github.com/eyesblue/z01r-linux/commit/9b6a0bbb9617) drm/msm/snapshot: do not use a dump worker that was not created

## Wi-Fi and IPA (24)

- [`60635056fe0c`](https://github.com/eyesblue/z01r-linux/commit/60635056fe0c) wifi: ath10k: snoc: wait for the QMI event work before unregistering
- [`34a242fb85dd`](https://github.com/eyesblue/z01r-linux/commit/34a242fb85dd) wifi: ath10k: snoc: track whether the CE interrupts are enabled
- [`894755ab5baf`](https://github.com/eyesblue/z01r-linux/commit/894755ab5baf) wifi: ath10k: reset pending\_recovery when the device starts
- [`1604dbcc43c1`](https://github.com/eyesblue/z01r-linux/commit/1604dbcc43c1) wifi: ath10k: keep commands failing fast after a restart races with start
- [`68c7227172bd`](https://github.com/eyesblue/z01r-linux/commit/68c7227172bd) wifi: ath10k: let a wedged device be started again
- [`b93b2c834c0e`](https://github.com/eyesblue/z01r-linux/commit/b93b2c834c0e) net: ipa: do not stop the modem netdev without the RTNL
- [`05e405a520f4`](https://github.com/eyesblue/z01r-linux/commit/05e405a520f4) net: ipa: v3.5.1: document why the command ring must not be larger
- [`7fcc8f282976`](https://github.com/eyesblue/z01r-linux/commit/7fcc8f282976) wifi: ath10k: recover when start() finds the device running
- [`50b192632d49`](https://github.com/eyesblue/z01r-linux/commit/50b192632d49) wifi: ath10k: fix thermal cleanup and reads across a restart
- [`21f687773aa1`](https://github.com/eyesblue/z01r-linux/commit/21f687773aa1) wifi: ath10k: stop asking firmware that never reports a temperature
- [`6e7deac4cf6a`](https://github.com/eyesblue/z01r-linux/commit/6e7deac4cf6a) wifi: ath10k: close races around a recovery
- [`7ca672dacb99`](https://github.com/eyesblue/z01r-linux/commit/7ca672dacb99) wifi: ath10k: unregister hwmon together with the device
- [`6ea83604b9bc`](https://github.com/eyesblue/z01r-linux/commit/6ea83604b9bc) wifi: ath10k: probe again if the firmware crashed while probing
- [`03abadfe0efe`](https://github.com/eyesblue/z01r-linux/commit/03abadfe0efe) net: ipa: gsi: protect the interrupt enable bitmaps with a lock
- [`bb38e866a136`](https://github.com/eyesblue/z01r-linux/commit/bb38e866a136) net: ipa: stop the modem from interfering with the removal
- [`e75365f80075`](https://github.com/eyesblue/z01r-linux/commit/e75365f80075) wifi: ath10k: wake all queues when starting a stopped device
- [`fbe117c3588c`](https://github.com/eyesblue/z01r-linux/commit/fbe117c3588c) wifi: ath10k: do not wake the tx queues while flushing after a crash
- [`10109f45a0f5`](https://github.com/eyesblue/z01r-linux/commit/10109f45a0f5) wifi: ath10k: do not drop another frame when a mgmt tx command is not built
- [`2b09b9bafda5`](https://github.com/eyesblue/z01r-linux/commit/2b09b9bafda5) wifi: ath10k: extend a protected mgmt frame before mapping it
- [`c3329116d2f4`](https://github.com/eyesblue/z01r-linux/commit/c3329116d2f4) wifi: ath10k: recover a crash that arrived during the previous recovery
- [`0efbba51841c`](https://github.com/eyesblue/z01r-linux/commit/0efbba51841c) wifi: ath10k: forget a key even if removing it fails
- [`7313ffeb24cc`](https://github.com/eyesblue/z01r-linux/commit/7313ffeb24cc) wifi: ath10k: take data\_lock around the two unlocked peer lookups
- [`d8d3ff65464d`](https://github.com/eyesblue/z01r-linux/commit/d8d3ff65464d) wifi: ath10k: clear peer\_delete\_done before deleting a peer
- [`7e3c88773a25`](https://github.com/eyesblue/z01r-linux/commit/7e3c88773a25) wifi: ath10k: do not free the service ready skb twice

## Bluetooth (15)

- [`098885df47ea`](https://github.com/eyesblue/z01r-linux/commit/098885df47ea) Bluetooth: hci\_qca: fix skb leaks on the memdump error paths
- [`e4655ccc00ea`](https://github.com/eyesblue/z01r-linux/commit/e4655ccc00ea) Bluetooth: hci\_qca: stop the memdump timer before freeing its memory
- [`019b71b20e78`](https://github.com/eyesblue/z01r-linux/commit/019b71b20e78) Bluetooth: hci\_qca: leave nothing behind when powering off
- [`4b93608f61c1`](https://github.com/eyesblue/z01r-linux/commit/4b93608f61c1) Bluetooth: do not turn a device on again that was turned off meanwhile
- [`97b372669f08`](https://github.com/eyesblue/z01r-linux/commit/97b372669f08) Bluetooth: hci\_qca: fix races of power-off, suspend and the memory dump
- [`a9cbb379d89f`](https://github.com/eyesblue/z01r-linux/commit/a9cbb379d89f) Bluetooth: hci\_qca: Reset the in-band sleep state on power off — Birk Skyum (upstream)
- [`69c0802f9a70`](https://github.com/eyesblue/z01r-linux/commit/69c0802f9a70) Bluetooth: hci\_qca: Cancel memdump work items in qca\_close() — Lee Jones (upstream)
- [`7fd8c01baa11`](https://github.com/eyesblue/z01r-linux/commit/7fd8c01baa11) Bluetooth: hci\_qca: do not wait for an error that will not be handled
- [`814064765e29`](https://github.com/eyesblue/z01r-linux/commit/814064765e29) Bluetooth: hci\_serdev: Unregister HCI before freeing the TX buffer — Michael McAllister (upstream)
- [`d14938503ce0`](https://github.com/eyesblue/z01r-linux/commit/d14938503ce0) Bluetooth: hci\_qca: skip a single stray byte between two packets
- [`10fea38435f2`](https://github.com/eyesblue/z01r-linux/commit/10fea38435f2) Bluetooth: hci\_qca: check the length of dump events before reading them
- [`8a2e438b97ab`](https://github.com/eyesblue/z01r-linux/commit/8a2e438b97ab) Bluetooth: hci\_qca: keep the wake retransmit timer running
- [`cee964edc6be`](https://github.com/eyesblue/z01r-linux/commit/cee964edc6be) Bluetooth: hci\_qca: restart the controller if the error event is lost
- [`208ad43db1c3`](https://github.com/eyesblue/z01r-linux/commit/208ad43db1c3) Bluetooth: hci\_qca: do not let a signal end the wait for sleep on suspend
- [`f4b0a8e887df`](https://github.com/eyesblue/z01r-linux/commit/f4b0a8e887df) Bluetooth: hci\_qca: stop write\_work before closing the port

## Sensors, FastRPC and light sensors (20)

- [`081ff93e56e3`](https://github.com/eyesblue/z01r-linux/commit/081ff93e56e3) misc: fastrpc: fix use after free when the DSP restarts
- [`92c48795d457`](https://github.com/eyesblue/z01r-linux/commit/92c48795d457) misc: fastrpc: do not free buffers through a removed IOMMU
- [`22672013b783`](https://github.com/eyesblue/z01r-linux/commit/22672013b783) misc: fastrpc: pin the module while a device node is open
- [`42f640b1e406`](https://github.com/eyesblue/z01r-linux/commit/42f640b1e406) misc: fastrpc: wait for put\_work before the module goes (hardening)
- [`e672def951a3`](https://github.com/eyesblue/z01r-linux/commit/e672def951a3) misc: fastrpc: no manual unbind of the rpmsg driver (hardening)
- [`4e398b3a517c`](https://github.com/eyesblue/z01r-linux/commit/4e398b3a517c) misc: fastrpc: do not fail the probe for an assigned SDSP region
- [`ff4f10aa7dbd`](https://github.com/eyesblue/z01r-linux/commit/ff4f10aa7dbd) misc: fastrpc: refuse buffer sizes which cannot be allocated
- [`6d7343140140`](https://github.com/eyesblue/z01r-linux/commit/6d7343140140) misc: fastrpc: copy the INIT\_CREATE file from user space
- [`a946f3b75af5`](https://github.com/eyesblue/z01r-linux/commit/a946f3b75af5) misc: fastrpc: create at most one process per open file
- [`8d8594be871a`](https://github.com/eyesblue/z01r-linux/commit/8d8594be871a) misc: fastrpc: bound the invoke payload arithmetic
- [`b403537aaa9d`](https://github.com/eyesblue/z01r-linux/commit/b403537aaa9d) misc: fastrpc: do not trust the descriptors after the response
- [`a81a4631ed37`](https://github.com/eyesblue/z01r-linux/commit/a81a4631ed37) misc: fastrpc: keep fd argument ranges inside the mapping
- [`982e7114bb33`](https://github.com/eyesblue/z01r-linux/commit/982e7114bb33) misc: fastrpc: do not use DMA handle maps without a reference
- [`401891cebfd2`](https://github.com/eyesblue/z01r-linux/commit/401891cebfd2) misc: fastrpc: secure-map only a single physical segment (hardening)
- [`56769ceb46d9`](https://github.com/eyesblue/z01r-linux/commit/56769ceb46d9) misc: fastrpc: pass the fd when MEM\_MAP unwinds
- [`e2248dce81ac`](https://github.com/eyesblue/z01r-linux/commit/e2248dce81ac) misc: fastrpc: MEM\_UNMAP only undoes MEM\_MAP (hardening)
- [`11618847ef97`](https://github.com/eyesblue/z01r-linux/commit/11618847ef97) misc: fastrpc: claim the MEM\_MAP reference before unmapping
- [`504fa9bd097b`](https://github.com/eyesblue/z01r-linux/commit/504fa9bd097b) misc: fastrpc: list the MMAP buffer only once it is reported
- [`8275b58334f5`](https://github.com/eyesblue/z01r-linux/commit/8275b58334f5) iio: z01r-optical: repeat a failed write of the idle value
- [`17f8d423d0a2`](https://github.com/eyesblue/z01r-linux/commit/17f8d423d0a2) iio: z01r-optical: stop the chip in probe (hardening)

## Remote processors, GLINK, QRTR and SoC services (35)

- [`48a58c9e93a9`](https://github.com/eyesblue/z01r-linux/commit/48a58c9e93a9) soc: qcom: pdr: drain the works before freeing the services
- [`b42126f56a32`](https://github.com/eyesblue/z01r-linux/commit/b42126f56a32) remoteproc: qcom: pas: don't release proxy votes twice on start timeout
- [`6aea2ccd7ea9`](https://github.com/eyesblue/z01r-linux/commit/6aea2ccd7ea9) rpmsg: glink: abort transmission before waiting for the rx work
- [`419291ebb214`](https://github.com/eyesblue/z01r-linux/commit/419291ebb214) remoteproc: sysmon: keep the endpoint alive while sending an event
- [`38e7b08b1336`](https://github.com/eyesblue/z01r-linux/commit/38e7b08b1336) soc: qcom: pdr: use freezable workqueues and report a state only once
- [`f33d3d26b20d`](https://github.com/eyesblue/z01r-linux/commit/f33d3d26b20d) rpmsg: glink: ssr: clean up for one remoteproc at a time
- [`7a274692648c`](https://github.com/eyesblue/z01r-linux/commit/7a274692648c) soc: qcom: qmi: wait for the data ready callback on release
- [`c3808538c160`](https://github.com/eyesblue/z01r-linux/commit/c3808538c160) remoteproc: core: allow a new start after a failed recovery
- [`f1ff8d71fec4`](https://github.com/eyesblue/z01r-linux/commit/f1ff8d71fec4) remoteproc: sysmon: do not wait for a response once shutdown-ack decides
- [`9b15484dfa66`](https://github.com/eyesblue/z01r-linux/commit/9b15484dfa66) rpmsg: glink: do not spin on an intent message which cannot be handled
- [`64f6219a9e98`](https://github.com/eyesblue/z01r-linux/commit/64f6219a9e98) rpmsg: glink: discard rx data which can never be handled
- [`0cb9a7eaba43`](https://github.com/eyesblue/z01r-linux/commit/0cb9a7eaba43) rpmsg: glink: free a remote intent which cannot be stored
- [`5dc045052a64`](https://github.com/eyesblue/z01r-linux/commit/5dc045052a64) rpmsg: glink: check the channel name of an open request
- [`876d694061f7`](https://github.com/eyesblue/z01r-linux/commit/876d694061f7) rpmsg: glink: do not take an intent for an empty message
- [`e2fd87ec7e7f`](https://github.com/eyesblue/z01r-linux/commit/e2fd87ec7e7f) rpmsg: glink: do not send a close for a channel which is not open
- [`77492043dc9f`](https://github.com/eyesblue/z01r-linux/commit/77492043dc9f) rpmsg: glink: refuse to open a channel which is already open
- [`0d6addd3b781`](https://github.com/eyesblue/z01r-linux/commit/0d6addd3b781) rpmsg: glink: end the open\_ack wait when the edge is removed
- [`ed7e0a41e5dd`](https://github.com/eyesblue/z01r-linux/commit/ed7e0a41e5dd) rpmsg: glink: end an intent request when the remote closes the channel
- [`456abd78344a`](https://github.com/eyesblue/z01r-linux/commit/456abd78344a) rpmsg: glink: forget flow\_cb when the endpoint is destroyed
- [`275c27186552`](https://github.com/eyesblue/z01r-linux/commit/275c27186552) rpmsg: char: check the endpoint again after locking in poll
- [`8a0591f1f73a`](https://github.com/eyesblue/z01r-linux/commit/8a0591f1f73a) Revert "rpmsg: glink: do not send a close for a channel which is not open"
- [`dfb2dce0be62`](https://github.com/eyesblue/z01r-linux/commit/dfb2dce0be62) remoteproc: qcom: pas: release the proxy votes once when a stop fails
- [`7d9aa6597883`](https://github.com/eyesblue/z01r-linux/commit/7d9aa6597883) remoteproc: sysmon: only look at a shutdown response which was decoded
- [`15b8f4811228`](https://github.com/eyesblue/z01r-linux/commit/15b8f4811228) soc: qcom: aoss: do not report success when a signal ends the ack wait
- [`421f9e3a52f8`](https://github.com/eyesblue/z01r-linux/commit/421f9e3a52f8) remoteproc: qcom\_q6v5\_mss: limit the number of a split segment file
- [`ded724ba3e9a`](https://github.com/eyesblue/z01r-linux/commit/ded724ba3e9a) remoteproc: qcom\_q6v5\_mss: fail the load when a segment cannot be mapped
- [`0e09b97614ba`](https://github.com/eyesblue/z01r-linux/commit/0e09b97614ba) soc: qcom: mdt\_loader: check the header size and segment ends
- [`fdafb437b0b1`](https://github.com/eyesblue/z01r-linux/commit/fdafb437b0b1) remoteproc: qcom: check the image length before reading its headers
- [`576beeded469`](https://github.com/eyesblue/z01r-linux/commit/576beeded469) remoteproc: qcom: drop the QMP reference on probe errors
- [`4677460ed812`](https://github.com/eyesblue/z01r-linux/commit/4677460ed812) remoteproc: qcom\_q6v5: bound the crash reason to the SMEM item
- [`f437b58d1149`](https://github.com/eyesblue/z01r-linux/commit/f437b58d1149) rpmsg: glink: smem: order the FIFO reads before the tail update
- [`04e1cca98392`](https://github.com/eyesblue/z01r-linux/commit/04e1cca98392) remoteproc: qcom: release the SMEM hwspinlock of a stopped SDM845 remote
- [`3d726bb2cbd9`](https://github.com/eyesblue/z01r-linux/commit/3d726bb2cbd9) soc: qcom: pdr: cancel the locator work when the allocation fails
- [`6fbff3c40f8b`](https://github.com/eyesblue/z01r-linux/commit/6fbff3c40f8b) soc: qcom: pdr: do not read a listener state which the reply lacks
- [`1d1cd41256e2`](https://github.com/eyesblue/z01r-linux/commit/1d1cd41256e2) soc: qcom: pdr: drop WQ\_MEM\_RECLAIM from the notifier workqueue

## Touchscreen, vibration motor and other input (12)

- [`a9ab3b59667d`](https://github.com/eyesblue/z01r-linux/commit/a9ab3b59667d) Input: qcom-pmi8998-haptics: stop the motor on close
- [`35395d46620c`](https://github.com/eyesblue/z01r-linux/commit/35395d46620c) Input: qcom-pmi8998-haptics: do not start an effect during suspend
- [`7287fc4d79f9`](https://github.com/eyesblue/z01r-linux/commit/7287fc4d79f9) Input: qcom-pmi8998-haptics: stop the hardware before configuring it
- [`6899b0cee570`](https://github.com/eyesblue/z01r-linux/commit/6899b0cee570) Input: qcom-pmi8998-haptics: disable the module if stopping fails
- [`2e1f23bc3ae9`](https://github.com/eyesblue/z01r-linux/commit/2e1f23bc3ae9) Input: edt-ft5x06 - release contacts when suspending with power off
- [`f56f6c98f12c`](https://github.com/eyesblue/z01r-linux/commit/f56f6c98f12c) Input: qcom-pmi8998-haptics: add a voltage limit for the actuator
- [`c8cc77ca2451`](https://github.com/eyesblue/z01r-linux/commit/c8cc77ca2451) Input: edt-ft5x06 - follow the panel
- [`066da70ac8f3`](https://github.com/eyesblue/z01r-linux/commit/066da70ac8f3) Input: qcom-pmi8998-haptics: keep effects off after shutdown
- [`2f915e0469aa`](https://github.com/eyesblue/z01r-linux/commit/2f915e0469aa) Input: qcom-pmi8998-haptics: retry a failed stop
- [`57552b4d06c0`](https://github.com/eyesblue/z01r-linux/commit/57552b4d06c0) Input: qcom-pmi8998-haptics: limit the play time to 15 seconds
- [`faa14abc0c43`](https://github.com/eyesblue/z01r-linux/commit/faa14abc0c43) Input: qcom-pmi8998-haptics: stop playing on every short circuit
- [`949354eff4e7`](https://github.com/eyesblue/z01r-linux/commit/949354eff4e7) Input: qcom-pmi8998-haptics: wait for the module to be idle at probe

## CPU frequency, thermal, clocks, watchdog and the rest (15)

- [`e8b0c5331b8c`](https://github.com/eyesblue/z01r-linux/commit/e8b0c5331b8c) arm64: dts: qcom: asus-zs620kl: drop the camera LDO on the touch reset GPIO
- [`0eb886359748`](https://github.com/eyesblue/z01r-linux/commit/0eb886359748) arm64: dts: qcom: asus-zs620kl: use the data of the real battery
- [`1381a530e778`](https://github.com/eyesblue/z01r-linux/commit/1381a530e778) cpufreq: qcom-hw: keep the throttle interrupt balanced across hotplug
- [`c33b9fe93172`](https://github.com/eyesblue/z01r-linux/commit/c33b9fe93172) arm64: dts: qcom: asus-zs620kl: use the ASUS vibration motor values
- [`e0e0aad3aeac`](https://github.com/eyesblue/z01r-linux/commit/e0e0aad3aeac) arm64: dts: qcom: asus-zs620kl: use the ASUS flash LED limits
- [`d416ef0bfad7`](https://github.com/eyesblue/z01r-linux/commit/d416ef0bfad7) arm64: dts: qcom: asus-zs620kl: link the touchscreen to the panel
- [`fc02abf72558`](https://github.com/eyesblue/z01r-linux/commit/fc02abf72558) clk: qcom: gdsc: power up HW\_CTRL\_TRIGGER domains in SW mode
- [`58a72f8636d4`](https://github.com/eyesblue/z01r-linux/commit/58a72f8636d4) watchdog: qcom: do not start a stopped watchdog when the timeout changes
- [`4659c0b6bc2a`](https://github.com/eyesblue/z01r-linux/commit/4659c0b6bc2a) watchdog: qcom: clear a pretimeout that no longer fits the timeout
- [`f2f1c08d60d1`](https://github.com/eyesblue/z01r-linux/commit/f2f1c08d60d1) cpufreq: qcom-hw: do not disable the throttle interrupt twice
- [`bc7312f93e1e`](https://github.com/eyesblue/z01r-linux/commit/bc7312f93e1e) cpufreq: qcom-hw: do not use a freed policy from the CPU clock
- [`188619a8a327`](https://github.com/eyesblue/z01r-linux/commit/188619a8a327) cpufreq: qcom-hw: forget the throttle interrupt if it cannot be requested
- [`3d96bd021131`](https://github.com/eyesblue/z01r-linux/commit/3d96bd021131) cpufreq: qcom-hw: clear HW pressure when the policy goes offline
- [`c221f669d728`](https://github.com/eyesblue/z01r-linux/commit/c221f669d728) thermal: qcom-spmi-temp-alarm: use the alarm stage if the ADC fails (hardening)
- [`ceda75e0e8d4`](https://github.com/eyesblue/z01r-linux/commit/ceda75e0e8d4) clk: qcom: gdsc: take back the collapse request if power off fails (hardening)

