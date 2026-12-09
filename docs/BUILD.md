# 用 pmbootstrap 建置 Z01R Nura Console

[English](BUILD.en.md) · [套件變更與相依](porting/PACKAGES.zh-TW.md) · [下載與刷機](INSTALL.md)

本指南從 [`z01r/pmaports`](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports) 分支建置 ASUS ZenFone 5Z（ZS620KL／Z01R）的最新版本。每次核心或裝置更新都會先提交到這個分支。目前分支編出的是核心 `p61-r18` 和裝置 `14-r49`。

GitHub 上的預製映像依這份流程製作，只有兩點不同：預製映像安裝的是 `@z01r` 已發布的同一批套件檔，不是本機重新編譯的版本；最後一次安裝後，`/etc/apk/world` 會再補上 `@z01r` 標記。自行建置時，帳號和密碼由你在 `pmb init`、`pmb install` 時自己設定；預製映像的 `user`／`00000000` 只適用於下載的映像。通用的 Nura／Alpine 套件來自持續更新的 edge 鏡像，不同時間建置的版本可能不同。

## 設定 pmbootstrap

使用 ARM64 Linux，準備 Git、pmbootstrap 3.12.1 以上版本，以及約 30 GiB 空間。設定檔和工作目錄請與其他 pmbootstrap 專案分開。[pmbootstrap 安裝](https://docs.nura.eco/pmbootstrap/main/installation.html)

```sh
git clone --single-branch --branch z01r/pmaports \
  https://github.com/eyesblue/z01r-linux.git z01r-pmaports
cd z01r-pmaports

ports=$PWD
work="$HOME/z01r-pmb-work"
config="$HOME/z01r-pmb.cfg"
pmb() {
  PMB_CHANNELS_CFG="$ports/channels.cfg" pmbootstrap \
    -c "$config" -p "$ports" -w "$work" "$@"
}
pmb init
```

在 `pmb init` 選擇 edge、`asus`／`z01r`、Console 和 systemd，並設定自己的帳號與密碼。

## 建置套件

建置 mkinitfs 前，將 `postmarketos-mkinitfs-2.12.2.tar.gz` 和 `mkinitfs-vendor-2.12.2.tar.gz` 放進 `main/postmarketos-mkinitfs/`，並核對 `APKBUILD` 裡的 SHA-512。Nura 鏡像上的 mkinitfs 和 msm-firmware-loader 版本較新，所以這兩個要加 `--force`。

```sh
pmb build linux-asus-z01r
pmb build --force postmarketos-mkinitfs msm-firmware-loader
pmb build --lax firmware-asus-z01r z01r-server-recovery buffyboard postmarketos-ui-buffyboard \
  swclock-offset postmarketos-initramfs-z01r device-asus-z01r \
  device-asus-z01r-board-profile device-asus-z01r-sensors
```

## 建立根檔案系統

先釘選 Z01R 套件版本，再把預設目標設為 Console，字型設為 12×24。

```sh
extra='device-asus-z01r=14-r49,device-asus-z01r-board-profile=1-r4,linux-asus-z01r=7.4_rc1_git20261102_p61-r18,msm-firmware-loader=1.9.0-r2,postmarketos-mkinitfs=2.12.2-r1'
pmb install --no-image --add "$extra"
pmb chroot --rootfs -- systemctl --root=/ set-default multi-user.target
pmb chroot --rootfs -- sh -c 'printf "%s\n" FONT=ter-v24n > /etc/vconsole.conf'
```

加入已簽章的 `@z01r` 套件庫，手機日後就能用 `sudo apk update` 和 `sudo apk upgrade` 取得新的核心與裝置套件。腳本會核對金鑰的 SHA-256、寫入 `/etc/apk/repositories.d/z01r.list`，並把 `/etc/apk/world` 中所有 Z01R 套件標成 `@z01r`。

```sh
pmb chroot --rootfs -- sh -ec "$(curl -fLSs https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/z01r-image-repo.sh)"
```

刪除建置機器產生的 SSH 主機金鑰，讓每支手機首次開機時自行產生。

```sh
pmb chroot --rootfs -- sh -c 'rm -f /etc/ssh/ssh_host_*_key /etc/ssh/ssh_host_*_key.pub'
```

如果要讓開機映像含有 Adreno 630 初始化用的 ZAP，請在最後一次 `install` 前，將自己裝置原廠 vendor 韌體中的 `a630_zap.mdt` 和 `a630_zap.b00`、`.b01`、`.b02` 放入 `$work/chroot_rootfs_asus-z01r/home/.z01r-mkinitfs-zap/`。這些原廠檔案需自行準備。

## 匯出映像

下一步使用內部儲存的 4 KiB 扇區大小，匯出兩個映像。

```sh
pmb shutdown
pmb install --no-split --sparse --filesystem ext4 --sector-size 4096 --add "$extra"
pmb export --no-install "$PWD/export"
mkdir -p release
cp -L export/boot.img export/asus-z01r.img release/
(cd release && sha256sum boot.img asus-z01r.img > SHA256SUMS)
```

最後一次 `pmb install` 會把 `$extra` 裡帶版本的套件名寫回 `/etc/apk/world`。第一次開機並連上網路後，再執行一次套件庫腳本，之後 `sudo apk upgrade` 才會從 `@z01r` 取得核心與裝置更新：

```sh
curl -fLSs https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/z01r-image-repo.sh | sudo sh -e
```

`boot.img` 和 `asus-z01r.img` 必須成對使用：開機映像記錄了這次匯出的 `/boot` 與 `/` 的 UUID。請依[安裝指南](INSTALL.md)一起刷寫，並用自己這次匯出的雜湊和 UUID 核對 A 槽。

## 配方裡的版本鎖定

Nura 和 Alpine 的滾動鏡像只保留每個套件最新的一版，套件重新編譯後，舊版就會消失。這時配方裡用 `=` 精確鎖定的相依（例如 `name=1.2-r3`）就找不到套件，映像建置和手機上的 `apk upgrade` 都會失敗。裝置 14-r46 的 `hexagonrpcd` 0.4.0-r3 就發生過，14-r47 又查到 `postmarketos-ui-buffyboard-systemd` 4-r0 有同樣問題。

- 只有在 `@z01r` 發布了那一個確切套件檔時，才用 `=` 精確鎖定：核心、韌體、裝置套件、swclock，以及我們自己編的 mkinitfs、msm-firmware-loader、buffyboard。
- 其他來自鏡像的套件一律用 `>=` 加上測試過的版本。

修改配方後，用檢查腳本比對公開的 `@z01r` 索引。準備要發布的套件檔可以一起傳入，會當作已發布：

```sh
curl -fLSsO https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/z01r-check-pins.sh
sh z01r-check-pins.sh "$ports"
# 發布前：sh z01r-check-pins.sh "$ports" 新套件目錄/*.apk
```

腳本會檢查所有 Z01R 配方，以及套件有發布在 `@z01r` 的配方；只要有 `=` 鎖定的套件不在 `@z01r` 裡就報錯。每次發布到 `@z01r`、每次建置預製映像，都會先跑這個檢查。

舊版建置紀錄：[14-r27](BUILD-R27.md) · [14-r26](BUILD-R26.md)
