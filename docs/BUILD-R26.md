# 用 pmbootstrap 建置 Z01R Nura Console 14-r26

適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）。[pmaports 分支](https://github.com/kingofeyesblue/z01r-linux/tree/z01r/pmaports-r26) 以 Nura 上游 `e28b230e5600e35403f63c14705df200ed052f06` 的完整套件樹為基底。分支包含裝置、板級設定、核心、韌體整合與 initramfs 配方。p61-r5 核心配方下載已公開的固定核心提交，並套用既有 26 份補丁。

## 設定建置環境

使用 ARM64 Linux，準備 pmbootstrap、Git 和足夠的建置空間。隔離驗證使用 pmbootstrap 3.12.1。以下命令將本次的設定和工作目錄獨立存放。[pmbootstrap 安裝](https://docs.nura.eco/pmbootstrap/main/installation.html)

```sh
git clone --single-branch --branch z01r/pmaports-r26 \
  https://github.com/kingofeyesblue/z01r-linux.git z01r-pmaports-r26
cd z01r-pmaports-r26

ports=$PWD
work="$HOME/z01r-r26-pmb-work"
config="$HOME/z01r-r26-pmb.cfg"
pmb() {
  PMB_CHANNELS_CFG="$ports/channels.cfg" pmbootstrap \
    -c "$config" -p "$ports" -w "$work" "$@"
}
pmb init
```

選擇 edge、`asus`／`z01r`、Console 和 systemd。首次登入使用 `pmbootstrap` 提示設定的帳號與密碼。套件需要配方列出的相依版本。若 edge 鏡像已更新，從此分支建置對應的本機配方，或使用對應版本的已驗簽 APK。

## 建置與匯出

要重建本機套件，可用下列命令。核心、裝置和相依配方的版本應維持同一組。

```sh
pmb build linux-asus-z01r
pmb build device-asus-z01r device-asus-z01r-board-profile \
  device-asus-z01r-sensors firmware-asus-z01r postmarketos-initramfs-z01r \
  msm-firmware-loader postmarketos-mkinitfs
```

先建立根檔案系統，設定預設 Console 與 12×24 字型，再組出內部儲存用的 4 KiB 扇區映像。

```sh
extra='device-asus-z01r-board-profile=1-r4,linux-asus-z01r=7.4_rc1_git20261102_p61-r5,msm-firmware-loader=1.9.0-r2,postmarketos-mkinitfs=2.12.2-r1'
pmb install --no-image --add "$extra"
pmb chroot --rootfs -- systemctl --root=/ set-default multi-user.target
pmb chroot --rootfs -- sh -c 'printf "%s\n" FONT=ter-v24n > /etc/vconsole.conf'
```

如果要讓匯出的開機映像含有 Adreno 630 初始化用的 ZAP，請在最後一次 `install` 前，將自己裝置原廠 vendor 韌體中的 `a630_zap.mdt` 和 `a630_zap.b00`、`a630_zap.b01`、`a630_zap.b02` 放入 `$work/chroot_rootfs_asus-z01r/home/.z01r-mkinitfs-zap/`。這些原廠檔案需自行準備。

```sh
pmb install --no-split --sparse --filesystem ext4 --sector-size 4096 --add "$extra"
pmb export --no-install "$PWD/export-r26"
```

匯出 `boot.img` 與配對的 `asus-z01r.img`。後者含 ext2 `/boot` 和 ext4 `/`。這組映像使用此次生成的 UUID，應成對保存。預製包的 A 槽驗證腳本檢查預製映像的固定 UUID，自建映像需按自己的 UUID 驗證。預製包的刷機步驟另見 [14-r26 標準安裝說明](../CONSOLE-R26.md#內部-a-槽安裝)。

## 驗證範圍

已在全新的 pmbootstrap 工作區完成 14-r26 映像組裝，使用既有簽署的 p61-r5 核心和部分相依 APK，並從配方重建裝置套件 14-r26、board-profile 1-r4、韌體整合套件、initramfs 及 BuffyBoard。驗證用的 edge 鏡像供應 systemd `263_rc1-r0`，套件組合與預製映像有差異。匯出後核對 SHA-256、4 KiB 主備 GPT CRC、ext2／ext4、Android 開機映像、核心、DTB、initramfs 與兩個檔案系統的 UUID。也核對了映像中的 `multi-user.target`、`ter-v24n` 和 75／78°C udev 規則。

這次驗收涵蓋完整映像的組裝與離線檢查。核心和全部相依套件從零重編，以及這組自建映像的手機冷開機，仍待驗證。 [pmbootstrap 使用說明](https://docs.nura.eco/pmbootstrap/main/usage.html)
