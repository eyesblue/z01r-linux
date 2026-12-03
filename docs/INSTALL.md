# ZenFone 5Z 刷機與首次登入

本頁適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）的 14-r27.2 預製映像。安裝後從內部 A 槽開到 Nura Console（文字主控台）。

> [!WARNING]
> 刷機會清除手機內部的 `userdata`。先備份資料，確認 bootloader 已解鎖，並準備復原方式。這是測試映像。

## 1. 下載並核對檔案

把同一版本的 `boot.img`、`asus-z01r.img` 和 `SHA256SUMS` 放在電腦上的同一個資料夾。[14-r27.2 下載](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2)

在該資料夾執行下列其中一個指令，確認兩個映像都顯示 `OK`。

- Linux 使用 `sha256sum -c SHA256SUMS`
- macOS 使用 `shasum -a 256 -c SHA256SUMS`

## 2. 刷入手機

讓手機進入 bootloader 的 Fastboot 模式，再用 USB 接上電腦。電腦需要 Android Fastboot。[Android Platform-Tools](https://developer.android.com/tools/releases/platform-tools)

以下電腦端的指令使用 Linux 或 macOS 的 shell。把 `serial` 的值換成 `fastboot devices -l` 顯示的手機序號。

```sh
fastboot devices -l
serial='填入這支手機的 Fastboot 序號'
fastboot -s "$serial" getvar serialno
fastboot -s "$serial" getvar product
fastboot -s "$serial" getvar current-slot
fastboot -s "$serial" getvar slot-unbootable:a
```

序號必須相符，型號要是 `ZS620KL`，目前槽位要是 `a`，而且 `slot-unbootable:a` 要回報 `no`。有任何一項不符就先停下。

在下載資料夾執行以下指令。這一步會清除 `userdata`，並將兩個映像寫入手機。

```sh
fastboot -s "$serial" erase userdata &&
fastboot -s "$serial" -S 32M flash userdata asus-z01r.img &&
fastboot -s "$serial" flash boot_a boot.img &&
fastboot -s "$serial" reboot
```

## 首次登入

等手機出現登入畫面，用螢幕鍵盤輸入帳號 **`user`**，密碼 **`00000000`**（八個 0）。輸入密碼時 Console 不會顯示字元，按 Enter 送出。登入後可用 `passwd` 換成自己的密碼。

### USB 網路登入

手機及電腦可以經 USB 網路連線。在手機 Console 或 USB 串列主控台先讀出 SSH 主機金鑰指紋。

```sh
ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub
```

在電腦執行 `ssh user@172.16.42.1`。確認顯示的是同一個指紋後再接受，並以手機目前的密碼登入。

## 3. 完成 A 槽安裝

刷入 `boot_a` 後，請在再次重開機前完成這一步。以下指令在**手機的 Console 或 USB SSH** 執行。

```sh
cat /proc/cmdline
sudo qbootctl
findmnt -no SOURCE,FSTYPE,UUID /
findmnt -no SOURCE,FSTYPE,UUID /boot
systemctl is-active multi-user.target
```

確認序號相符、命令列有 `androidboot.slot_suffix=_a`，且 `qbootctl` 顯示目前和作用中的槽位都是 A。根檔案系統應為內部 `userdata` 上的 `/dev/loopNp2`（ext4，UUID `996dbcab-6ab8-4387-983c-17dd9db4ff07`），`/boot` 應為同一組的 `/dev/loopNp1`（ext2，UUID `d7c552db-8c88-40f0-af3a-b5c757e98095`）。要查 loop 裝置對應的分割區，可用 `sudo losetup -l`。系統目標應顯示 `active`。

用下列指令讀回實體 `boot_a`，將結果和下載的 `SHA256SUMS` 裡 `boot.img` 的雜湊核對。

```sh
sudo head -c 33873920 /dev/disk/by-partlabel/boot_a | sha256sum
```

以上核對通過後，執行 `sudo qbootctl -n a`。如果顯示 A 槽尚未標記成功，執行以下指令後再次確認。

```sh
sudo install -m 0600 /dev/null /run/z01r-installed-boot-verified &&
sudo systemctl start qbootctl.service &&
sudo qbootctl -n a
```

看到 A 槽已標記成功後，可以完整關機再按電源鍵，確認仍從 A 槽進入 Console。

## 日常使用

- **從手機進入 Fastboot**。在手機 Console 輸入 `fastboot`，手機就會重開到 bootloader。若要求 sudo 密碼，輸入手機目前的密碼。接下來的 Fastboot 刷寫指令在電腦上執行。
- **暫時試開**。電腦端的 `fastboot boot boot.img` 只載入一次開機映像。它仍需要能找到配對的根檔案系統，正常重開後會回到內部槽位上的系統。microSD 測試需要獨立配對的映像。
- **更新套件索引**。在手機上執行 `sudo apk update`。這一步下載索引，安裝和升級套件分別用 `apk add` 和 `apk upgrade`。[Z01R 套件索引](https://eyesblue.github.io/z01r-linux/apk/aarch64/APKINDEX.tar.gz)

## 版本與驗證範圍

- **14-r27.2** 的出廠密碼是 `00000000`。已從匯出的映像核對帳密、檔案系統、開機映像及 SHA-256。此版沿用 14-r27.1 的開機映像與核心，未再次刷機驗證。
- **14-r27.1** 已在獨立 microSD 實測 Console、USB SSH、手機端 `fastboot` 和套件索引更新。這一版和 **14-r27** 的 GitHub 下載包用了早期測試密碼。已安裝舊版可登入後用 `passwd` 更改。
- **14-r27** 已實測內部 A 槽首開、關機後冷開、USB SSH 及開機映像配對。[14-r27 建置紀錄](BUILD-R27.md)
