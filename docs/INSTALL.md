# 安裝指南 · ASUS ZenFone 5Z

[English](INSTALL.en.md) · [專案首頁](../README.zh-TW.md)

本指南適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）。下列步驟會將 Nura Console 14-r48 安裝至手機內部儲存空間，並由 A 槽啟動。

> [!WARNING]
> 安裝測試映像會清除手機內部 `userdata` 的所有資料。開始前請備份資料並確認 bootloader 已解鎖。

## 1. 下載與校驗

下載同一個版本的三個檔案，並將它們存放在電腦上的同一個目錄。

- [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r48/boot.img)
- [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r48/asus-z01r.img)
- [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r48/SHA256SUMS)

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

確認序號相符、命令列有 `androidboot.slot_suffix=_a`，且 `qbootctl` 顯示目前和作用中的槽位都是 A。根檔案系統應為內部 `userdata` 上的 `/dev/loopNp2`（ext4，UUID `4b39af27-9cb0-41aa-a3fe-acc1b1185679`），`/boot` 應為同一組的 `/dev/loopNp1`（ext2，UUID `c6a68035-0517-4152-8bdb-43499de5f015`）。要查 loop 裝置對應的分割區，可用 `sudo losetup -l`。系統目標應顯示 `active`。

用下列指令讀回實體 `boot_a`，將結果和下載的 `SHA256SUMS` 裡 `boot.img` 的雜湊核對。

```sh
sudo head -c 33878016 /dev/disk/by-partlabel/boot_a | sha256sum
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

- **從手機進入 Fastboot**。在手機 Console 或 SSH 執行 `sudo systemctl reboot --reboot-argument=bootloader`，手機就會重開到 bootloader。若要求 sudo 密碼，輸入手機目前的密碼。手機關機時，也可以按住電源鍵與音量增加鍵進入。接下來的 Fastboot 刷寫指令在電腦上執行。
- **暫時試開**。電腦端的 `fastboot boot boot.img` 只載入一次開機映像。它仍需要能找到配對的根檔案系統，正常重開後會回到內部槽位上的系統。microSD 測試需要獨立配對的映像。
- **日後更新 RTC 套件**。14-r48 預裝已啟用的 RTC 套件，安裝完成即可使用。未來有新版時，連上網路後先直接執行 `sudo apk update` 更新索引，再執行 `sudo apk upgrade`。三個 RTC 套件會一起從 `@z01r` 升級。[Z01R 套件索引](https://eyesblue.github.io/z01r-linux/apk/aarch64/APKINDEX.tar.gz)

## 版本與驗證範圍

| 版本 | 已完成的驗證 |
| --- | --- |
| 14-r48 | 與 14-r47 相同的核心與套件，僅裝置套件把 `postmarketos-ui-buffyboard-systemd` 改為最低版本相依，避免鏡像更新後無法安裝。驗證項目同 14-r47，並通過版本鎖定檢查。2026-12-09 已在 ZenFone 5Z 內部 A 槽刷寫：以 `user`／`00000000` 經 USB SSH 登入，`boot_a` 讀回雜湊相符、根與 `/boot` UUID 與核心命令列一致、無失敗服務，A 槽已標記成功。 |
| 14-r47 | 以公開 `@z01r` 套件重製（核心 p61-r18、裝置 14-r47）。離線核對映像配對、SHA-256、檔案系統、帳密 `user`／`00000000`、套件校驗值與公開索引一致、world 標記 `@z01r`；整套映像尚未實機刷寫。核心 p61-r18 已在手機上實測 PD 5V/3A 充電。 |
| 14-r27.4 | 核對映像配對、SHA-256、套件索引及三個 RTC 套件的隔離升級模擬。 |
| 14-r27.3 | 已核對映像配對及 SHA-256；ZenFone 5Z 實測 RTC 離線還原時間及 Wi‑Fi NTP 接手。 |
| 14-r27.2 | 核對初始帳密、檔案系統、SHA-256 及映像配對。整套映像尚待實機刷寫驗證。 |
| 14-r27.1 | 在 microSD 測試主控台、USB SSH、手機端 Fastboot 與套件索引更新。 |
| 14-r27 | 在內部 A 槽測試首次啟動、關機後啟動及 USB SSH。 |

### 早期版本的登入密碼

14-r27 和 14-r27.1 的 GitHub 映像使用各該發布頁列出的測試密碼。當時首頁的八位數密碼適用於另外提供的標準安裝包，因此與舊發布頁不同。自 14-r27.2 起，預製映像與安裝說明均使用 `00000000`。已安裝舊版者可依該版本的發布說明登入，再用 `passwd` 更改密碼。
