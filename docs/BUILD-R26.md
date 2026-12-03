# 用 pmbootstrap 建置 Z01R Nura Console 14-r26

這是 14-r26 的建置紀錄。新版預製映像的下載與刷寫見[安裝指南](INSTALL.md)，近期的建置流程見 [14-r27](BUILD-R27.md)。

適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）。[pmaports 分支](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r26) 以 Nura 上游 `e28b230e5600e35403f63c14705df200ed052f06` 的完整套件樹為基底。分支包含裝置、板級設定、核心、韌體整合與 initramfs 配方。p61-r5 核心配方下載已公開的固定核心提交，並套用既有 26 份補丁。

## 設定建置環境

使用 ARM64 Linux，準備 pmbootstrap、Git 和足夠的建置空間。隔離驗證使用 pmbootstrap 3.12.1。以下命令將本次的設定和工作目錄獨立存放。[pmbootstrap 安裝](https://docs.nura.eco/pmbootstrap/main/installation.html)

```sh
git clone --single-branch --branch z01r/pmaports-r26 \
  https://github.com/eyesblue/z01r-linux.git z01r-pmaports-r26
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

## 2026-12-02 自建映像實機驗收

本輪 CPU 負載測試的溫度屬 SoC 熱區。電池 JEITA 的 Fuel Gauge 移除／重綁、硬體門檻和 PM callback 有各自的紀錄。[電池溫控](porting/USB-POWER.zh-TW.md#電池溫度與充電策略)

另一輪在獨立 pmbootstrap 工作區從原始碼重編 p61-r5 核心，並以配方重新建置 `postmarketos-mkinitfs`、`postmarketos-initramfs-z01r`、`device-asus-z01r`、board-profile 和 sensors。通用的 Nura／Alpine 相依仍有使用上游簽署的二進位套件。匯出的 `boot.img` 和 `asus-z01r.img` 通過前述離線配對檢查。

- 在 ZenFone 5Z 寫入內部 `userdata` 與 `boot_a`。首開核對實體 `boot_a` 的 SHA-256、根檔案系統與開機 UUID，boot-success 服務隨後標記 A 槽成功。
- 完整關機後，以電源鍵冷開機。開機 ID 已變更，A 槽仍為目前、啟用、可開機且成功的槽位。系統到達 `multi-user.target`，`getty@tty1.service` 已啟動。
- 八個 CPU 溫區的 75／78°C 門檻皆綁定對應核心叢集的 CPUfreq 冷卻裝置。八核心滿載時量到 78.1°C，大核心當前頻率與頻率上限由 2.65 GHz 降至 2.25 GHz，接著降到約 2.00 GHz；大核心 CPUfreq 冷卻狀態由 0 升至 6、再升到 8。全程最高取樣 81.8°C。撤掉負載後，冷卻狀態回到 0，頻率上限恢復至 2.65 GHz。這次量測使用 CPU 負載，未測 YouTube AV1 播放。

[pmbootstrap 使用說明](https://docs.nura.eco/pmbootstrap/main/usage.html)
