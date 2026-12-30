# ZenFone 5Z 移植技術紀錄

[English](README.md) · [專案中文首頁](../../README.zh-TW.md) · [安裝指南](../INSTALL.md)

本紀錄涵蓋 ASUS ZenFone 5Z（ZS620KL／Z01R）從最早的 SDM845 開機，到 p61-r5 核心及 Nura Console 14-r27.2 公開映像。各章交代已觀測症狀、證據支持的根因、修法、實際測試與尚待確認事項。硬體功能、試驗、採用修正及實測發布可能出現在不同版本。

[完整移植時間線](HISTORY.zh-TW.md) 從第一次 Android header／DTBO 開機測試追到公開映像，交代根因修正、撤回支線和各輪實機條件。

## 技術章節

| 章節 | 內容 |
| --- | --- |
| [使用者空間套件與相依](PACKAGES.zh-TW.md) | 全部 11 份變更的配方，其中 10 份屬使用者空間或 early boot；共用套件、相依、服務 hooks、簽章及發布。 |
| [開機、主控台與桌面](BOOT-SERVICES.zh-TW.md) | Android 開機格式、UUID、loop、ext4 擴容、模組索引、A/B 成功標記、時鐘、getty、BuffyBoard、Xfce 與關機。 |
| [韌體、網路與多媒體服務](CONNECTIVITY.zh-TW.md) | WLAN 校正與 MAC、SSH、USB 網路、Polkit、Bluetooth、PipeWire/ALSA、SSC 及 Qualcomm 共用服務。 |
| [顯示、USB-C、充電與休眠](KERNEL-DISPLAY-USB.zh-TW.md) | DPU 交接、DSI runtime PM、時鐘候選、GEN1 Type-C、充電保護與實機測試範圍。 |
| [核心通訊、音訊、感測與儲存](KERNEL-IO.zh-TW.md) | WCN3990、QRTR、GLINK、雙喇叭、耳機偵測、SlimBus、光學、microSD、UFS 和 SPMI。 |
| [OTG、電池與溫控](USB-POWER.zh-TW.md) | Hub 三種接法、#35/#43/#48 回歸、USB-C 故障測試、JEITA、Fuel Gauge 斷線、SoC 降頻與實機界線。 |
| [核心補丁清單](KERNEL-PATCHSET.zh-TW.md) | 26 份 p61-r5 配方補丁，逐份連結到來源檔及公開基底。 |
| [7.4 驅動檢查與修正](CONCURRENCY-AUDIT.zh-TW.md) | 手機用到的驅動逐一檢查並行、錯誤處理與硬體參數，收在 7.4.0-r31／14-r112，附實測結果與已知問題。 |
| [7.4.0-r31 核心提交清單](KERNEL-COMMITS-R31.md) | 這次檢查的 320 個提交，依子系統分組。 |

## 階段、問題及更正

| 階段 | 問題、修法與驗證 |
| --- | --- |
| 7.1 開發分支初次開機 | mkbootimg 缺 Android header 的 offsets；此機需要 DTB 附於核心，舊 Android DTBO overlay 與 mainline 描述不相容。補 deviceinfo 與 ramoops／pstore 診斷路徑。早期 DTBO 隔離是診斷試驗，現行安裝使用公開 A 槽流程。 |
| 完整 Nura 使用者空間 | 內部 UFS 路徑的 GPT 要用 4 KiB 邏輯扇區。修正後可進 OpenRC。字元 Console 及 pstore 幫助釐清有開機圖示卻無登入輸出的情形。補 built-in `uinput`、螢幕鍵盤服務、zram 與 nftables。USB UDC 登錄後仍需 configfs ECM 設定才能上線。 |
| 早期周邊及輸入 | 先拉通 Qualcomm remoteproc 及 WLAN 服務，再定位 wiphy 已建立後的 crash。早期 Bluetooth 滑鼠可配對，但輸入是否到應用程式還須檢查 UHID、evdev 與程式是否重新開啟 fd。microSD 修正插卡偵測極性；預插卡又幫助重現獨立的 loop 等待競態。 |
| 早期警告與電源 | Android 留下的 persistent RAM 由不同 ECC 佈局解讀，造成重複的 ramoops header 警告。移除不相容的 ECC 設定並保留 pstore。early udev 模組、ext2 檢查與 RTC 寫入被拒各自定位。整機 s2idle 的實測晚於早期顯示息屏。 |
| 7.4 板級整合 | 恢復可開機的板級 DTB 後，定位 DPU 遺留掃描與舊 IOMMU 位址衝突。依序修正顯示交接、USB/充電保護、音訊與輸入。證據或回歸不完整的 clock/OPP 及部分 Type-C 策略候選未進發布。 |
| p61-r3 → r4 → r5 | 先核對實際 boot 和模組，再定位實機 GLINK Oops。r4 改採作者 RX wake v2，r5 保留該程式並開啟核心與模組 BTF，供 systemd 限制機制使用。 |
| Nura Console 14-r16 至 r27 | 補 systemd 相依，分開處理 tty1 啟動順序及登入提示重印，將 ACM 終端交給 agetty，加上 A/B 保護，整合 Plymouth/LightDM 與 Xfce。Adreno、ALSA、觸控和休眠依個別版本重新驗收。 |
| 公開 14-r27 至 14-r27.2 | 14-r27 驗證實體 A 槽首開、冷開、USB SSH。14-r27.1 的手機端 Fastboot、更新索引走 microSD 實測。14-r27.2 查核重包帳密、檔案系統、映像配對和公開 SHA-256，尚待另刷一次實機。 |

## 已驗收與後續測試

OTG、接頭軟體保護、電池感測異常停充、CPU 實際負載與特定 GPU 溫度模擬均有驗收。Venus 也有實機 1440p H.264 硬解。歷史版本的紀錄保留在硬體表。

建置、合成故障測試、上游人審、RAM／SD 開機與實體內部安裝各有證據。已測結果尚未涵蓋所有面板交接、Hub 休眠、實體充電故障、長時間關機及 watchdog 實際重啟。相機、完整行動網路、指紋、NFC、GNSS、耳麥收音仍待功能驗收。[硬體支援](../HARDWARE.md) · [較早的中文詳細紀錄](../PORTING.md) · [公開提交索引](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv)
