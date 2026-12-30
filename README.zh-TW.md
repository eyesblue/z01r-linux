# ASUS ZenFone 5Z · Nura Linux

> [!WARNING]
> 這是測試用映像，系統可能存在錯誤。下載或刷機前請確認你了解操作與風險，並先備份資料。刷寫會清除手機內部 `userdata`。使用本映像造成的任何損失，專案作者概不負責。

[English](README.md)

本專案為 ASUS ZenFone 5Z（ZS620KL／Z01R）提供基於 Linux 7.4 的 Nura Console 測試映像。系統啟動後可從手機的文字主控台登入，並支援螢幕鍵盤。Xfce 桌面可另行安裝。

## 目錄

- **下載與安裝** · [下載 14-r112](#下載-14-r112) · [安裝與首次登入](#安裝與首次登入) · [選擇性安裝套件](#選擇性安裝套件)（[安裝方法](#安裝方法)） · [完整安裝指南](docs/INSTALL.md)
- **硬體支援與實測** · [硬體支援摘要](#硬體支援) · [各版本硬體驗收](docs/HARDWARE.md) · [USB OTG、充電與溫控](docs/porting/USB-POWER.zh-TW.md)
- **移植歷程** · [完整時間線](docs/porting/HISTORY.zh-TW.md) · [依子系統查閱技術章節](docs/porting/README.zh-TW.md) · [使用者空間套件與相依](docs/porting/PACKAGES.zh-TW.md)
- **建置與原始碼** · [使用 pmbootstrap 建置](docs/BUILD.md) · [Nura 套件配方](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports) · [核心原始碼](https://github.com/eyesblue/z01r-linux/tree/z01r/linux-7.4) · [核心補丁清單](docs/porting/KERNEL-PATCHSET.zh-TW.md)
- **技術參考** · [核心建置與來源](docs/RELEASE.md) · [補丁來源](docs/PATCHES.md) · [AI 技術交接](docs/porting/AI-HANDOFF.md)

## 下載 14-r112

| 檔案 | 大小 | 用途 |
| --- | ---: | --- |
| [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/boot.img) | 34.0 MB | 核心與開機映像 |
| [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/asus-z01r.img) | 996.6 MB | Nura Console 系統映像 |
| [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/SHA256SUMS) | 155 B | 映像檔的 SHA-256 校驗值 |

[GitHub 發布頁](https://github.com/eyesblue/z01r-linux/releases/tag/14-r112) · [安裝指南](docs/INSTALL.md)

> [!IMPORTANT]
> **14-r112：USB-C 充電、音訊與驅動全面檢查。** 收到或送出 PD 硬重置後會自己恢復充電；接上 hub 電源時不再偶爾停在 500 mA；冷開機後不再偶爾沒有聲音；有線耳機插上自動切換、左右一樣大聲，有線耳麥可以收音。震動馬達、閃光燈與電池充電電壓改用 ASUS 原廠值，電池用得越久、充電電壓越低；電量耗盡時會正常關機。這次把手機用到的驅動逐一檢查，核心多了 320 個提交，見[驅動檢查紀錄](docs/porting/CONCURRENCY-AUDIT.zh-TW.md)。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可。
>
> **14-r81 起：修正 Venus 編碼器與熱點 DNS。** 硬體影片編碼器閒置超過 2 秒後再停止或關閉，不會再讓 Venus 當掉到重開機（例如遠端桌面在靜止畫面時斷線）。手機分享的 Wi-Fi 熱點改由 systemd-resolved 回答 DNS，上游 DNS 拒絕 DNSSEC 查詢時，使用 systemd-resolved 的 Linux 客戶端也能查到網域名稱。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可。
>
> **14-r78 起：Linux 7.4 正式版。** 核心從 7.4-rc1 快照換成正式發布的 Linux 7.4（sdm845-linus），Z01R 的所有修正都已帶過來，並開啟 nftables 的 `redirect`。裝置套件另外讓 Wi-Fi 防火牆放行 mDNS（`.local` 名稱），按電源鍵會關閉面板、之後還原亮度，USB 串列主控台也會設定 `TERM`。配方併入到 2026-12-21 為止的官方 pmaports，`postmarketos-mkinitfs` 2.12.2-r2 在 `/usr/lib/firmware` 的韌體變動時也會重建 initramfs。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可。
>
> **14-r75 起：登入畫面再次顯示「Welcome to Nura!」**，網路變動時也不會重複出現登入提示；開機程式套件併入上游 3.12.9。
>
> **14-r73 起：修正 USB-C hub、有線網路與喇叭音量。** 先插手機、後接 hub 電源時不再反覆斷線；拔掉 USB 線後手機會正確知道；USB 有線網卡能取得 IPv4；喇叭不再過小聲；關螢幕時面板會真正關閉。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可。[說明](docs/HARDWARE.md#14-r73-修正的問題usb-c-hub拔線偵測有線網路喇叭與螢幕)。大量傳輸時請接上 hub 的電源。
>
> **14-r69 起：USB 網路改用 NCM，Mac 睡過之後會自己恢復。** Windows 10 要[手動指定一次 NCM 驅動](docs/HARDWARE.md#14-r69-起-usb-網路預設用-ncm)。
>
> **14-r68 起：硬體影片編碼可用，充電更快、更不熱**：核心 p61-r33 修正 Venus H.264 硬體編碼器；舊核心一幀都編不出來，結束時還會讓整支手機卡死。原因、現象與使用注意（輸入只能是 NV12、需在 `video` 群組）見[硬體文件](docs/HARDWARE.md#venus-硬體編碼器一幀都編不出來結束時讓整支手機卡死14-r68-已修正)。14-r58 起核心也會向 USB PD 充電頭要求 9 V，接電腦充電不再停在 500 mA；電池溫控改為分段降低充電電流，48°C 才停充，停充時 USB 仍供電給手機。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可。說明見 [USB 與充電](docs/porting/USB-POWER.zh-TW.md#使用者空間電池溫度保護14-r58)。
>
> **14-r52 以前的手機請升級到 14-r53 或更新版本**：舊版待機時每天會寫入快閃記憶體約 5.5 GB（系統日誌被核心大頁放大上千倍），14-r53 改成日誌只存記憶體。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可，不必重刷。原因與檢查方法見[硬體文件](docs/HARDWARE.md#14-r52-以前的問題待機時每天寫入快閃記憶體約-55-gb14-r53-已修正)。

## 安裝與首次登入

安裝需要已解鎖 bootloader 的 ZenFone 5Z、USB 資料線，以及電腦上的 Android Fastboot。安裝會清除手機內部 `userdata` 的所有資料。請先備份，並依照安裝指南核對映像及裝置型號。

**進入 Fastboot**：系統執行中時，在手機 Console 或 SSH 執行 `reboot-bootloader`（14-r49 起內建，一般使用者會經 sudo 詢問密碼；舊版請用完整指令 `sudo systemctl reboot --reboot-argument=bootloader`）。手機關機時，按住電源鍵與音量增加鍵。之後在電腦上執行 `fastboot devices -l` 確認已連線。手機端的指令刻意不叫 `fastboot`，以免和電腦端 Android 工具的 `fastboot` 同名。

**連上 Wi-Fi**：執行 `nmtui`，不需要 sudo。14-r49 起，`netdev` 群組（預設帳號已在其中）從手機 Console、SSH 或 USB 串列登入都能管理網路。要固定 IP 時，IPv4 設定要改成「手動」（Manual），只填位址但保留「自動」會同時再拿到一個 DHCP 位址。

首次登入的帳號為 **`user`**，初始密碼為 **`00000000`**（八個數字 0）。登入後可執行 `passwd` 更改密碼。

## 選擇性安裝套件

映像開機後進入 Nura Console，下列套件都是選裝。標示 `@z01r` 的套件來自本專案在 GitHub Pages 上的簽章套件庫，其餘來自 Nura 和 Alpine 套件庫。

### 安裝方法

在手機的終端機（Nura Console、SSH 或 Xfce 的終端機）依序執行：

1. **連上網路。** Wi-Fi 用 `nmcli device wifi connect "<SSID>" --ask`，或接 USB 網路。用 `ping -c 3 eyesblue.github.io` 確認連得到。
2. **確認信任本專案的簽章金鑰。** 這一步只要做一次。先檢查：`ls /etc/apk/keys/pmos@local-6b100e92.rsa.pub`。如果檔案不存在，執行：
   ```sh
   sudo wget -O /etc/apk/keys/pmos@local-6b100e92.rsa.pub https://eyesblue.github.io/z01r-linux/apk/pmos@local-6b100e92.rsa.pub
   ```
3. **確認已加入 `@z01r` 套件庫。** 這一步也只要做一次。14-r112 映像已寫在 `/etc/apk/repositories.d/z01r.list`。`grep -rs @z01r /etc/apk/repositories /etc/apk/repositories.d` 沒有輸出時，執行：
   ```sh
   sudo mkdir -p /etc/apk/repositories.d
   echo "@z01r https://eyesblue.github.io/z01r-linux/apk" | sudo tee /etc/apk/repositories.d/z01r.list
   ```
4. **更新索引。** 執行 `sudo apk update`。輸出應包含 `eyesblue.github.io/z01r-linux/apk`，而且不能出現 `UNTRUSTED signature`。
5. **安裝。** 用下表的指令，例如 `sudo apk add device-asus-z01r-board-profile-xfce4@z01r`。套件名稱後的 `@z01r` 不能省略，否則 apk 會說找不到套件。
6. **確認與移除。** 用 `apk info -v <套件名稱>` 查看已安裝的版本，用 `sudo apk del <套件名稱>` 移除，不必加 `@z01r`。核心和裝置套件安裝後要重開機才會生效。

日後要更新全部套件，連上網路後執行 `sudo apk update && sudo apk upgrade`。

### 套件一覽

| 套件 | 功能 | 安裝指令 |
| --- | --- | --- |
| Xfce 桌面：`postmarketos-ui-xfce4`、`xf86-input-libinput` | 以 Xorg 和 LightDM 執行的 Xfce 桌面。一定要裝 `xf86-input-libinput`，否則登入畫面的觸控沒有反應。安裝後執行 `sudo systemctl set-default graphical.target` 再重開；要回到文字主控台時改設 `multi-user.target`。 | `sudo apk add postmarketos-ui-xfce4 xf86-input-libinput` |
| `device-asus-z01r-board-profile-xfce4`（`@z01r`，1-r7） | 讓觸控對齊 Xfce 的畫面方向。`z01r-xfce-touch-rotation.py` 監聽 RandR 事件，畫面一旋轉（例如在 Xfce「顯示」設定裡改方向）就用 `xinput map-to-output` 重新對應觸控。依加速度計自動轉向是選用功能，預設關閉：在手機畫面上的 Xfce 終端機執行 `z01r-autorotate on` 開啟（之後登入也會保持），`z01r-autorotate off` 關閉並停在目前方向，`z01r-autorotate status` 查看狀態。從 SSH 執行 `on` 只會存下設定，因為 iio-sensor-proxy 只讓手機畫面上的工作階段讀加速度計。1-r4 以前自動轉向一律開啟。 | `sudo apk add device-asus-z01r-board-profile-xfce4@z01r` |
| `firefox-v4l2-z01r`（`@z01r`，9.1-r0） | 讓 Firefox 用 Venus 硬體解碼 H.264 和 VP9（YouTube 最高 4K60）。需要先有桌面。從選單開啟「Firefox（影片硬體解碼）」或執行 `firefox-v4l2`；原本的 Firefox 不受影響，兩者共用同一個設定檔，切換前請先關閉 Firefox。解碼約用 0.1 顆 CPU 核心，軟體解碼約 2 顆；網頁和畫面合成仍會用到 CPU，60 fps 影片會有部分掉格。4K60 已到解碼器上限，建議用 1440p。晶片不支援 AV1 硬解，所以停用 AV1。[運作方式](docs/porting/PACKAGES.zh-TW.md#firefox-硬體解碼) | `sudo apk add firefox-v4l2-z01r@z01r` |
| `swclock-offset`、`swclock-offset-systemd`、`swclock-offset-z01r`（`@z01r`，0.3.0-r2） | 重開機後保留系統時間。Z01R 的 RTC 無法寫入，所以改存與 RTC 的差值，開機早期還原，之後再由 NTP 校正。14-r58 映像已預裝；從 `device-asus-z01r-systemd` 14-r42 起，這三個套件會隨裝置套件自動安裝並啟用，舊的 `z01r-persistent-time` 服務同時移除，不必另外安裝。 | 升級到 14-r42 即自動帶入：`sudo apk upgrade` |
| 核心與裝置更新：`linux-asus-z01r`、`device-asus-z01r`（`@z01r`） | 比映像更新的核心與裝置套件，目前是 7.4.0-r31 和 14-r112。安裝時會改寫開機分割區，請接著電源，完成後重開機。[更新內容](docs/porting/PACKAGES.zh-TW.md) | `sudo apk upgrade` |

## 硬體支援

| 類別 | 已驗證功能 |
| --- | --- |
| USB 2.0 OTG | 直連鍵鼠和隨身碟、手機供電及外供電 Hub、讀卡機、資料讀寫校驗、RTL8153 有線網路。接回電腦後恢復充電及 USB SSH。 |
| 充電與溫度保護 | PMI8998 硬體與軟體 JEITA，實機 Fuel Gauge 中斷停充與恢復，USB-C 接頭軟體故障保護，以及 CPU 實際負載降頻。 |
| 顯示與儲存 | 觸控、螢幕鍵盤、選裝 Xfce 四向旋轉，內部 UFS 與獨立 microSD 開機。 |
| 網路及影音 | Wi-Fi、USB NCM（可改 ECM）／ACM、藍牙輸入及 A2DP、內建喇叭和麥克風、3.5 mm 播放與耳麥收音、Adreno 圖形與 Venus H.264 硬解。 |
| 感測及喚醒 | 動作與光學 raw 讀值、電源／音量鍵，以及已測的 RTC、電源鍵、USB Hub 休眠喚醒。 |

相機、指紋辨識、通話、行動數據及 GNSS 尚未提供可用的操作流程。各項功能可依硬體驗收章節查閱測試版本與條件。
