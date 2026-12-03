# 外部補丁來源、本機證據與採用狀態

這是 p61-r5 核心當時採用的補丁與來源紀錄。刷機和硬體使用說明見[專案首頁](../README.md)。郵件提案、人審、維護分支採用、正式 Linux 發布、本機實測彼此獨立。對標為待查的項目，升級前應重新比對 upstream stable patch ID 和已發布 tag。

| 來源與狀態 | 本機證據及整合方式 |
| --- | --- |
| [Saswata Bhattacharya 的 MR !150](https://gitlab.com/sdm845-mainline/linux/-/merge_requests/150)，7.1-dev 提案，固定 head 697a6cf0。 | Z01R 專屬 panel/binding/DTB 通用基底缺少。帶原作者重建八檔差異，config 插入位置適配 7.4。初版黑屏且無核心證據。後續獨立改板級接線、供電與面板。公開歷史從匯入起去除固定 MAC。 |
| [原作者 GLINK v2 1/2](https://lists.openwall.net/linux-kernel/2026/11/22/1280)，採郵件版本，正式合併待查。 | p61-r3 冷開 panic 的 PC/offset 落在 SMEM IRQ 的 RX wakeup，當時 ept.rpdev 尚未建立。a2aa00a384b9 只改 qcom_glink_native.c，採用 recv_lock 內的 endpoint callback 條件及 device hard wakeup；v2 2/2 的 rpmsg char 未帶入。r4 暖重開和兩次冷開未再出現。 |
| [Malte Schababerle 的 WCN3990 quiet-mode 提案](https://lists.infradead.org/pipermail/ath10k/2026-April/016893.html)，正式合併待查。 | HL3.2 回報節流能力，quiet WMI 仍有 firmware crash。Z01R 做過 WMI 追蹤，作者另在 OnePlus 7T 有對照。98f85f7a1fce 恢復原檢查位置和 debug 層級，未引入其 5 GHz 掃描方案。 |
| [Sam Day 的 SDM845 mdp1-mem idle vote RFC 討論](https://lists.openwall.net/linux-kernel/2026/06/27/373)，RFC 的本地適配。 | 本機顯示 stop/resume 有 ICC 供電相依。747d6ac8b40d 保留最小 vote，撤回 GDSC 常開試驗。dbac9ac904a6 補釋放路徑及 resume 失敗回滾；不能將所有黑屏歸於 ICC。 |
| [Arun Iyengar 的 TCPM timer teardown](https://lists.openwall.net/linux-kernel/2026/11/12/613)，郵件方案，正式合併待查。 | 兩 CPU 路徑分析發現 timer 可在 worker 銷毀前讀到 registered、後續才 queue。保留 worker 銷毀前後同步 cancel、適配 discovery timer、worker 指標與 battery 清理。未宣稱本機重現該次 UAF。 |
| [Vladyslav Tymoshchuk 的 DWC3 role v3](https://lore-kernel.gnuweeb.org/linux-usb/20261111090122.134-1-tvlad744%40gmail.com/T/) 及 [Thinh Nguyen 維護者回覆](https://lore-kernel.gnuweeb.org/linux-usb/avUdNnZ7GWREGQOp@vbox/)，核對人審 v3 的 stable patch ID，正式合併待查。 | 本機 role 變動和 suspend 需要可睡眠、可凍結與序列化路徑。沿用人審版而不直接套舊 MR !155。保留作者與原文 AI 參與揭露。 |
| [USB role switch unregister v2](https://lore-kernel.gnuweeb.org/linux-usb/awBJ0NDCvbznrBjk@black.igk.intel.com/T/)，有 Heikki Krogerus 人審，正式合併待查。 | source/consumer 之間的 callback 排除與鎖順序；以 Apple DWC3 同型路徑對照。22d2389e3fb0 保留 unregister 排除，個別競態有程式分析，實機未覆蓋所有 CPU 時序。 |
| [Bjorn Andersson 的 WCD934x regmap 方案](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2603.1/03387.html)，作為人工作法。 | 實機 #40 DAPM ramoops 與重綁／DSP DOWN 暴露跨物件生命週期。採 regmap 釋放思路，另補 probe 失敗和 IRQ、regulator、child 生命週期；整批本地修改並未得到同等審核。 |
| [Q6ASM 54e89fab723d](https://git.toradex.cn/cgit/linux-toradex.git/commit/sound/soc/qcom?id=54e89fab723d5a374972d3f5c3e0b89ae055bd18)，已核對 Mark Brown 採用版本。 | prepare 會重新配置串流。比對 stable patch ID，保留 queue、DSP buffer 和 hw pointer 一起重置。 |
| [SMBX 275c40e43b0d](https://git.kernel.org/pub/scm/linux/kernel/git/sre/linux-power-supply.git/commit/?id=275c40e43b0d3671d79fa143e664eb4fc0bed96f)、[Joonhoe Kim 的 QRTR 743b5c86276b](https://git.kernel.org/netdev/net/c/743b5c86276b)，已核對維護者採用版本。 | SMBX 恢復上游 IRQ 條件，DTS 保留 DCIN + charge-state。QRTR 以維護者版本在本機 HELLO 發出後重播公告，撤回自製輪詢。Z01R 舊 trace 有 -EAGAIN、modem crash 和 Wi-Fi 延時。 |
| [ASUS MR16 4.9.186 原始碼](https://dlcdnets.asus.com/pub/ASUS/ZenFone/ZS620KL/zenfone5_zs620kl.MR16-100.10.107.110.zip)，板級與硬體參照。 | 對照確切機型的 UFS 供電、耳機 ADC、TFA/I²S、panel、WCD routing，而非沿用外板路徑。TX11 仍缺 matching vendor HAL／XML。 |

## 自行撰寫的內容及可移植經驗

VBUS、SMBX 與 Fuel Gauge 的實作也涵蓋各自的實機正常路徑及軟體注入結果。[OTG 和電池驗收證據](porting/USB-POWER.zh-TW.md)

- **VBUS/SMBX**：先解析安全相依、配置 NO_AUTOEN IRQ 和清理資源，完成後才 publish regulator。實機 open_count 和 sysfs teardown 堆疊是入口。故障鎖存、充電投票與回復待辦分開，禁止半初始化 worker 接觸 MMIO。參照 PORTING 的故障注入與驗收。
- **DRM handoff**：韌體留下的 timing 仍可能掃舊 IOVA。在 IOMMU attach 前辨識實際 ownership 並停掃，依面板週期 drain，限制 reset 範圍。其他板先量首個 frame，別照搬固定 20 ms。
- **NGD/WCD/TFA/gadget**：停止新 IRQ、callback、DMA、work，依資源 ownership 回收。用失敗注入測每一層，再測實機重新綁定後 ALSA 控制項與實際 PCM。修正 lifetime 不等於已重現所有競態。
- **光學和音訊**：可讀寄存器不表示拿到新樣本。TCS3400 用清 AEN、積分等待和新 AVALID；TX11 用同輸入的 TX13 實驗排除只看 DAPM 的誤判。
- **工廠資料與發布**：以真實裝置路徑和原廠資料派生 MAC、載入 ZAP，逐層比對 package、initramfs、Boot 與實機。保留回退和驗收證據。把 kernel、DTB、簽章 modules 和 initramfs 當成一組。

此移植使用 AI 輔助。補丁的作者、審查及採用狀態以上游紀錄為準。實作與驗證過程見 [時間線](PORTING.md) 與 [提交索引](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv)。
