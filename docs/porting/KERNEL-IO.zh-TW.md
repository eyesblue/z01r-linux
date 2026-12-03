# 核心通訊、音訊、感測與儲存

[English](KERNEL-IO.md) · [核心補丁清單](KERNEL-PATCHSET.zh-TW.md) · [韌體與服務](CONNECTIVITY.zh-TW.md)

## 通訊與 Wi-Fi

### WCN3990 出現後又消失

早期 7.1 系列曾完成 QMI、HTT/WMI 初始化和 wiphy 註冊，接著 `wlan_process` 崩潰；host 於復原過程看到 WMI vdev `-11` 與 QMI config timeout。ASUS BDF 必須對應板級資料，但單換正確 BDF 並未停止崩潰。當時亦已分別查到 rmtfs、tqftpserv、PD mapper 與 WLFW 服務，問題並非單純缺少某個 daemon 或 Wi-Fi 從未 probe。

之後逐命令追蹤，確認 HL3.2 韌體宣告 quiet-mode 能力，執行該 WMI 命令可使韌體崩潰。沿用 ath10k 作者提案的機型檢查及 debug 分級，其他 5 GHz workaround 有各自條件。驗證涵蓋介面可持續存在、Wi-Fi 連線與 DHCP。工廠 MAC 和法規域另行查核。[ath10k 修法][quiet] · [作者提案][quiet-upstream] · [韌體與網路配置](CONNECTIVITY.zh-TW.md)

### QRTR 公告延遲與錯用舊模組

7.4 的遠端 HELLO 可能先於本機 HELLO 到達，本機第一個服務公告被 gate 以 `-EAGAIN` 拒絕，清單未重新公告。一些失敗開機約 40 秒數據機崩潰，Wi-Fi 要 107～153 秒才出現。早期 delayed retry 是定位用試驗。第一次只重編模組時，`M=` 輸出在 source tree，實際 boot 卻從 `O=` 封裝了舊模組。先核對封裝符號、簽章及 ramdisk 後才取得有效對照。

撤掉本地 retry 和 modem 輪詢，改用 Joonhoe Kim 的本機 HELLO 送出後重新公告方案。後續開機有 Wi-Fi 約 21～27 秒關聯的對照。仍缺 errno 或目的節點的偶發公告訊息保留，不能推成同一問題。QRTR 枚舉與行動通訊功能各有驗收。[公開 QRTR 提交][qrtr] · [上游修法][qrtr-upstream]

### GLINK 冷開 panic

14-r11／p61-r3 冷開在 SMEM IRQ 的 GLINK RX wake 擷取 Oops。將 PC/offset 對齊實際 build，定位到 `ept.rpdev` 未建立即取用。p61-r4 採作者 v2 第 1/2 份補丁，將 endpoint 存取限於正確 callback／鎖範圍並使用 endpoint device 的 hard-wake 介面，不包含第二份 rpmsg-char 改動。先以舊 SD rootfs 配對新核心隔離原因，再測整合版。暖開、冷開、GLINK／QRTR 讀回與 RTC 恢復未再出現同一 panic。p61-r5 沿用該行為並新增 BTF 建置設定。[公開修法][glink] · [作者 v2][glink-upstream]

## WCD934x、雙喇叭與 SlimBus

| 現象或問題 | 根因、修法與實機結果 |
| --- | --- |
| 3.5 mm 插拔判斷不一致 | MBHC conversion result／status 為即時值，regmap 快取可能讓讀值停在先前狀態。改為相關暫存器不快取，以 ASUS ADC 門檻判斷。7.4 已實測插拔、左右聲道及 Apple 四節耳麥播放；耳麥收音及線控另驗。 [MBHC][mbhc] · [門檻][threshold] |
| PCM 顯示播放，雙喇叭無聲 | 確認雙 TFA9874、保持各自校正保護，核對 QUAT MI2S 實體路由。SD0 對照三段無聲；原廠 SD1 配 48 kHz／24-bit PCM／32-bit 時槽，左、右、雙聲道實際出聲。加入各聲道 widget 與 ASUS UCM。Re25 校正 readback 保留，不能用 PCM 狀態代替人工聽測。 [喇叭整合][speaker] · [板級 profile][profile] |
| 功放韌體或 IRQ 超過 component 生命週期 | 最後才發布初始化完成；移除前收束 IRQ、work 及韌體 callback，並處理無法排入韌體 request 的失敗。MTP 保留校正讀回，阻止改寫。 [TFA 初始化][tfa] · [IRQ 生命週期][tfa-irq] |
| SlimBus 重綁或 DSP DOWN 出錯 | 重複 QMI UP、client remove 及 DSP DOWN 涉及 callback、工作與 DMA。讓 clients 拆卸期間 bus 仍可用，序列化 teardown，清完 callback/DMA 後釋放，且只有成功註冊的 bus 才 unregister。WCD934x 先移除子裝置再斷電，bus down 釋放 regmap／IRQ；清掉 DAPM route cache。#40 有 cache lookup Oops；#41 回歸無 Oops 卻沒有 ALSA jack；#42 補卡片重綁初始狀態，驗收要看控制項和 PCM。 [SlimBus][slim] · [DAPM][dapm] · [重綁][card] |
| TX11 路由未證實 | 已核對 sidetone 與 TX9/10/13。替代 decimator 的 TX11 只錄固定值，TX13 對照會變動，撤回臆測接線。內建 mic 走 ADC1 → DEC0 → TX0 → SLIMBUS_0_TX，40 秒錄音另有實測。原廠程式有回授端點，尚未證明本機物理 VI 及正確 HAL 設定，保留兩條 TX11 mux 警告。 [ADC 路由][adc] · [TX11 回撤][tx11] |

## 感測、儲存及其他診斷

- **光學感測**。CM36656 需要等待安定時間，TCS3400 清 AEN 後等積分及新 AVALID，再讀新樣本。遮光、距離與色卡有 raw 實測。照度校準和完整接近事件尚待整合。動作感測走另一條 SSC 路徑，將加速度資訊提供給 Xfce 旋轉。 [光學補丁][optical] · [硬體支援](../HARDWARE.md)
- **內建 microSD 和 UFS**。早期 microSD 插卡極性錯誤，DTS 更正後完成插拔讀取測試。UFS 依原廠／實機確認板級電源，描述 always-on S4 的 VCCQ2。內部 userdata 的 loop 時序及 ext2 `/boot` 的 fsck 是另一層；卸載後用標準檢查工具。基本功能、資料比對和整碟壓測分開。 [UFS 電源][ufs] · [開機與擴容](BOOT-SERVICES.zh-TW.md#開機與安裝)
- **GPU 電源與 IPA 診斷**。A630 GMU 已管理電源域，舊 regulator 查找適用於較早 GPU。用 family 判斷保留 legacy 路徑，A630 跳過重複查找。IPA v3.5.1 的命令 TRE 數調整為有效 ring 大小。這些是 probe 與 ring 診斷修正，與能否從 early initramfs 載入 ZAP、以及行動數據實測分開。 [核心補丁 0023](KERNEL-PATCHSET.zh-TW.md)
- **SPMI 中斷**。arbiter 曾確認並清除沒有 Linux mapping 的 IRQ，卻未計為 handled，因而產生 parent IRQ 報告。補記已處理事件，真正未處理的中斷保留診斷。偶見 IRQ 84 仍不能靠 IRQ 號碼還原 APID 或證明同一成因。 [SPMI 補丁][spmi]
- **其他周邊界線**。保留 FT8716 shutdown 行為及板級 binding，USB、觸控和畫面恢復按版本分開驗。相機、致動器、haptics 或音訊 binding 只代表來源整合。相機成像、對焦、指紋、NFC 與行動通訊未完整驗證；另外完成 Venus 的實際硬解測試，見下節。 [硬體支援與限制](../HARDWARE.md)
## Venus 影音硬解

11 月 17 日發現 mpv 設定為空，當時預設 `hwdec=no`，一般使用者則已有 elogind ACL 可開 Venus。以 `v4l2m2m-copy` 禁止軟解回退，320×240、2560×1440 控制片和同解析度的實際影片各解 30 幀到 NV12，並讀回 `qcom-venus`／`h264_v4l2m2m`。對照未指定硬解時輸出 yuv420p。修正方式是播放器明確啟用既有 backend，無需更改核心。長時播放、其他編碼和散熱各有獨立驗證範圍。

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
