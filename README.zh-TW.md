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
| 顯示與輸入 | 內建螢幕、觸控、螢幕鍵盤與選裝 Xfce |
| 網路與 USB | Wi-Fi、USB 2.0 資料傳輸、USB 網路及 USB 串列主控台 |
| 音訊與藍牙 | 內建喇叭和麥克風、3.5 mm 耳機播放、藍牙鍵鼠及耳機播放 |

相機、指紋辨識、通話、行動數據及 GNSS 尚未提供可用的操作流程。各項測試版本與限制見[硬體支援](docs/HARDWARE.md)。

## 開發文件

- [使用 pmbootstrap 建置 Nura Console](docs/BUILD-R27.md) · [Nura 套件配方](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27)
- [核心原始碼](https://github.com/eyesblue/z01r-linux/tree/z01r/integration) · [核心建置](docs/RELEASE.md) · [移植問題與使用者空間套件](docs/porting/README.zh-TW.md) · [補丁來源](docs/PATCHES.md)
