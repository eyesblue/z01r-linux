# 用 pmbootstrap 建置 Z01R 14-r27

[English](BUILD-R27.en.md) · [套件變更與相依](porting/PACKAGES.zh-TW.md)

要直接安裝 GitHub 上的預製映像，請看[下載與刷機](INSTALL.md)。自行建置時，登入用自己在 pmbootstrap 設定的帳密。

適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）。以下流程使用 14-r27 pmaports 提交 `f075c9f6dc5e45093b85bcc3470a6dde2cbf840b`，在獨立 ARM64 Linux 工作區重編 p61-r5 核心並匯出映像。自建映像的套件版本和預製包可能不同，這次實測使用 Nura edge 的 systemd `263_rc1-r0`。 [14-r27 配方](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27)

## 設定建置環境

使用 ARM64 Linux，準備 pmbootstrap、Git 和足夠的建置空間。隔離驗證使用 pmbootstrap 3.12.1。以下命令將本次的設定和工作目錄獨立存放。[pmbootstrap 安裝](https://docs.nura.eco/pmbootstrap/main/installation.html)

```sh
git clone --single-branch --branch z01r/pmaports-r27 \
  https://github.com/eyesblue/z01r-linux.git z01r-pmaports-r27
cd z01r-pmaports-r27

ports=$PWD
work="$HOME/z01r-r27-pmb-work"
config="$HOME/z01r-r27-pmb.cfg"
pmb() {
  PMB_CHANNELS_CFG="$ports/channels.cfg" pmbootstrap \
    -c "$config" -p "$ports" -w "$work" "$@"
}
pmb init
```

選擇 edge、`asus`／`z01r`、Console 和 systemd。首次登入使用 `pmbootstrap` 提示設定的帳號與密碼。套件需要配方列出的相依版本。若 edge 鏡像已更新，從此分支建置對應的本機配方，或使用對應版本的已驗簽 APK。

## 建置與匯出

核心與裝置相關 APK 從配方重建。通用的 Nura／Alpine 相依使用已驗簽的鏡像 APK。重建 `postmarketos-mkinitfs` 前，將配方所列的 `postmarketos-mkinitfs-2.12.2.tar.gz` 和 `mkinitfs-vendor-2.12.2.tar.gz` 放在 `main/postmarketos-mkinitfs/`，檔案 SHA-512 必須符合 `APKBUILD`。這兩份來源封存需另行準備。

```sh
pmb build linux-asus-z01r
pmb build --lax msm-firmware-loader firmware-asus-z01r z01r-server-recovery \
  buffyboard postmarketos-ui-buffyboard
pmb build --lax postmarketos-mkinitfs postmarketos-initramfs-z01r \
  device-asus-z01r device-asus-z01r-board-profile device-asus-z01r-sensors
```

先建立根檔案系統，設定預設 Console 與 12×24 字型，再組出內部儲存用的 4 KiB 扇區映像。

```sh
extra='device-asus-z01r-board-profile=1-r4,linux-asus-z01r=7.4_rc1_git20261102_p61-r5,msm-firmware-loader=1.9.0-r2,postmarketos-mkinitfs=2.12.2-r1'
pmb install --no-image --add "$extra"
pmb chroot --rootfs -- systemctl --root=/ set-default multi-user.target
pmb chroot --rootfs -- sh -c 'printf "%s\n" FONT=ter-v24n > /etc/vconsole.conf'
```

在匯出前執行 Z01R RTC 安裝腳本。它會在 rootfs 內設定已簽章的 `@z01r` 套件庫、安裝現有 `swclock-offset` 套件並啟用 systemd 服務。自建映像裝好即可使用 RTC 校時，之後發布的新版可透過 `sudo apk update` 和 `sudo apk upgrade` 取得。

```sh
curl -fLSs https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/install-z01r-rtc.sh -o install-z01r-rtc.sh
pmb chroot --rootfs -- sh -ec "$(cat install-z01r-rtc.sh)"
```

如果要讓匯出的開機映像含有 Adreno 630 初始化用的 ZAP，請在最後一次 `install` 前，將自己裝置原廠 vendor 韌體中的 `a630_zap.mdt` 和 `a630_zap.b00`、`a630_zap.b01`、`a630_zap.b02` 放入 `$work/chroot_rootfs_asus-z01r/home/.z01r-mkinitfs-zap/`。這些原廠檔案需自行準備。

```sh
pmb shutdown
pmb install --no-split --sparse --filesystem ext4 --sector-size 4096 --add "$extra"
pmb export --no-install "$PWD/export-r27"
(cd export-r27 && sha256sum boot.img asus-z01r.img > SHA256SUMS)
```

匯出 `boot.img` 與配對的 `asus-z01r.img`。後者含 ext2 `/boot` 和 ext4 `/`。這組映像使用此次生成的 UUID，應成對保存。預製包的 A 槽驗證腳本檢查預製映像的固定 UUID，自建映像需按自己的 UUID 驗證。

## 自行刷寫

先備份資料。以下是 **已解鎖 ZenFone 5Z 的實體 A 槽乾淨安裝**，會清除 `userdata`。使用同一次匯出的配對映像，刷前核對 SHA-256、Fastboot 序號、型號和目前槽位。若型號不是 `ZS620KL` 或目前槽位不是 `a`，先停止。

```sh
fastboot devices -l
serial='填入自己的 ZenFone 5Z 序號'
fastboot -s "$serial" getvar serialno
fastboot -s "$serial" getvar product
fastboot -s "$serial" getvar current-slot
fastboot -s "$serial" getvar slot-unbootable:a
```

確認回報序號正確且 A 槽可開機後，在匯出目錄執行：

```sh
fastboot -s "$serial" erase userdata &&
fastboot -s "$serial" -S 32M flash userdata asus-z01r.img &&
fastboot -s "$serial" flash boot_a boot.img &&
fastboot -s "$serial" reboot
```

首開從 USB Console 或 USB SSH 核對 A 槽、對應的根檔案系統，以及實體 `boot_a` 是否與匯出映像相符，再沿用 [A 槽驗證與成功標記流程](INSTALL.md#3-完成-a-槽安裝)。自建映像應以這次匯出的 UUID 和雜湊做驗證。USB SSH 位址是 `172.16.42.1`。首次開機後，可先從手機 Console 讀取 SSH 主機金鑰指紋，再透過 USB SSH 登入。

## 實機結果

配方包含 p61-r5 核心和裝置 systemd 溫控規則。早期 OTG、JEITA 和 CPU 降頻的實測條件，另見 [OTG、電池與溫控](porting/USB-POWER.zh-TW.md)。

本次用 `pmbootstrap` 從原始碼編出核心套件並產生映像。匯出後確認 4 KiB 主備 GPT、ext2／ext4 檔案系統、核心、DTB、initramfs，以及 `boot.img` 裡的 UUID 均一致。使用電腦端 Fastboot 刷寫到 ZenFone 5Z。首開與關機後的冷開都從實體 A 槽進入 Console，A 槽成功旗標持久保留。兩次均以同一主機公鑰透過 USB SSH 登入，讀回實體 `boot_a` 雜湊和檔案系統 UUID。
