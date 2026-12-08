# p61-r5 核心補丁清單

[English](KERNEL-PATCHSET.md) · [顯示與 USB](KERNEL-DISPLAY-USB.zh-TW.md) · [I/O 與通訊](KERNEL-IO.zh-TW.md)

公開 14-r27 的 `linux-asus-z01r` 配方固定 GitHub 來源快照 `50a83d6b0525f8bffc1bb34edb25199fc02d03db`，由 `kingofeyesblue/z01r-linux` 的 codeload 下載並依 APKBUILD SHA-512 核對，再按順序套下列 26 份補丁。`SOURCE.json` 也保留早期本地歸檔的 `8061504e4e0e` 與當時的 patch 後提交 `a2aa00a384b9`。另有供直接編譯的已整合標籤 `z01r-v0.1.0-test2`，使用該樹時不應再重套。份數包含整批差異（0011）及撤回（0008）；因此不是 26 個互不相干的功能。[APKBUILD](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/APKBUILD) · [來源清單](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/SOURCE.json) · [已整合核心](https://github.com/eyesblue/z01r-linux/tree/z01r-v0.1.0-test2)

| 補丁 | 作用 |
| --- | --- |
| [0001](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0001-iio-z01r-optical-wait-for-fresh-samples.patch) | 等待光學感測穩定或取得新樣本。 |
| [0002](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0002-power-supply-qcom-smbx-restore-upstream-irq-check.patch) | 還原上游充電 IRQ 選擇條件。 |
| [0003](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0003-regulator-qcom-usb-vbus-serialize-connector-recovery.patch) | 序列化連接器恢復，安全重試失敗的恢復操作。 |
| [0004](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0004-power-supply-qcom-smbx-pin-charger-state.patch) | 跨板級回呼保留充電器狀態。 |
| [0005](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0005-regulator-qcom-usb-vbus-keep-sink-monitoring.patch) | OTG fault 後持續監看 Sink。 |
| [0006](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0006-drm-msm-dpu-scope-firmware-ctl-reset.patch) | 將遺留 DPU CTL 重設限制在 ZenFone 5Z。 |
| [0007](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0007-drm-panel-auo-h618dax01-restore-lpm.patch) | 亮度傳輸失敗時還原面板 DSI LPM flags。 |
| [0008](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0008-revert-qrtr-local-hello-retry.patch) | 移除本地 QRTR HELLO retry 試驗。 |
| [0009](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0009-net-qrtr-announce-local-services-after-hello.patch) | 本機 HELLO 送出後重新公告 QRTR 服務。 |
| [0010](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0010-asoc-tfa98xx-scope-irq-to-component.patch) | 將 TFA 功放 IRQ 限在 component 生命週期。 |
| [0011](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0011-z01r-7.4-reviewed-drivers-and-bindings.patch) | 整合 7.4 板級驅動審查與 binding 補丁，包含該差異內的光學、WCD934x 和 SlimBus 資源控制。 |
| [0012](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0012-drm-msm-dpu-recognize-z01r-firmware-handoff.patch) | 原廠 root compatible 也辨識成 Z01R 的顯示交接。 |
| [0013](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0013-drm-msm-mdss-retain-sdm845-mdp1-idle-vote.patch) | 保留 SDM845 MDSS mdp1 記憶體 interconnect idle vote。 |
| [0014](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0014-drm-msm-dsi-guard-register-reads-with-runtime-pm.patch) | 讀取 DSI 診斷暫存器前確認 runtime PM 已啟用。 |
| [0015](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0015-drm-msm-mdss-unwind-resume-votes.patch) | 釋放 interconnect，恢復失敗時回滾 vote。 |
| [0016](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0016-drm-msm-dsi-cancel-error-work-on-shutdown.patch) | host 關閉前同步收掉 DSI error work。 |
| [0017](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0017-drm-msm-dsi-handle-phy-setup-failures.patch) | PHY 建立失敗即停止 bridge 啟用。 |
| [0018](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0018-spmi-pmic-arb-account-for-IRQs-cleared-without-a-map.patch) | 無 mapping 但已確認清除的 SPMI IRQ 仍計為已處理。 |
| [0019](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0019-power-qcom-update-the-Z01R-workqueue-and-startup-dia.patch) | 調整 Qualcomm 電源工作佇列並保留真正的出錯診斷。 |
| [0020](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0020-power-supply-qcom_smbx-bound-Z01R-battery-startup-gr.patch) | 限制開機等候可信電池值的時間，等待期間維持停充。 |
| [0021](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0021-ASoC-wcd934x-complete-sidetone-and-SlimBus-ADC-route.patch) | 補已查證的 WCD934x sidetone 和 SlimBus ADC 路由。 |
| [0022](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0022-ASoC-wcd934x-keep-unverified-TX11-capture-route-disa.patch) | 撤回未證實的 TX11 capture 路由。 |
| [0023](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0023-z01r-load-factory-wlan-data-and-correct-gpu-and-ipa.patch) | 整合工廠 WLAN、GPU／IPA 韌體路徑及開機診斷。 |
| [0024](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0024-usb-gadget-preserve-console-request-ownership.patch) | USB 串列斷線期間保留在途 request 的所有權。 |
| [0025](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0025-usb-gadget-cancel-pending-console-io.patch) | 關閉 gadget 時取消在途的主控台 I/O。 |
| [0026](https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/linux-asus-z01r/0026-rpmsg-qcom-glink-replace-v1-with-author-v2.patch) | 用作者 v2 GLINK RX 喚醒取代較早實作。 |
| [0027](https://github.com/eyesblue/z01r-linux/blob/5c6e05d95577957ff6f262c99b3e65352e2c7210/device/testing/linux-asus-z01r/0027-media-venus-vdec-assume-60-fps-for-clock-scaling.patch) | p61-r6：播放程式沒設定 fps 時，Venus 解碼器改以 60 fps 估算時脈與頻寬；回報的 timeperframe 仍為 1/30。 |
| [0028](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0028-soc-qcom-smp2p-Fix-possible-out-of-bounds-read-with-.patch) | p61-r7：取自 next-20261120 的 SMP2P 強化，限制 item 讀取範圍。 |
| [0029](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0029-soc-qcom-smp2p-Fix-out-of-bounds-with-incorrect-DTB-.patch) | p61-r7：SMP2P 拒絕錯誤 DTB 造成的越界項目。 |
| [0030](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0030-soc-qcom-smp2p-Fix-use-after-free-of-irq-domain-on-r.patch) | p61-r7：SMP2P 修正 remove 時 IRQ domain 的 use-after-free。 |
| [0031](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0031-soc-qcom-apr-Reject-packets-with-header-size-larger-.patch) | p61-r7：APR 拒絕標頭大小超過封包長度的封包。 |
| [0032](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0032-soc-qcom-apr-Fix-theoretical-use-after-free-of-GPR-p.patch) | p61-r7：APR／GPR 修正理論上的封包 use-after-free。 |
| [0033](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0033-soc-qcom-smem-add-IN_PARTITION_RANGE-helper.patch) | p61-r7：SMEM 新增 `IN_PARTITION_RANGE`，供 0034、0035 使用。 |
| [0034](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0034-soc-qcom-smem-validate-private-entry-list-walks.patch) | p61-r7：SMEM 驗證 private entry list 的走訪。 |
| [0035](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0035-soc-qcom-smem-validate-private-item-payloads.patch) | p61-r7：SMEM 驗證 private item 內容。 |
| [0036](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0036-soc-qcom-mdt_loader-fix-off-by-one-heap-overflow-in-.patch) | p61-r7：mdt_loader 修正 off-by-one 堆積溢位。 |
| [0037](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0037-arm64-dts-qcom-sdm845-Route-the-SPMI-interrupt-throu.patch) | p61-r7：SDM845 的 SPMI 中斷改經 PDC，讓電源鍵和 RTC 能喚醒 s2idle。 |
| [0038](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0038-arm64-dts-qcom-z01r-route-the-SPMI-interrupt-through.patch) | p61-r7：在展開的 Z01R DTS 做同樣的 SPMI／PDC 路由。 |
| [0039](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0039-rpmsg-char-wake-the-system-on-endpoint-rx.patch) | p61-r7：rpmsg char 收到 endpoint 資料時喚醒系統（GLINK v3 系列）。 |
| [0040](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0040-soc-qcom-apr-accept-packets-without-payload.patch) | p61-r8：APR 重新接受只有標頭的封包（linux-next 4fca1bf7c924，修正 0031）。沒有它，喇叭播放時 `ASM_DATA_EVENT_RENDERED_EOS` 會被當成「APR: Wrong packet size」丟掉。 |
| [0041](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0041-Input-qcom-pmi8998-haptics-fix-init-short-circuit-an.patch) | p61-r9：PMI8998 震動馬達：初始化 play lock、煞車圖樣改讀暫存器值、短路防彈跳值不再溢位，並修正強度飽和與移除順序。可對應處與 David Heidelberg v10 一致。 |
| [0042](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0042-arm64-dts-qcom-z01r-trigger-the-haptics-short-IRQ-on.patch) | p61-r9：Z01R DT 的震動短路中斷改為上升緣觸發，保護計數不再每次下降緣就歸零。 |
| [0043](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0043-soc-qcom-smem-fix-the-end-check-after-a-cached-list-.patch) | p61-r9：SMEM 修正 cached list 走訪後的結尾檢查（0034 會讓有 cached item 的分區每次查不到時都 WARN 並回 -EINVAL）。 |
| [0044](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0044-misc-fastrpc-assign-the-SDSP-reserved-region-once-pe.patch) | p61-r11：FastRPC 每次開機只指派一次 SDSP 保留區。之前 SLPI 重啟後 probe 會因 SCM -22 失敗，rpmsg 通道無限 add/remove（約每秒 1100 個 uevent），拖垮 udevd，USB 熱插拔失效。 |
| [0045](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0045-arm64-dts-qcom-z01r-wait-for-the-SLPI-shutdown-ack-b.patch) | p61-r14：Z01R DT 把 SMP2P bit 7 接成 SLPI 的 shutdown-ack。之前 PAS 在 SSCTL 回應後約 1 ms 就斷電，比 SLPI 關機完成早 8–9 ms；約 15% 的下次啟動會卡死到重開機（修正前 6/40 失敗，修正後 0/40）。 |
| [0046](https://github.com/eyesblue/z01r-linux/blob/e06c8e7bffe42d9da722268469febc49c0648981/device/testing/linux-asus-z01r/0046-arm64-dts-qcom-z01r-negotiate-USB-PD-2.0-and-request.patch) | p61-r15：Type-C 改以 USB PD 2.0 協商並要求 5 V／3 A。PD 3.0 時 Mac 會在每次 PS_RDY 後約 36 ms 送 Soft_Reset（每秒約 23 個 power_supply uevent）。舊的 5 V／500 mA 是移植時的暫時值；充電輸入電流仍依 APSD。 |

## 來源與驗收的界線

軟體 JEITA、硬體 hard JEITA 和 OTG Source 設定也在基底及板級 DT 中。補丁 0002–0005、0019–0020 在其上處理 IRQ、保護、workqueue 與開機等待。實機功能與保護測試見 [OTG 與電池溫控](USB-POWER.zh-TW.md)。

Nura 共用 SDM845 配方已有 DWARF5／pahole，p61-r5 沿用該建置路徑。公開 Git 樹、APK 歸檔與實機啟動映像是不同層級。發布驗收分別核對來源、設定、DTB、模組簽章、BTF、initramfs、開機與功能。外部作者提案、已審查版本、維護分支採用及 Linux 正式發布仍應分開判讀。 [補丁來源](../PATCHES.md) · [核心重建與驗證](../KERNEL-VERIFICATION.md)
