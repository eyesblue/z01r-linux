# 發布驗收證據索引

報告名稱相對於維護者 Mac 的 workspaces/nura-maintenance/reports 或 artifacts。裝置識別資料與原廠成品留在私有保存庫。本頁和 PORTING 收錄公開的因果與測試證據。

| 問題 | 原始對照 |
| --- | --- |
| !150 全黑；板級 DTB 對照取得核心 | docs/codeberg-firstboot-2026-11-15.md、codeberg-ramboot-20261115。7.1 有 USB；同 7.4 kernel/initramfs 換 DTB 後進入 initramfs。 |
| DPU firmware timing、SMMU 與 DSI | codeberg-display-trace-20261116、codeberg-display-continuity-20261116/result.md。#20 首次 0x9c、0x80、0.168 秒，#21 兩輪 fb0 約 1.3 秒。 |
| VBUS provider defer | codeberg-vbus-20261116/result.md、vbus-cleanup-traces.log、20 階段擷取測試。 |
| QRTR 重試、封裝舊模組 | codeberg-qrtr-20261116/v2-result.md；原公告 -11、Wi-Fi 延時 107–153 秒；第一批取錯 M=/O= 產物，最後改維護者方案。 |
| 喇叭、耳機、感測、SPMI/UFS | docs/63、docs/65、spmi-ufs-20261117、z01r-58-boot-log-audit-20261124。 |
| SlimBus／DAPM 重綁 | z01r-74-kernel-review-20261122、z01r-74-file-review-20261123；#40 ramoops、#41 三次重綁但 JACK 缺少、#42 重置 bind 狀態。 |
| GLINK panic 與作者 v2 | z01r-p61-glink-rx-panic-20261126/debug-report.txt；r4 兩暖兩冷及 GLINK/QMI 讀回。 |
| BTF、TX11、Console、乾淨安裝 | z01r-r18-btf-20261127/vmlinux-btf-fingerprint.log、tx11-sd-20261128/handoff-20261128.md；z01r-nura-console-r20-20261128/SD-ACCEPTANCE.md、vm-upgrade-mounted-boot.log、boot-pairing.log、internal/clean-runtime.log。 |
| Wi-Fi 權限、keyboard、poweroff | z01r-nura-console-systemd-r16/r18 20261127；r20 hardware-power-live.log / hardware-shutdown-readback.log。 |

[448 包清單](https://github.com/kingofeyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/evidence/vm-r20-packages.txt) · [r20 APK 雜湊](https://github.com/kingofeyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/evidence/r20-apk-sha256.txt) · [核心 APK 雜湊](https://github.com/kingofeyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/evidence/p61-r5-apk-sha256.txt)

歷史 p61-r5 kernel payload SHA-256 541e2762115297730c4ff81ba569c640f2f94e65d32b37845741a31dce36942e，DTB be8478220d08a90bbea4aaf50708f0073822c6f2e401940249df271db0ba19b1。重新簽章或改工具鏈後另存新雜湊與版本。
