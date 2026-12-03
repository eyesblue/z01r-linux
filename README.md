# 在 ASUS ZenFone 5Z 上跑 Nura Linux

這是 ASUS ZenFone 5Z（ZS620KL／Z01R）的 Linux 7.4 移植。下載的映像會開到 Nura 的文字主控台（Console），可用手機螢幕上的鍵盤登入。想用圖形桌面可以另外安裝 Xfce。

> [!WARNING]
> 這是測試版。以下安裝方式會清除手機內部的 `userdata`，請先備份資料並準備好復原方式。

## 下載與安裝

**最新版 14-r27.2 初次登入：帳號 `user`，密碼 `00000000`（八個 0）。** 登入後可用 `passwd` 換成自己的密碼。

[下載 14-r27.2](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2) · [一步一步刷機](docs/INSTALL.md)

請從同一版下載 `boot.img`、`asus-z01r.img` 和 `SHA256SUMS`。安裝需要已解鎖的 ZenFone 5Z、USB 線，以及電腦上的 Android Fastboot。[Android Platform-Tools](https://developer.android.com/tools/releases/platform-tools)

舊首頁寫的是早期標準安裝包的密碼，14-r27 和 14-r27.1 下載頁上的映像則用了較長的測試密碼。14-r27.2 已把映像和下載說明都改為八個 0。已刷舊版的人可登入後執行 `passwd`，直接更改目前系統的密碼。

## 可以用哪些功能

- 手機螢幕、觸控、螢幕鍵盤，以及選裝的 Xfce 桌面。
- Wi-Fi、USB 網路與串列主控台。USB-C 資料連線速度為 USB 2.0。
- 藍牙鍵鼠及耳機播放、內建喇叭與麥克風、3.5 mm 耳機播放。

相機、指紋、通話、行動數據及 GNSS 尚未列入可用功能。各項實測版本及限制見 [硬體支援](docs/HARDWARE.md)。

## 其他文件

- [開機、登入與套件更新](docs/INSTALL.md#首次登入)
- [用 pmbootstrap 自行建置 14-r27](docs/BUILD-R27.md) · [14-r27 配方](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27)
- [核心程式碼](https://github.com/eyesblue/z01r-linux/tree/z01r/integration) · [核心建置](docs/RELEASE.md) · [移植紀錄](docs/PORTING.md) · [補丁來源](docs/PATCHES.md)
