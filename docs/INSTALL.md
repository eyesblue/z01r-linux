# 安裝指南 · ASUS ZenFone 5Z

[English](INSTALL.en.md) · [專案首頁](../README.zh-TW.md)

本指南適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）。下列步驟會將 Nura Console 14-r112 安裝至手機內部儲存空間，並由 A 槽啟動。

> [!WARNING]
> 安裝測試映像會清除手機內部 `userdata` 的所有資料。開始前請備份資料並確認 bootloader 已解鎖。

## 1. 下載與校驗

下載同一個版本的三個檔案，並將它們存放在電腦上的同一個目錄。

- [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/boot.img)
- [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/asus-z01r.img)
- [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/SHA256SUMS)

在該目錄執行適用於電腦作業系統的指令。兩個映像都應顯示 `OK`。

- Linux 使用 `sha256sum -c SHA256SUMS`
- macOS 使用 `shasum -a 256 -c SHA256SUMS`

## 2. Fastboot 安裝

先在電腦安裝 Android Platform-Tools。[Android Platform-Tools](https://developer.android.com/tools/releases/platform-tools)

按住手機的電源鍵與音量增加鍵，直到畫面顯示 Fastboot 模式，再以 USB 資料線連接電腦。[ASUS 的 ZenFone 5Z Fastboot 說明](https://www.asus.com/in/content/android-q-beta/)

以下電腦端指令適用於 Linux 或 macOS 終端機。先執行 `fastboot devices -l`，再將 `serial` 設為清單中這支手機的序號。

```sh
fastboot devices -l
serial='填入這支手機的 Fastboot 序號'
fastboot -s "$serial" getvar serialno
fastboot -s "$serial" getvar product
fastboot -s "$serial" getvar current-slot
fastboot -s "$serial" getvar slot-unbootable:a
```

開始寫入前，請確認序號相符、型號回報 `ZS620KL`、目前槽位回報 `a`，且 `slot-unbootable:a` 回報 `no`。若任一項不符，請停止安裝。

在下載資料夾執行以下指令。這一步會清除 `userdata`，並將兩個映像寫入手機。

```sh
fastboot -s "$serial" erase userdata &&
fastboot -s "$serial" -S 32M flash userdata asus-z01r.img &&
fastboot -s "$serial" flash boot_a boot.img &&
fastboot -s "$serial" reboot
```

## 3. 完成 A 槽安裝

### 首次登入

開機進入文字主控台後，使用螢幕鍵盤輸入帳號 **`user`**，初始密碼 **`00000000`**（八個數字 0）。主控台會隱藏密碼輸入，輸入完成後按 Enter。登入後可執行 `passwd` 更改密碼。

### USB 網路登入

手機及電腦可以經 USB 網路連線。在手機 Console 或 USB 串列主控台先讀出 SSH 主機金鑰指紋。

```sh
ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub
```

在電腦執行 `ssh user@172.16.42.1`。確認顯示的是同一個指紋後再接受，並以手機目前的密碼登入。

### 確認開機槽

在再次重新啟動手機前，請在手機主控台或 USB SSH 工作階段執行下列檢查。

```sh
cat /proc/cmdline
sudo qbootctl
findmnt -no SOURCE,FSTYPE,UUID /
findmnt -no SOURCE,FSTYPE,UUID /boot
systemctl is-active multi-user.target
```

確認序號相符、命令列有 `androidboot.slot_suffix=_a`，且 `qbootctl` 顯示目前和作用中的槽位都是 A。根檔案系統應為內部 `userdata` 上的 `/dev/loopNp2`（ext4，UUID `4c83f205-183a-48e6-affe-f68b00a287cb`），`/boot` 應為同一組的 `/dev/loopNp1`（ext2，UUID `1676a854-7148-477c-83ed-b3b73cdb5da6`）。要查 loop 裝置對應的分割區，可用 `sudo losetup -l`。系統目標應顯示 `active`。

用下列指令讀回實體 `boot_a`，將結果和下載的 `SHA256SUMS` 裡 `boot.img` 的雜湊核對。

```sh
sudo head -c 33955840 /dev/disk/by-partlabel/boot_a | sha256sum
```

以上核對通過後，執行 `sudo qbootctl -n a`。如果顯示 A 槽尚未標記成功，執行以下指令後再次確認。

```sh
sudo install -m 0600 /dev/null /run/z01r-installed-boot-verified &&
sudo systemctl start qbootctl.service &&
sudo qbootctl -n a
```

看到 A 槽已標記成功後，可以完整關機再按電源鍵，確認仍從 A 槽進入 Console。

## 日常使用

已驗證的 OTG 接法、電池溫度保護與 CPU 降頻，可依測試版本及條件查閱。[硬體支援](HARDWARE.md) · [OTG 與充電實測](porting/USB-POWER.zh-TW.md)

- **從手機進入 Fastboot**。在手機 Console 或 SSH 執行 `reboot-bootloader`，手機就會重開到 bootloader。一般使用者會經 sudo 執行，若要求密碼，輸入手機目前的密碼。14-r48 以前的映像沒有這個指令，請改用 `sudo systemctl reboot --reboot-argument=bootloader`。手機關機時，也可以按住電源鍵與音量增加鍵進入。接下來的 Fastboot 刷寫指令在電腦上執行。
- **連上 Wi-Fi**。執行 `nmtui`，不需要 sudo。14-r49 起，`netdev` 群組（預設帳號已在其中）從手機 Console、SSH 或 USB 串列登入都能管理網路。要固定 IP 時，在 nmtui 把 IPv4 設定改成「手動」（Manual）；只填位址但保留「自動」，網卡會同時再拿到一個 DHCP 位址。
- **暫時試開**。電腦端的 `fastboot boot boot.img` 只載入一次開機映像。它仍需要能找到配對的根檔案系統，正常重開後會回到內部槽位上的系統。microSD 測試需要獨立配對的映像。
- **日後更新 RTC 套件**。14-r112 預裝已啟用的 RTC 套件，安裝完成即可使用。未來有新版時，連上網路後先直接執行 `sudo apk update` 更新索引，再執行 `sudo apk upgrade`。三個 RTC 套件會一起從 `@z01r` 升級。[Z01R 套件索引](https://eyesblue.github.io/z01r-linux/apk/aarch64/APKINDEX.tar.gz)
- **掛載 NAS 或 Windows 分享資料夾**。用核心的 CIFS 掛載，步驟見[掛載網路芳鄰（CIFS）](#掛載網路芳鄰cifs)。

## 掛載網路芳鄰（CIFS）

NAS 或 Windows 的分享資料夾（SMB）建議用核心的 CIFS 掛載成一般目錄。核心已內建 CIFS 與 UTF-8 檔名支援（`CONFIG_CIFS=m`、`CONFIG_NLS_UTF8=m`，掛載時自動載入），不用重編核心，只要安裝 Alpine 官方的 `cifs-utils`。

### 為什麼不用 gvfs-smb

桌面檔案管理員（例如 Thunar）輸入 `smb://` 時走的是 gvfs-smb（`gvfsd-smb`）。2026-12-12 在 ZenFone 5Z 上從同一台 NAS 複製大檔，手機 Wi-Fi 為 5 GHz、80 MHz、2 個空間串流，連線速率 650 Mbit/s：

| 方式 | 讀取速度 |
| --- | --- |
| gvfs-smb（`smb://`） | 約 19～21 MB/s |
| 核心 CIFS（`mount -t cifs`） | 約 38 MB/s |

CIFS 約為 gvfs-smb 的兩倍，已接近這條 Wi-Fi 連線的實際上限。gvfs-smb 大檔讀取偏慢是上游已知問題，目前仍未修正。兩次測試沒有嚴格控制是否為同一個檔案、NAS 端有沒有快取，數字僅供比較量級。gvfs-smb 仍可用來在檔案管理員中瀏覽網路上的分享，大量讀寫建議改用 CIFS 掛載的目錄。[GNOME gvfs issue 292](https://gitlab.gnome.org/GNOME/gvfs/-/issues/292)

### 安裝與手動掛載

```sh
sudo apk add cifs-utils
sudo mkdir -p /mnt/nas
sudo mount -t cifs //192.168.1.10/share /mnt/nas \
  -o username=NAS帳號,vers=3.0,iocharset=utf8,uid=user,gid=user
```

- `//192.168.1.10/share` 換成 NAS 的位址與分享名稱，`NAS帳號` 換成 NAS 上的帳號，執行後會詢問 NAS 密碼。
- `uid=user,gid=user` 讓掛載後的檔案屬於手機帳號 `user`，不加 sudo 就能讀寫；若手機帳號不是 `user`，請改成自己的帳號。
- `iocharset=utf8` 讓中文檔名正常顯示。`vers=3.0` 指定 SMB 3.0，較舊的 NAS 若連不上，可改成 `vers=2.1`。
- 卸載：`sudo umount /mnt/nas`。手動掛載在重開機後就會消失。

### 開機後自動掛載

1. 建立只有 root 能讀的憑證檔，避免 NAS 密碼出現在 `/etc/fstab` 或指令紀錄中：

   ```sh
   sudo mkdir -p /etc/samba
   sudo install -m 0600 -o root -g root /dev/null /etc/samba/nas.cred
   sudo vi /etc/samba/nas.cred
   ```

   內容兩行：

   ```
   username=NAS帳號
   password=NAS密碼
   ```

2. 在 `/etc/fstab` 加一行（整行不換行）：

   ```
   //192.168.1.10/share  /mnt/nas  cifs  credentials=/etc/samba/nas.cred,vers=3.0,iocharset=utf8,uid=user,gid=user,_netdev,nofail,x-systemd.automount,x-systemd.idle-timeout=10min  0  0
   ```

3. 套用設定，不用重開機：

   ```sh
   sudo systemctl daemon-reload
   sudo systemctl start mnt-nas.automount
   ls /mnt/nas
   ```

各選項的作用：

- `x-systemd.automount`：開機時只建立掛載點，第一次讀取 `/mnt/nas` 時才實際連到 NAS。Wi-Fi 還沒連上時開機不會卡住。
- `x-systemd.idle-timeout=10min`：閒置 10 分鐘後自動卸載，下次讀取時再重新掛上。
- `nofail`：NAS 關機或不在同一個網路時，開機照常完成，不會進入緊急模式。
- `_netdev`：標示這是網路檔案系統，要等網路就緒後才掛載。

驗證範圍：14-r51 上已實測手動掛載（上表的 38 MB/s 即為此方式），也用暫存的 fstab 確認這一行會產生 `mnt-nas.automount`，開機時由 `remote-fs.target` 帶起（該 target 預設已啟用）。2026-12-16 在 14-r69 上實測完整流程：重開機後第一次存取時，透過憑證檔自動掛上同一台 NAS 的兩個分享（閒置逾時設 600 秒）。

## 已知問題與解法

### 用本地 apk 檔安裝時 msm-firmware-loader 衝突

- **訊息**：用 `sudo apk add ./xxx.apk` 安裝本地套件檔時出現 `ERROR: unable to select packages`，並列出 `msm-firmware-loader-1.9.0-r2: breaks: device-asus-z01r-systemd-…[msm-firmware-loader>=1.10.0-r1]`。
- **原因**：14-r75 以前的映像在 `/etc/apk/world` 把 `msm-firmware-loader` 標成 `@z01r`，而 `@z01r` 套件庫只有已停用的 1.9.0-r2 分支版。一般的 `sudo apk update && sudo apk upgrade` 不受影響（2026-12-22 在乾淨的 14-r75 映像上以 apk-tools 3.0.12 實測可直接升到 14-r78）；只在開發手機用本地檔案安裝時遇過。14-r78 映像不再替它加標籤。
- **解法**：執行 `sudo apk add msm-firmware-loader` 拿掉標籤（不會更換檔案），再重新安裝。

### 手機上輸入 `fastboot` 顯示「not found」

- **訊息**：`ash: line 0: fastboot: not found`（14-r48 實測）。
- **原因**：14-r27.1 把手機端的 `fastboot` 短指令直接放進映像，沒有放進套件。14-r42 起映像改由套件產生，這個指令就消失了，但文件仍寫著它。另外，`fastboot` 和電腦端 Android 工具（android-tools）的 `fastboot` 同名，在手機上安裝 android-tools 時會檔名衝突，也容易混淆。
- **解法**：14-r49 的 `device-asus-z01r-systemd` 內建 `/usr/bin/reboot-bootloader`，執行 `systemctl --reboot-argument=bootloader reboot`，一般使用者自動經 sudo 執行。舊映像請用 `sudo systemctl reboot --reboot-argument=bootloader`。

### 不加 sudo 執行 nmtui，無法連上 Wi-Fi

- **訊息**：nmtui 輸入 Wi-Fi 密碼後無法連線，加 sudo 才可以。NetworkManager 日誌：`audit: op="connection-add-activate" ... result="fail" reason="Not authorized to control networking."`。`nmcli general permissions` 顯示 `org.freedesktop.NetworkManager.network-control` 為 `auth`。
- **原因**：NetworkManager 預設的 polkit 規則只讓本機座位上作用中的登入控制網路。SSH 與 USB 串列（`ttyGS0`）登入沒有座位，需要互動授權，而 nmtui 沒有 polkit 認證代理，於是直接失敗。postmarketOS 只放行修改系統連線設定，所以設定存得進去，啟用連線卻被拒。
- **解法**：14-r49 的 `device-asus-z01r` 安裝 `/usr/share/polkit-1/rules.d/50-z01r-netdev-networkmanager.rules`，讓 `netdev` 群組成員從任何登入都能管理 NetworkManager。這表示 `netdev` 成員經 SSH 也能改網路設定；不想要的帳號請移出 `netdev`。14-r48 可手動建立同內容的 `/etc/polkit-1/rules.d/50-z01r-netdev-networkmanager.rules`，或改用 `sudo nmtui`。

### 固定 IP 後網卡有兩個位址

- **現象**：在 nmtui 填了固定位址，`ip addr` 卻同時看到這個位址和一個 DHCP 位址。
- **原因**：IPv4 方式仍是「自動」。NetworkManager 會把手動位址當作額外位址，同時照常做 DHCP。
- **解法**：IPv4 方式改成「手動」，或執行 `sudo nmcli connection modify <連線名稱> ipv4.method manual` 後重新啟用連線。

## 版本與驗證範圍

| 版本 | 已完成的驗證 |
| --- | --- |
| 14-r49 | 與 14-r48 相同的核心，裝置套件新增 `reboot-bootloader` 與 `netdev` 群組的 NetworkManager polkit 規則（見[已知問題與解法](#已知問題與解法)）。離線核對項目同 14-r48，另確認映像內有這兩個檔案、預設帳號在 `netdev` 群組。2026-12-09 已在 ZenFone 5Z 內部 A 槽刷寫：經 USB SSH 以 `user`／`00000000` 登入，`boot_a` 讀回雜湊相符，UUID 與核心命令列一致，無失敗服務；SSH 登入的一般帳號 NetworkManager 權限為 `yes`，`nmcli` 不加 sudo 可掃描 Wi-Fi；一般帳號執行 `reboot-bootloader` 輸入密碼後進入 Fastboot，`fastboot reboot` 回到 A 槽，A 槽成功旗標保留。 |
| 14-r50 | 與 14-r49 相同的核心。裝置套件改用官方 `msm-firmware-loader` 1.10.0-r1，不再使用 1.9.0-r2 分支版（官方版已含先建立 `/run/msm-firmware-loader` 的修正，並會自行建立 `qcom/sdm845/asus-zs620kl` 韌體路徑）。離線核對項目同 14-r49，另確認映像內是官方 1.10.0-r1、其餘 17 個 `@z01r` 套件與公開索引一致。2026-12-10 在已刷 14-r49 的手機上經 `@z01r` 升級到 14-r50 後重開機：adsp、cdsp、slpi、數據機啟動，Wi-Fi 板級資料與原廠 MAC 正常，加速度計可用，無失敗服務，A 槽成功旗標保留。同日再將整套 14-r50 映像刷入內部 A 槽：經 USB SSH 以 `user`／`00000000` 登入，序號與 A 槽相符，`boot_a` 讀回雜湊相符，根與 `/boot` 的 UUID 與核心命令列一致且位於內部 `userdata`，無失敗服務；四個 remoteproc 都啟動，`qcom/sdm845/asus-zs620kl` 由 1.10.0 建立，Wi-Fi 板級資料與原廠 MAC 就位；SSH 一般帳號 NetworkManager 權限為 `yes`。標記 A 槽成功後，一般帳號執行 `reboot-bootloader` 進入 Fastboot（`current-slot: a`、`slot-successful:a: yes`），`fastboot reboot` 回到 A 槽，成功旗標保留。 |
| 14-r51 | 與 14-r50 相同的核心。USB gadget 不再宣告遠端喚醒，`bmAttributes` 由 `0xa0` 改回 configfs 與官方 postmarketOS 預設的 `0x80`（`postmarketos-initramfs-z01r` 3.12.5.1-r5、`device-asus-z01r` 14-r51）。原本手機接著睡眠中的電腦時，每個背景封包都會把電腦叫醒；改回後，電腦睡眠時核心可能記錄 `remote wakeup not configured`，說明見[硬體文件](HARDWARE.md#已知核心訊息dwc3-a600000usb-remote-wakeup-not-configured)。離線核對項目同 14-r50，另確認 initramfs 與根目錄的 `init_functions.sh` 都沒有 `0xa0`、`z01r-usb-gadget` 寫入 `0x80`。2026-12-10 在 14-r50 手機上經 `@z01r` 升級並重開機：`bmAttributes` 為 `0x80`，USB SSH 與 Wi-Fi SSH 可用，四個 remoteproc 啟動，無失敗服務，A 槽成功旗標保留。**已知問題**：電腦睡過之後，USB 網路與 USB 串列不會自己恢復，需拔插 USB 線，或從 Wi-Fi 執行 `sudo systemctl restart z01r-usb-gadget`；詳見[硬體文件](HARDWARE.md#14-r51-已知問題電腦睡眠後-usb-網路不會自己恢復)。 |
| 14-r52 | 與 14-r51 相同的核心。`device-asus-z01r-board-profile` 1-r5 的 Xfce 子套件把依加速度計自動轉向改成選用、預設關閉，用 `z01r-autorotate on`／`off`／`status` 切換；觸控仍一律對齊 Xfce 目前的畫面方向。`device-asus-z01r` 升為 14-r52 只是為了鎖定新的 board-profile 版本，Console 映像的內容與 14-r51 相同。離線核對項目同 14-r51（17 個 `@z01r` 套件與公開索引一致）。2026-12-13 在執行 14-r51 的 ZenFone 5Z 上安裝這份 recipe 的套件：觸控隨 Xfce 畫面轉成橫向後點擊位置正確；在手機畫面上的 Xfce 終端機執行 `z01r-autorotate on` 後畫面隨手機轉向，`off` 後停止；從 SSH 執行時 iio-sensor-proxy 拒絕取用加速度計（`Sensor claim not allowed`），`on` 只存下設定。映像本身尚未整個刷寫測試。14-r51 的 USB 已知問題仍然存在。 |
| 14-r53 | 與 14-r52 相同的核心。`device-asus-z01r` 14-r53 把系統日誌改成只存在記憶體（`Storage=volatile`，`/run/log/journal`，上限 32 MB，重開機清空）。核心預設的 THP `always` 讓 journald 用 mmap 開啟的日誌檔以 2 MB 大頁快取，每寫一行日誌就要寫入約 6 MB 到 UFS，待機的手機一天寫入約 5.5 GB。要查當機或開機問題時，執行 `sudo z01r-persistent-log on` 改寫到磁碟並保留到下次開機，查完用 `sudo z01r-persistent-log off` 關閉，`z01r-persistent-log status` 查看狀態。離線核對項目同 14-r52，另確認映像內有 `Storage=volatile` 設定與 `z01r-persistent-log`，且預設未開啟寫磁碟。2026-12-13 在執行 14-r52 的 ZenFone 5Z 上安裝這份 recipe 的套件：寫一行日誌的根分割區寫入從約 6.4 MB 降到和待機相同（40 秒約 0.3～0.6 MB），`journalctl` 照常可讀；`on`／`off` 切換正常，之前存在 `/var/log/journal` 的日誌仍可讀。映像本身尚未整個刷寫測試。14-r51 的 USB 已知問題仍然存在。 |
| 14-r58 | 核心 p61-r23、裝置 14-r58。核心向 USB PD 充電頭要求 9 V（原廠的 9 V／1.67 A，不要求 12 V），USB 輸入電壓範圍維持原廠的 5–9 V；BC1.2 偵測在 PD 合約成立或重跑兩次後就停止，接電腦熱插拔不再停在 500 mA；USB 輸入恢復時重新套用輸入上限；新增 `charge_control_limit`（0–3）與 `inhibit-charge`。`z01r-battery-thermal` 改為 41／43／45°C 分段把電池充電電流降到 1.5／1.0／0.5 A，48°C 停充但 USB 仍供電，CPU 降頻維持 43／45／47°C。說明見 [USB 與充電](porting/USB-POWER.zh-TW.md#使用者空間電池溫度保護14-r58)。離線核對項目同 14-r53，另確認核心版本為 p61-r23、溫控腳本使用新的充電控制。2026-12-14 在 ZenFone 5Z 上安裝這份 recipe 的套件：9 V PD 充電頭協商為 9 V、輸入上限 1650 mA；Mac 熱插拔輸入上限 3000 mA；手動設定 `charge_control_limit` 1／2／3 時電池電流 1.54／1.03／0.54 A，`inhibit-charge` 時約 0.01 A 且 USB 仍在線。映像本身尚未整個刷寫測試。14-r51 的 USB 已知問題仍然存在。 |
| 14-r68 | 核心 p61-r33、裝置 14-r68，充電部分與 14-r58 相同。修正 Venus H.264 硬體編碼器（補丁 0055）：輸出 buffer 依韌體需求配置，原本太小被韌體全部拒收、一幀都不輸出；結束標記改用真正映射的 buffer，原本的假位址 `0xdeadb000` 會讓韌體當機、引發中斷風暴而卡死整支手機；另加中斷風暴保護。說明見[硬體文件](HARDWARE.md#venus-硬體編碼器一幀都編不出來結束時讓整支手機卡死14-r68-已修正)。14-r59～14-r67 與 p61-r24～r32 是未發布的測試編號。離線核對項目同 14-r58，另確認核心版本為 p61-r33、開機目標為文字介面 `multi-user.target`、映像內沒有圖形桌面或遠端桌面程式（LightDM、Xfce、Xorg、wayvnc、labwc、RustDesk）。2026-12-15 在執行 p61-r32 測試核心的 ZenFone 5Z 上安裝這份 recipe 的套件並重開機：以一般帳號（`video` 群組）跑 1920×1080、1080×2246、2246×1080 NV12 硬體編碼各 60 張、兩輪，全部輸出，ffmpeg 解碼 0 錯誤，沒有 SMMU 或韌體錯誤，Venus 中斷共 839 次，無失敗服務。映像本身尚未整個刷寫測試。14-r51 的 USB 已知問題仍然存在。 |
| 14-r69 | 與 14-r68 相同的核心 p61-r33。USB 網路預設由 ECM 改為 NCM，initramfs 和系統服務一起改，修正 14-r51 起「電腦睡過之後 USB 網路不會自己恢復」的問題；Windows 10 要[手動指定 NCM 驅動](HARDWARE.md#14-r69-起-usb-網路預設用-ncm)。離線核對項目同 14-r68，另確認 `deviceinfo` 與 `z01r-usb-gadget` 預設為 NCM、initramfs 內有 `usb_f_ncm`。2026-12-16 在 14-r68 手機上安裝同一批套件並重開機：`boot_a` 已更新，無失敗服務，A 槽成功旗標保留；接著 Mac 開機，Mac 自動取得位址，USB SSH 可用（手機到 Mac 約 39 MB/s、Mac 到手機約 35 MB/s），Mac 出現 USB 串列埠，重刷後可從串列埠以及手機螢幕鍵盤登入；Mac 睡眠約 2 分鐘後喚醒，USB 網路不需拔插即可用。2026-12-17 再讓 Mac 睡一整晚（約 6 小時，期間 macOS 自行短暫喚醒共 24 次，單次連續睡眠最長約 17 分鐘），每次喚醒後都不需拔插，USB 網路在 12 秒內穩定可用。同日從 GitHub 下載這份映像，整套刷入內部 A 槽：約 30 秒開機，`boot_a` 讀回雜湊相符，四個 remoteproc 都啟動，無失敗服務，接著 Mac 自動連上 USB 網路並可用 SSH 登入；之後裝回 Xfce、Firefox 等套件再重開機，Wi-Fi 5 GHz 與 A 槽成功旗標正常。2026-12-17 在刷入 14-r69 映像的手機上依說明改成 ECM 並重開：Mac 自動連線，USB SSH 可用（手機到 Mac 約 40 MB/s），序列埠仍在；刪除設定再重開後回到 NCM。沒有用 Windows 10 電腦實測。 |
| 14-r73 | 核心 p61-r37、裝置 14-r73。修正 USB-C hub 接上電源後反覆斷線、拔線後仍顯示已連接、接過 hub 後電腦拿不到 IP、部分 USB 有線網卡沒有 IPv4、喇叭過小聲、關螢幕時面板沒有關閉，說明見[硬體文件](HARDWARE.md#14-r73-修正的問題usb-c-hub拔線偵測有線網路喇叭與螢幕)。14-r70～14-r72 與 p61-r34～r36 是未發布的測試編號。離線核對項目同 14-r69，另確認核心版本為 p61-r37。2026-12-18 將這份映像整套刷入 ZenFone 5Z 內部 A 槽：27 秒開機，無失敗服務，USB SSH 雙向約 35–37 MB/s；模擬拔線與切換 USB 主機／裝置正常，喇叭以 16 位元輸出，關螢幕 8 次面板都真正關閉；重開機後仍無失敗服務，`boot_a` 讀回雜湊相符，A 槽已標記成功。刷入後沒有再接實體 hub；hub 與 Mac 整晚睡眠是用修正內容相同的測試版 p61-r36 驗證。 |
| 14-r75 | 與 14-r73 相同的核心 p61-r37。主控台登入畫面改用 `agetty --issue-file /etc/issue`，再次顯示「Welcome to Nura!」；原本的 `--noissue` 是為了避開 util-linux 2.42.4 在每次網路變動時重印登入提示的錯誤（util-linux #4306）。`postmarketos-initramfs-z01r` 併入上游 3.12.9（3.12.9.1-r0）：預設模組清單多了 `libcomposite`、`mmc_block`、`uas`，並修正兩個錯字。14-r74 是未發布的測試編號。離線核對項目同 14-r73，另確認開機程式版本、登入設定與 initramfs 內的 `uas`。2026-12-18 在 14-r73 手機上安裝同一批套件：重開 6 次都正常；不加選項時網路變動 3 輪累積 21 個登入提示，新設定下重開機、網路變動 3 輪及 Wi-Fi 斷線重連 2 輪都只有一個，並顯示歡迎文字。2026-12-18 從 GitHub 下載本映像並整套刷入 ZenFone 5Z 內部 A 槽：約 33 秒開機，`boot_a` 讀回雜湊相符，無失敗服務，登入畫面顯示歡迎文字且只有一個登入提示；USB SSH 約 39／35 MB/s，模擬拔線 3 次與 USB 主機／裝置切換正常，關螢幕 8 次面板都真正關閉，喇叭設定為 16 位元；標記 A 槽後重開機仍正常。 |
| 14-r112 | 核心 7.4.0-r31（[`554485241dde`](https://github.com/eyesblue/z01r-linux/commit/554485241dde41b8bdf57bb4468dabb858729a44)）、裝置 14-r112、`device-asus-z01r-board-profile` 1-r7、`device-asus-z01r-sensors` 1-r8、`z01r-server-recovery` 2-r5，其他套件與 14-r81 相同。手機用到的驅動逐一檢查與修正，並改用 ASUS 的震動、閃光燈與電池充電參數，內容見[驅動檢查紀錄](porting/CONCURRENCY-AUDIT.zh-TW.md)。14-r84～14-r111 與 7.4.0-r5～r30 是未發布的測試編號。離線核對項目同 14-r81，另確認核心版本、耳機與看門狗設定，以及核心沒有測試用的模組參數。映像內 462 個套件的版本與下述手機上實測的完全相同。2026-12-30 以套件升級安裝同一批檔案並重開機：`boot_a` 與 `boot.img` 相同，開機 22.5 秒，無失敗服務、taint 0；喇叭、耳機、麥克風、藍牙、感測器與連續 5 次休眠喚醒全部成功，USB 網路雙向內容比對無誤。**2026-12-30 已把這個映像依安裝步驟整包刷入 ZenFone 5Z 並測試通過：** 開機 19.7 秒，重開後 19.3 秒，無失敗服務、taint 0；讀回的 `boot_a` 雜湊、磁碟 UUID 與槽位都和安裝說明相符；喇叭、耳機、麥克風、藍牙、感測器與 5 次休眠喚醒全部成功；USB 網路單向 30／40 MB/s，內容比對無誤，ping 200 次無遺失。 |
| 14-r81 | 核心 7.4.0-r2、裝置 14-r81，其他套件與 14-r78 相同。核心（[`ad55c8756791`](https://github.com/eyesblue/z01r-linux/commit/ad55c8756791fff61cfb1cafa76fc383af212fa3)）讓 Venus 編碼器從開始串流到停止都保持供電：原本開始串流後就放掉 runtime PM 參考，閒置 2 秒自動休眠後編碼核心斷電，此時停止或關閉會 SMMU fault、中斷風暴，Venus 直到重開機都不能用。裝置套件（systemd 版）：NetworkManager 熱點的 dnsmasq 收到上游 REFUSED 時不會用 UDP 回覆，上游（例如 HiNet）拒絕 DNSSEC 查詢時，用 systemd-resolved（DNSSEC=allow-downgrade）的客戶端每次查詢都逾時；現在 dnsmasq 只做 DHCP（`port=0`），由 NetworkManager dispatcher 在熱點開啟時讓 systemd-resolved 監聽熱點位址回答 DNS，手機當別人熱點的客戶端時不受影響。14-r79、14-r80 是未發布的測試編號。離線核對項目同 14-r78，另確認熱點 DNS 的 dispatcher 與 dnsmasq 設定、沒有固定的熱點 DNS 監聽，以及 mDNS 規則。2026-12-22 實測：核心 7.4.0-r2 的編碼器閒置 3／10／30 秒後排空或關閉、編碼→閒置→再編碼、兩個工作階段共 6 種情境全部正常（7.4.0-r1 閒置超過 2 秒就當），遠端桌面斷線與停止服務無錯誤，解碼與 Wi-Fi 同時跑 10 分鐘 0 失敗、taint 0；熱點在 2.4 GHz 第 6 頻道與 5 GHz 第 36 頻道，用預設 systemd-resolved 的 postmarketOS 客戶端 7 個網域名稱全部解析、HTTPS 正常，關閉熱點後監聽移除，手機當別人熱點的客戶端時沒有 DNS 迴圈。2026-12-22 已整個刷進 ZenFone 5Z 內部 A 槽：`boot_a` 讀回雜湊相符，開機 21.3 秒，USB 網路約 15 秒可用，無失敗服務、taint 0，4 個 remoteproc 執行中，根與 `/boot` 的 UUID 相符；熱點檔案都在，熱點關閉時沒有額外 DNS 監聽；連上 Wi-Fi 後 `apk upgrade` 沒有待升級的 Z01R 套件。 |
| 14-r78 | 核心 7.4.0-r1、裝置 14-r78、`postmarketos-mkinitfs` 2.12.2-r2。配方併入官方 pmaports main（`e54224c09`，2026-10-29 之後的 469 個提交，含 kconfigcheck 新規定）；`msm-firmware-loader` 改用上游配方（1.9.0-r2 分支版停用），mkinitfs 保留 Z01R 的模組索引修正，並跟上游一樣在 `/usr/lib/firmware` 變動時觸發重建。核心改以正式發布的 Linux 7.4（sdm845-linus `8c637b1bbebd`）為基底，原本 0001–0061 的修正改成 154 個提交，放在 [`z01r/linux-7.4`](https://github.com/eyesblue/z01r-linux/tree/z01r/linux-7.4) 分支，配方不再附帶補丁檔；電量計、Type-C GEN1 與 haptics 仍用 Z01R 驗證過的驅動，取捨記在 `SOURCE.json`。另開啟 `CONFIG_NFT_REDIR=m`（pmaports kconfigcheck 的 nftables 類別要求）。裝置套件：Wi-Fi 防火牆放行 mDNS（UDP 5353）、按電源鍵關螢幕時面板真正斷電、關機前還原亮度、USB 串列主控台設定 `TERM=vt220`。14-r76 是未發布的測試編號；14-r77 只發布到 `@z01r`，沒有映像。kernel config 通過 pmaports kconfigcheck 的 default、nftables、netmount、usb_gadgets、filesystems、input、zram、containers、wireguard、waydroid、iwd 與 community_various 類別。離線核對項目同 14-r75，另確認核心版本、mDNS 規則，以及 world 沒有把 `msm-firmware-loader` 標成 `@z01r`。2026-12-22 先以 `fastboot boot` 從記憶體開機 7.4，與剛開機的 p61-r37 比對：載入相同的 118 個模組、開機訊息相同，Venus 解碼 117 fps 與編碼結果相同，GPU 60 fps，SLPI 重啟 5/5，Wi-Fi 約 240–290 Mbit/s，s2idle 休眠喚醒 2/2，解碼、GPU 與 Wi-Fi 同時跑 10 分鐘無錯誤；喇叭與觸控由人實測正常。接著在 14-r75 手機上依序安裝 14-r77 與 14-r78 的套件：`boot_a` 已更新，每次重開機後都無失敗服務、taint 0，A 槽已標記成功。2026-12-22 已整個刷進 ZenFone 5Z 內部 A 槽：`boot_a` 讀回雜湊相符，開機 20.7 秒，無失敗服務、taint 0，4 個 remoteproc 執行中，連上 Wi-Fi 後 `apk upgrade` 沒有待升級套件；world 中的 `msm-firmware-loader` 沒有標籤也沒有鎖定版本（首次上傳的映像曾鎖定 `=1.10.0-r1`，已在公開前替換）。 |
| 14-r48 | 與 14-r47 相同的核心與套件，僅裝置套件把 `postmarketos-ui-buffyboard-systemd` 改為最低版本相依，避免鏡像更新後無法安裝。驗證項目同 14-r47，並通過版本鎖定檢查。2026-12-09 已在 ZenFone 5Z 內部 A 槽刷寫：以 `user`／`00000000` 經 USB SSH 登入，`boot_a` 讀回雜湊相符、根與 `/boot` UUID 與核心命令列一致、無失敗服務，A 槽已標記成功。 |
| 14-r47 | 以公開 `@z01r` 套件重製（核心 p61-r18、裝置 14-r47）。離線核對映像配對、SHA-256、檔案系統、帳密 `user`／`00000000`、套件校驗值與公開索引一致、world 標記 `@z01r`；整套映像尚未實機刷寫。核心 p61-r18 已在手機上實測 PD 5V/3A 充電。 |
| 14-r27.4 | 核對映像配對、SHA-256、套件索引及三個 RTC 套件的隔離升級模擬。 |
| 14-r27.3 | 已核對映像配對及 SHA-256；ZenFone 5Z 實測 RTC 離線還原時間及 Wi‑Fi NTP 接手。 |
| 14-r27.2 | 核對初始帳密、檔案系統、SHA-256 及映像配對。整套映像尚待實機刷寫驗證。 |
| 14-r27.1 | 在 microSD 測試主控台、USB SSH、手機端 Fastboot 與套件索引更新。 |
| 14-r27 | 在內部 A 槽測試首次啟動、關機後啟動及 USB SSH。 |

### 早期版本的登入密碼

14-r27 和 14-r27.1 的 GitHub 映像使用各該發布頁列出的測試密碼。當時首頁的八位數密碼適用於另外提供的標準安裝包，因此與舊發布頁不同。自 14-r27.2 起，預製映像與安裝說明均使用 `00000000`。已安裝舊版者可依該版本的發布說明登入，再用 `passwd` 更改密碼。
