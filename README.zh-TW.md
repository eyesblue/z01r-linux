# ASUS ZenFone 5Z · Nura Linux

[English](README.md) · [安裝指南](docs/INSTALL.md) · [移植技術紀錄](docs/porting/README.zh-TW.md)

本專案為 ASUS ZenFone 5Z（ZS620KL／Z01R）提供基於 Linux 7.4 的 Nura Console 測試映像。系統啟動後可從手機的文字主控台登入，並支援螢幕鍵盤。Xfce 桌面可另行安裝。

## 下載 14-r27.2

| 檔案 | 大小 | 用途 |
| --- | ---: | --- |
| [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.2/boot.img) | 33.9 MB | 核心與開機映像 |
| [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.2/asus-z01r.img) | 996.2 MB | Nura Console 系統映像 |
| [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r27.2/SHA256SUMS) | 155 B | 映像檔的 SHA-256 校驗值 |

[GitHub 發布頁](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2) · [安裝指南](docs/INSTALL.md)

## 安裝與首次登入

安裝需要已解鎖 bootloader 的 ZenFone 5Z、USB 資料線，以及電腦上的 Android Fastboot。安裝會清除手機內部 `userdata` 的所有資料。請先備份，並依照安裝指南核對映像及裝置型號。

首次登入的帳號為 **`user`**，初始密碼為 **`00000000`**（八個數字 0）。登入後可執行 `passwd` 更改密碼。

## 硬體支援

| 類別 | 已驗證功能 |
| --- | --- |
| USB 2.0 OTG | 直連鍵鼠和隨身碟、手機供電及外供電 Hub、讀卡機、資料讀寫校驗、RTL8153 有線網路。接回電腦後恢復充電及 USB SSH。 |
| 充電與溫度保護 | PMI8998 硬體與軟體 JEITA，實機 Fuel Gauge 中斷停充與恢復，USB-C 接頭軟體故障保護，以及 CPU 實際負載降頻。 |
| 顯示與儲存 | 觸控、螢幕鍵盤、選裝 Xfce 四向旋轉，內部 UFS 與獨立 microSD 開機。 |
| 網路及影音 | Wi-Fi、USB ECM／ACM、藍牙輸入及 A2DP、內建喇叭和麥克風、3.5 mm 播放、Adreno 圖形與 Venus H.264 硬解。 |
| 感測及喚醒 | 動作與光學 raw 讀值、電源／音量鍵，以及已測的 RTC、電源鍵、USB Hub 休眠喚醒。 |

相機、指紋辨識、通話、行動數據及 GNSS 尚未提供可用的操作流程。依各硬體項目的實測版本判讀。[硬體驗收表](docs/HARDWARE.md) · [OTG、電池溫控與測試條件](docs/porting/USB-POWER.zh-TW.md)

## 開發文件

- [使用 pmbootstrap 建置 Nura Console](docs/BUILD-R27.md) · [Nura 套件配方](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27)
- [核心原始碼](https://github.com/eyesblue/z01r-linux/tree/z01r/integration) · [核心建置](docs/RELEASE.md) · [完整移植歷程](docs/porting/HISTORY.zh-TW.md) · [移植問題與使用者空間套件](docs/porting/README.zh-TW.md) · [補丁來源](docs/PATCHES.md)
- [AI 技術交接](docs/porting/AI-HANDOFF.md)
