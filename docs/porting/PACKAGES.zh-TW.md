# 使用者空間套件修改與相依選擇

Nura Console 由核心、早期使用者空間、Z01R 裝置套件及 Nura／Alpine 上游套件組成。比較基準是 Nura pmaports `e28b230e5600e35403f63c14705df200ed052f06` 與公開的 14-r27 配方 `f075c9f6dc5e45093b85bcc3470a6dde2cbf840b`。下表是配方版本，14-r27.1、14-r27.2 則是整套映像的發布版號。[English](PACKAGES.md) · [14-r27 套件樹][ports] · [建置紀錄](../BUILD-R27.md)

## 新增與修改的套件

| 套件與版本 | 問題與改動 |
| --- | --- |
| [`device-asus-z01r` 14-r27][device] | 定義 Android 開機映像、DTB、命令列和早期模組，整合 USB、工廠 Wi-Fi、Bluetooth、數據機底層、時鐘、電源鍵、TTY 及 CPU 溫控。systemd 與 OpenRC 使用各自子套件及服務啟動流程。 |
| [`device-asus-z01r-board-profile` 1-r7][profile] | 通用 ALSA UCM 缺少 ASUS 卡名與路由。加入 HiFi 路由、聲卡連結、加速度計方向及喇叭校正保護。選裝 Xfce 子套件讓觸控對齊畫面方向，並提供預設關閉的自動轉向（`z01r-autorotate on`）。 |
| [`device-asus-z01r-sensors` 1-r8][sensors] | FastRPC 和核心 IIO 可載入時，動作感測仍需要 SSC 設定及樣本就緒。沿用 hexagonrpcd、libssc 和 iio-sensor-proxy，備妥原廠設定並等候樣本。另提供光學 raw 讀取工具。 |
| [`firmware-asus-z01r` 5-r4][firmware] | 原配方依賴私人 OEM 韌體封存。改用 Linux firmware 提供通用韌體，在手機依原廠分割區產生 WLAN 校正資料，並用 mkinitfs 清單選入 Adreno 早期韌體。 |
| [`ath10k-bdencoder` 0_git20261112-r0][encoder] | 封裝既有 Qualcomm 轉檔工具。board-2.bin 使用通用格式，但內部校正資料來自本機。 |
| [`postmarketos-initramfs-z01r` 3.12.9.1-r0][initfs] | 14-r75 併入上游 3.12.9。較新的上游套件曾取代本地版本。具名 fork 由裝置包明確依賴，保留 Nura 流程並修正 loop 等待、UUID、清理和 ext4 擴容。 |
| [`z01r-server-recovery` 2-r5][recovery] | 沿用 BusyBox watchdog 與 init 服務。裝置守門確認 watchdog 類型後才交給 daemon。 |
| [`buffybox` 3.6.0-r1][buffy] | udev monitor 建立後未啟用接收。補 `udev_monitor_enable_receiving()`，讓 BuffyBoard 子套件可於重插後打開新輸入節點。 |
| [`msm-firmware-loader` 1.9.0-r2][loader]（到 14-r49 為止） | 嘗試掛載 tmpfs 時掛載點尚未建立。沿用 Barnabás Czémán 先建立目錄的修正。14-r50 起改用已包含此修正的官方 1.10.0-r1。 |
| [`postmarketos-mkinitfs` 2.12.2-r1][mkinitfs] | 合併 Z01R initramfs 時，整個 rootfs 的模組索引會指向未封裝的模組。檢查依賴，透過 `depmod` 為實際封裝集合產生索引；保留 Nura generator、APK triggers 與 boot-deploy。 |
| [`linux-asus-z01r` 7.4.0-r31][kernel] | 提供核心、DTB、模組和 BTF。由 [`z01r/linux-7.4`](https://github.com/eyesblue/z01r-linux/tree/z01r/linux-7.4) 分支編譯（Linux 7.4 加上以提交形式整合的所有 Z01R 修改），不再附帶補丁檔。[核心補丁清單](KERNEL-PATCHSET.zh-TW.md) |
| [`firefox-v4l2-z01r` 9.1-r0](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports/device/testing/firefox-v4l2-z01r)（選用） | Firefox 在 Venus 上會退回軟體解碼。加入私有的 FFmpeg 補丁版、替換用函式庫和啟動器。[說明](#firefox-硬體解碼) |

## Firefox 硬體解碼

`firefox-v4l2-z01r` 是選用套件，不在映像裡，內容有三部分：

- **私有的 FFmpeg 9.1**，放在 `/usr/lib/firefox-v4l2`。Firefox 只接受 V4L2 解碼器輸出的 DMABuf（`DRM_PRIME`）畫面，官方 FFmpeg 給的是記憶體映射的 NV12，所以 Firefox 在第一格之後就放棄硬解。補丁改為輸出 DMABuf、支援跳轉、保持時間戳正確、丟掉 VP9 的隱藏影格，並一次送入多個封包。系統的 FFmpeg 不受影響。
- **替換用的 `libmozavcodec.so`**。Firefox 會先用內建的軟體解碼器處理 VP8 和 VP9，而且沒有設定可以改。這個函式庫把這兩個解碼器藏起來，其餘功能轉給 Firefox 原本的函式庫。
- **啟動器 `firefox-v4l2`**。它從 `/usr/lib/firefox-v4l2/app` 啟動 Firefox；這個目錄由指向已安裝 Firefox 的連結和替換用函式庫組成。Firefox 更新時，apk 觸發腳本會自動重建；如果版本不符，啟動器會改開原本的 Firefox。

2026-12-16 在手機上以 Firefox 162、核心 p61-r33 測試：打包後的版本以硬體播放 720p60、1080p60 的 H.264 和 1440p60 的 VP9 片段，跳轉正常，解碼程序約用 0.1 顆核心。從 `@z01r` 正式安裝後，YouTube 1440p60 和 4K60（VP9）也都是硬體解碼。在無螢幕的工作階段中約有 12–25% 掉格，4K60 最多。要確認是否硬解，可看 `RDD Process` 有沒有開著 `qcom-venus-decoder` 的影片裝置（見 `/sys/class/video4linux/video*/name`，編號每次開機可能對調）。

如果 Firefox 改用新的 FFmpeg 主版本，或改變載入這些函式庫的方式，這個套件就要重新建置。

## 相依解析與服務所有權

裝置 systemd APK 的溫控 udev 規則只改 CPU trip points。OTG 角色與 USB-C 接頭保護、PMI8998 電池溫度保護由核心驅動和 DT 管理，套件負責周邊、DHCP 和 gadget 等執行期整合。[實測與所有權](USB-POWER.zh-TW.md)

- 裝置主套件使用 Nura／Alpine 的網路、Bluetooth、韌體、圖形及開機基礎套件。iOS 配對工具透過既有的 `cmd:idevicepair` provider 選入。
- systemd 子套件固定已配對的核心、韌體、initramfs、mkinitfs、board profile、sensors、BuffyBoard、qbootctl、rmtfs 和 tqftpserv；另明確加入 Bash、pipewire-pulse、pipewire-spa-bluez、wireplumber-systemd、BlueZ。preset 預設關閉 qbootctl，由安裝驗證決定何時標記 A 槽。
- OpenRC 選入相應的 BlueZ、NetworkManager、elogind、韌體、DHCP、recovery 子套件；runlevel、zram 設定和 USB APK hook 由該路徑提供。`firmware-asus-z01r-openrc` 的 `install_if` 根據同版主包和 OpenRC 觸發，loader/FastRPC 另有依 init 系統選入的子套件。
- 選裝 Xfce 加入 Xfce、XInput、XRandR、XEV 及 IIO 整合。14-r27 手動安裝曾缺 `xf86-input-libinput`，補裝才恢復觸控。公開配方仍未宣告這項額外相依。[主控台與桌面](BOOT-SERVICES.zh-TW.md)

套件建成只表示有 APK 產物。要確認手機實際使用哪個版本，須讀回已安裝的套件、設定檔或 unit 的所有者，以及從實際 boot 映像解出的 initramfs。這一點曾用來發現 resolver 選回上游 initramfs，以及 M= 編譯後誤封裝舊模組。

## 曾比對的 Nura／Qualcomm 共用套件

| 候選 | 證據與採用決定 |
| --- | --- |
| `swclock-offset 0.3.0-r0` | QEMU 的正常 RTC 計數可用偏移量復原時間。RTC 歸零、資料損毀與禁止回撥可信時間的案例未達標，安裝 hook 又加入第二個開機時鐘服務。保留 Z01R 持久時間。 |
| `alsa-ucm-conf-sdm845 3-r0` | 可滿足虛擬套件相依，仍需要 ASUS profile。耳機 HPH mode 順序不同，USB 音訊 profile 數較少。保留通用 UCM 與 ASUS profile。 |
| PulseAudio 和 PipeWire | 隔離環境比較安裝、卸載、虛擬 PCM 播放及錄音。PipeWire／WirePlumber 用一份伺服器提供 PulseAudio 相容協定。當時 OpenRC Xfce 留在經驗證的 PulseAudio，後來的 systemd Console 採用現成 PipeWire。 |
| `soc-qcom 16-r0` | 簽署索引和 APK 都顯示硬相依 bootmac、swclock-offset、tqftpserv。排除 bootmac 的交易解析失敗，OpenRC 自動子套件也會加入 runlevel 項目。改為選入經核對的各共用套件。 |
| `soc-qcom-modem 16-r0` | OpenRC hooks 一併啟用 UIM 選擇、GNSS、通話、IMS；部分路徑固定 QRTR 節點或需未完成的 SIM、音訊驗證。保留 rmtfs、tqftpserv、remoteproc 和核心 PD mapper。ModemManager 另行比對。 |
| `soc-qcom-qbootctl 16-r0` | 共用與板級兩個 OpenRC 服務可能同時啟用。合成 GPT 測試中，僅檢查 `_a` 仍會在 RAM 試開寫入。保留共用 binary，systemd 持久安裝另設驗證門檻。 |

評估包含直接及間接相依、虛擬 provider、`replaces`、自動子套件與安裝 hooks。結果對應當時固定版本。[Nura 共用配方][qcom] · [SDM845 UCM][ucm] · [qbootctl][qbootctl] · [PipeWire 相容協定][pulse]

## 建置、簽章與更新

- 早期 CI 失敗包含 APKBUILD 格式、來源檔執行權限、shallow clone 缺比較基底，以及 chroot 或 Git 所有權不符。修正配方和環境，僅在解包後的測試目錄設必要的執行權限。當時的候選通過 17 項 pytest、六項 initramfs 測試及七個 strict aports build，後續改動各自驗收。
- 初版套件庫部分 APK 報 `UNTRUSTED signature`，因 APK 與索引用不同金鑰簽署，當時測試端只裝索引的公鑰。從 APK 簽章成員找到缺少的公鑰，用標準 APK 路徑驗證通過。
- mkinitfs 和 Go vendor 來源封存需符合配方 SHA-512。Nura／Alpine 通用套件由已簽署版本提供，不同時間的 edge 索引可能解出不同版本。
- 14-r27.1 將手機端 Fastboot 捷徑、`@z01r` 套件庫與公鑰放入映像。初始 GitHub Pages 索引包含 33 個已驗簽 APK，microSD 驗證索引與選裝套件；完整映像則由 Releases 發布。核心原地升級、initramfs 重建、A 槽冷開和回退仍需獨立驗收。
- 14-r27.2 調整公開映像內的首次登入密碼，沿用 14-r27.1 的開機映像。已核對匯出的帳密、檔案系統和配對，整套映像尚待重新刷機驗收。[映像發布](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2) · [已簽署 APK 索引](https://eyesblue.github.io/z01r-linux/apk/aarch64/APKINDEX.tar.gz)
- `linux-asus-z01r` p61-r6 與 `device-asus-z01r` 14-r30（2026-12-07，只上 `@z01r`，沒有新映像）：Venus 解碼依 60 fps 估算時脈（補丁 0027），並加入使用者空間電池溫度保護，先暫停充電、再限制 CPU／GPU。[配方](https://github.com/eyesblue/z01r-linux/tree/z01r/battery-thermal/device/testing) · [電池保護](USB-POWER.zh-TW.md#使用者空間電池溫度保護14-r30)
- `linux-asus-z01r` p61-r15 與 `device-asus-z01r` 14-r41（2026-12-08，只上 `@z01r`，沒有新映像）：補丁 0028–0046（取自 next-20261120 的 SoC 強化、SPMI 經 PDC 喚醒、震動馬達驅動與 DT 修正、APR 只有標頭的封包、FastRPC 每次開機只指派一次 SDSP 保留區、SLPI shutdown-ack、USB PD 2.0 並要求 5 V／3 A），並恢復 `CONFIG_INPUT_QCOM_PMI8998_HAPTICS=m`，震動馬達重新可用。device 14-r41 讓 rmtfs 不帶 `-s`，關機時不再停止數據機。[配方](https://github.com/eyesblue/z01r-linux/tree/z01r/battery-thermal/device/testing) · [補丁清單](KERNEL-PATCHSET.zh-TW.md) · [USB PD](USB-POWER.zh-TW.md#usb-pd-供電合約p61-r15)
- `device-asus-z01r` 14-r42（2026-12-08，只上 `@z01r`）：systemd 版直接相依 `swclock-offset`、`swclock-offset-systemd`、`swclock-offset-z01r` 0.3.0-r2，RTC 時間保存隨裝置套件出貨。不再出貨 `z01r-persistent-time.service` 及其 preset；升級時 postmarketos-base-systemd 的 trigger 會移除舊的啟用連結，並對 swclock 服務套用 preset。initramfs 的時間 hook 偵測到 swclock 就跳過。OpenRC 版維持 `z01r-persistent-time`。手機實測：升級後重開，關機寫入偏移量，開機 6.7 秒從 RTC 還原時間，之後 NTP 同步。
- `device-asus-z01r` 14-r43（2026-12-08，只上 `@z01r`）：開機時接著 dock，USB 控制器處於主機模式，`a600000.usb` 不會出現，`z01r-usb-gadget` 原本會等 20 秒後失敗，拔掉 dock 後也不會重試。現在服務加上 `ConditionPathExists`，主機模式下改為略過而不是失敗；新增的 udev 規則會在控制器出現時啟動服務、消失時停止服務；控制器已經解除綁定時，stop 也不再失敗。手機實測：切到裝置模式後 2 秒內 usb0 就緒，切回主機模式後服務正常停止，滑鼠恢復。
- `linux-asus-z01r` p61-r16 與 `device-asus-z01r` 14-r44（2026-12-08，只上 `@z01r`）：補丁 0047 不再讓所有音訊 codec 驅動都開著除錯輸出。sdm845 Makefile 裡給 TAS2557／TAS2559 驅動的兩行 `-DDEBUG` 套用到整個 codecs 目錄，造成 tfa98xx、rt5663、wcd934x 等驅動在播音時印出每一次暫存器讀寫。現在這個定義只作用在那兩個驅動。device 14-r44 只是改釘新核心。手機實測：開機後沒有任何 codec 除錯輸出，兩顆喇叭擴大器仍正常啟動。
- `linux-asus-z01r` p61-r18 與 `device-asus-z01r` 14-r46（2026-12-08，`@z01r` 與預製映像 14-r46）：充電變快。補丁 0048 讓充電器輸入上限依 USB PD 合約設定；沒有 PD 時，依 Type-C 標示的電流（1.5 A／3 A）提高上限。原本只看 BC1.2 偵測結果。補丁 0049 在設定上限時讓 PMI8998 進入高電流模式；原本晶片停在 USB 2.0 模式，不論接什麼充電器都不會超過 500 mA。手機實測接 5 V／3 A 的 PD 充電頭，輸入上限變成 3 A，電池以約 1.5 A 充電（電池快充上限），以前插著充電電量還會下降。PD 只提供 5 V／0.5 A 的充電頭，或電壓撐不住的 USB-A 充電頭，仍然充得慢。device 14-r46 改釘新核心。
- `device-asus-z01r` 14-r47 與 `device-asus-z01r-sensors` 1-r6（2026-12-09，`@z01r` 與預製映像 14-r47）：Alpine edge 把 `hexagonrpcd` 0.4.0-r3 換成 r4（只改了 OpenRC 腳本）。sensors 1-r5 的精確版本釘選讓 `apk upgrade` 卡在衝突，配方分支也裝不出根檔案系統。來自 Nura／Alpine 鏡像的套件（hexagonrpcd、iio-sensor-proxy、libssc、qbootctl、rmtfs、tqftpserv、wireless-regdb）改成最低版本；本分支自己編的套件仍精確釘選。
- `device-asus-z01r` 14-r48（2026-12-09，`@z01r` 與預製映像 14-r48）：`postmarketos-ui-buffyboard-systemd` 仍精確釘選 Nura 鏡像的 `4-r0`，和 hexagonrpcd 是同一種風險，現改為 `>=4-r0`。新增 [`tools/z01r-check-pins.sh`](../../tools/z01r-check-pins.sh)，檢查每個精確釘選都指向 `@z01r` 已發布的套件，每次發布與建置映像前都會先執行。
- `device-asus-z01r` 14-r49（2026-12-09，`@z01r` 與預製映像 14-r49）：把 14-r27.1 只放在映像裡、或從來沒有的兩項設定放進套件。`device-asus-z01r-systemd` 安裝 `/usr/bin/reboot-bootloader`，重開進 Fastboot（一般使用者經 sudo）；14-r48 上輸入 `fastboot` 會顯示 `ash: line 0: fastboot: not found`，舊名稱也和 android-tools 的電腦端工具同名。`device-asus-z01r` 安裝 polkit 規則，讓 `netdev` 群組從任何登入都能管理 NetworkManager；原本 SSH 或 USB 串列登入沒有座位，nmtui 會因 `Not authorized to control networking.` 而連不上。[已知問題與解法](../INSTALL.md#已知問題與解法)
- `device-asus-z01r` 14-r50（2026-12-10，`@z01r` 與預製映像 14-r50）：不再使用自己的 msm-firmware-loader 分支版。官方 1.10.0 已在掛載 tmpfs 前先建立 `/run/msm-firmware-loader`，這是 1.9.0-r2 分支版唯一的修改；另外會替裝置樹每個 `firmware-name` 前綴都建立連結，舊版只取第一個。Z01R 第一個值是沒有目錄的 `asus-zs620kl`，所以 1.9.0 只做出無用的 `target/target` 連結，`z01r-board-data` 得自己補建 `qcom/sdm845/asus-zs620kl`；1.10.0 會自己建立，`z01r-board-data` 看到已存在就略過。`device-asus-z01r-systemd` 改為相依 postmarketOS 套件庫的 `msm-firmware-loader>=1.10.0-r1`，1.9.0-r2 仍留在 `@z01r` 供退回。實機上 adsp、cdsp、slpi 與數據機都啟動，Wi-Fi 板級資料與原廠 MAC 正常，加速度計可用，沒有失敗的服務。
- `device-asus-z01r` 14-r51 與 `postmarketos-initramfs-z01r` 3.12.5.1-r5（2026-12-10，`@z01r` 與預製映像 14-r51）：USB gadget 的 `bmAttributes` 改回 configfs 與官方預設的 `0x80`。2026-11-24 稽核警告時，initramfs 和 `z01r-usb-gadget` 都改成 `0xa0`（宣告遠端喚醒），用來消除 DWC3 的 `remote wakeup not configured`。結果 u_ether 會為手機送出的每個封包叫醒睡眠中的主機：一台睡眠的 Mac 在 3.5 小時內被叫醒約 150 次，每次喚醒都讓 USB 網路重新連線、ACM getty 重啟（共 156 次）。改回 `0x80` 後，主機睡眠時會出現該錯誤，封包等主機恢復再送。過夜測試發現已知問題：Mac 醒來後沒有恢復這個裝置，USB 網路和串列一直不通，直到拔插 USB 線或重啟 `z01r-usb-gadget`。[說明](../HARDWARE.md#已知核心訊息dwc3-a600000usb-remote-wakeup-not-configured)
- `device-asus-z01r-board-profile` 1-r5 與 `device-asus-z01r` 14-r52（2026-12-13，`@z01r` 與預製映像 14-r52）：Xfce 自動轉向改成選用。`-xfce4` 子套件仍會讓觸控對齊 Xfce 目前的畫面方向（`z01r-xfce-touch-rotation.py`），但 `z01r-xfce-autorotate.py` 在沒有 `~/.config/z01r/autorotate` 時直接結束。`/usr/bin/z01r-autorotate on|off|status` 以各帳號為單位設定，並在目前的工作階段啟動或停止自動轉向。iio-sensor-proxy 只讓作用中的本機工作階段取用加速度計（polkit 的 `net.hadess.SensorProxy.claim-sensor` 只有 `allow_active`），所以從 SSH 執行 `monitor-sensor` 會出現 `Not Authorized: Sensor claim not allowed`，`on` 只會存下設定。`device-asus-z01r-systemd` 以 `=1-r5` 鎖定 board-profile，因此升為 14-r52，其餘沒有變動。
- `device-asus-z01r` 14-r53（2026-12-13，`@z01r` 與預製映像 14-r53）：系統日誌改成只存記憶體。`device-asus-z01r-systemd` 安裝 `/usr/lib/systemd/journald.conf.d/90-z01r-volatile-journal.conf`（`Storage=volatile`、`RuntimeMaxUse=32M`）。原因是核心預設 THP `always`：journald 用 mmap 開啟日誌檔，檔案以 2 MB 大頁快取，每寫一行要改到幾個不同的大頁，寫回時整頁寫出，實測一行約 6.4 MB，待機一天約 5.5 GB。postmarketOS 的 OpenRC 版（busybox syslogd `-C4048`）和 Android 也都把日誌放在記憶體。`/usr/bin/z01r-persistent-log on|off|status` 在 `/etc/systemd/journald.conf.d/95-z01r-persistent-log.conf` 寫入或移除 `Storage=persistent` 後重啟 journald，供追查當機時暫時寫到磁碟。
- `linux-asus-z01r` p61-r23 與 `device-asus-z01r` 14-r58（2026-12-15，`@z01r` 與預製映像 14-r58）：9 V USB PD 與充電控制。補丁 0050–0054：接頭另外宣告 9 V／1.67 A，任何電壓都依 PD 合約電流設定輸入上限；USB 輸入電壓範圍只在開機時設為原廠的 5–9 V，接著線時不改寫；BC1.2 偵測（APSD）在 PD 合約成立或重跑兩次後當成 SDP，不再每秒重跑把上限打回 500 mA；USB 輸入恢復時重新套用上限；新增 `charge_control_limit`（0–3，對應原廠 `qcom,thermal-mitigation` 的不限／1500／1000／500 mA）與 `charge_behaviour` 的 `inhibit-charge`。`z01r-battery-thermal` 改用這兩者：41／43／45°C 分段限流、48°C 停充（電量 25 % 以下不停充），USB 仍供電給手機。之前以暫停 USB 輸入停充，電池會負擔整支手機的耗電。[說明](USB-POWER.zh-TW.md#使用者空間電池溫度保護14-r58)
- `linux-asus-z01r` p61-r33 與 `device-asus-z01r` 14-r68（2026-12-15，`@z01r` 與預製映像 14-r68）：Venus H.264 硬體編碼修正。補丁 0055：CAPTURE buffer 至少配置成韌體回報的大小（1080p 時 GStreamer 要求 2,076,672 bytes，韌體要 2,088,960 bytes，太小時韌體回 `0x1008` 而主線驅動靜靜忽略，結果沒有任何輸出）；結束標記改用真正配置、有映射的 buffer，不再送假位址 `0xdeadb000`（韌體讀到後回 `0x1001`、SMMU 錯誤並當機）；Venus 中斷每秒超過 2 萬次時停用，避免準位觸發的中斷風暴佔滿 CPU0 拖垮儲存。`device-asus-z01r` 只是改鎖新核心。[說明](../HARDWARE.md#venus-硬體編碼器一幀都編不出來結束時讓整支手機卡死14-r68-已修正)
- `device-asus-z01r` 14-r69（2026-12-16，`@z01r` 與預製映像 14-r69，核心同為 p61-r33）：USB 網路預設改用 NCM。`deviceinfo_usb_network_function` 為 `ncm.usb0`，`z01r-usb-gadget` 預設 `ncm`，裝置的 initramfs 模組清單由 `usb_f_ecm` 改為 `usb_f_ncm`。修正 Mac 睡過之後 USB 網路不會恢復的問題。Windows 10 沒有 NCM 驅動，需設定 `z01r_usb_network=ecm`。[說明](../HARDWARE.md#14-r69-起-usb-網路預設用-ncm)
- `linux-asus-z01r` p61-r37 與 `device-asus-z01r` 14-r73（2026-12-18，`@z01r` 與預製映像 14-r73）：補丁 0056–0061 修正外接電源 USB-C hub 的供電互換循環，以及偵測不到 USB 拔線。`device-asus-z01r` 新增 `21-factory-ethernet-mac.conf`（有線網卡用原廠 MAC）與 `60-z01r-s16.conf`（內建音效固定 16 位元），`z01r-usb-gadget.service` 會帶起 `unudhcpd@usb0.service`，`z01r-power-key.py` 在主控台重繪後再次關閉面板。[說明](../HARDWARE.md#14-r73-修正的問題usb-c-hub拔線偵測有線網路喇叭與螢幕)
- `device-asus-z01r` 14-r75 與 `postmarketos-initramfs-z01r` 3.12.9.1-r0（2026-12-18，`@z01r` 與預製映像 14-r75，核心同為 p61-r37）：tty1 改用 `agetty --issue-file /etc/issue` 取代 `--noissue`，再次顯示「Welcome to Nura!」，網路變動也不會重印登入提示（util-linux #4306；Redmi Note 8 Pro 移植用同樣的修法）。開機程式套件併入上游 3.12.9（預設模組清單多 `libcomposite`、`mmc_block`、`uas`，修正兩個錯字）。
- `linux-asus-z01r` 7.4.0-r1、`device-asus-z01r` 14-r77／14-r78 與 `postmarketos-mkinitfs` 2.12.2-r2（2026-12-22，`@z01r`；預製映像 14-r78）：配方併入官方 pmaports main（`e54224c09`）；mkinitfs 保留 Z01R 的模組索引修正，並在 `/usr/lib/firmware` 變動時觸發；`msm-firmware-loader` 改用上游配方。核心改用 Linux 7.4 正式版（sdm845-linus），所有 Z01R 修改以提交形式放在 `z01r/linux-7.4`，並開啟 `CONFIG_NFT_REDIR=m`。裝置套件讓 Wi-Fi 防火牆放行 mDNS（`/etc/nftables.d/50-z01r-mdns.nft`）、按電源鍵關螢幕時面板斷電並在關機前還原亮度、USB ACM getty 設定 `TERM=vt220`，並鎖定新核心。14-r75 以前的映像把 `msm-firmware-loader` 標成 `@z01r`；一般 `apk upgrade` 不受影響，但用本地 apk 檔安裝時可能失敗（[說明](../INSTALL.md#用本地-apk-檔安裝時-msm-firmware-loader-衝突)）。14-r78 映像不再替它加標籤。
- `linux-asus-z01r` 7.4.0-r2、`device-asus-z01r` 14-r81（2026-12-22，`@z01r` 與預製映像 14-r81）：Venus 編碼器串流期間保持供電；熱點 DNS 改由 systemd-resolved 回答。
- `linux-asus-z01r` 7.4.0-r4、`device-asus-z01r` 14-r83（2026-12-24，只上 `@z01r`）：喇叭功放停止時的死結與殘留工作；反覆開關熱點不再讓 systemd-resolved 停在失敗狀態。
- `linux-asus-z01r` 7.4.0-r31、`device-asus-z01r` 14-r112、`device-asus-z01r-board-profile` 1-r7、`device-asus-z01r-sensors` 1-r8、`z01r-server-recovery` 2-r5（2026-12-30，`@z01r` 與預製映像 14-r112）：手機用到的驅動逐一檢查與修正（[紀錄](CONCURRENCY-AUDIT.zh-TW.md)、[提交清單](KERNEL-COMMITS-R31.md)）。`CONFIG_QCOM_SPMI_RRADC=y`，充電驅動不必等模組載入。`z01r-battery-thermal` 依電池使用時間降低充電電壓，電池耗盡時正常關機。裝置套件新增 `61-z01r-headphones.conf`（耳機優先於喇叭）、`panic=10`、`linux-firmware-rtl_nic` 相依，USB `MaxPower` 改為 500 mA。UCM 新增有線耳麥麥克風，耳機音量改由軟體調整，左右聲道才會一致。感測器套件的 `92-z01r-sensors-slpi.rules` 讓羅盤與加速度計不再隨音訊 DSP 重啟而消失。看門狗提早啟動並自動重啟。
[ports]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b
[device]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r
[profile]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-board-profile
[sensors]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-sensors
[firmware]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/firmware-asus-z01r
[encoder]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/ath10k-bdencoder
[initfs]: https://github.com/eyesblue/z01r-linux/tree/365f56a4869105f1ce41aacafdeacd281e69b7fe/device/testing/postmarketos-initramfs-z01r
[recovery]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/z01r-server-recovery
[buffy]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/buffybox
[loader]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/msm-firmware-loader
[mkinitfs]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/postmarketos-mkinitfs
[kernel]: https://github.com/eyesblue/z01r-linux/tree/994570c5b4551c41cdcb080405438c27f0d14c05/device/testing/linux-asus-z01r
[qcom]: https://gitlab.nura.eco/nura/pmaports/-/raw/de1349cd985fbf47d7fc293ea0f2017a5ec78494/device/community/soc-qcom/APKBUILD
[ucm]: https://gitlab.com/sdm845-mainline/alsa-ucm-conf/-/tree/1b8d290e5aa2ca16b7f2fa8d74910ad19ef88b3a
[qbootctl]: https://github.com/linux-msm/qbootctl/tree/0.2.2
[pulse]: https://docs.pipewire.org/page_man_pipewire-pulse_1.html
