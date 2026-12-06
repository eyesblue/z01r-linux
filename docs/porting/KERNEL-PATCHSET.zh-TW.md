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

## 來源與驗收的界線

軟體 JEITA、硬體 hard JEITA 和 OTG Source 設定也在基底及板級 DT 中。補丁 0002–0005、0019–0020 在其上處理 IRQ、保護、workqueue 與開機等待。實機功能與保護測試見 [OTG 與電池溫控](USB-POWER.zh-TW.md)。

Nura 共用 SDM845 配方已有 DWARF5／pahole，p61-r5 沿用該建置路徑。公開 Git 樹、APK 歸檔與實機啟動映像是不同層級。發布驗收分別核對來源、設定、DTB、模組簽章、BTF、initramfs、開機與功能。外部作者提案、已審查版本、維護分支採用及 Linux 正式發布仍應分開判讀。 [補丁來源](../PATCHES.md) · [核心重建與驗證](../KERNEL-VERIFICATION.md)
