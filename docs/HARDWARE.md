# ASUS ZenFone 5Z 硬體支援與驗收

[English](HARDWARE.en.md) · [安裝指南](INSTALL.md) · [完整移植歷程](porting/HISTORY.zh-TW.md)

本頁適用 ZS620KL／Z01R。實測結果依功能、版本和測試方式列出。公開 14-r27.2 使用 14-r27.1 的開機映像並通過映像檢查，以下硬體驗收則包含不同時期的開發版、已安裝核心與公開映像。

## USB、充電與溫度保護

| 功能 | 手機實機驗收 | 適用範圍 |
| --- | --- | --- |
| USB 2.0 OTG | 7.4 #35 實測鍵盤、滑鼠、隨身碟直連、手機供電 Hub（Host／Source）及外供電 Hub（Host／Sink）。隨身碟、卡片資料寫入及讀回一致。讀卡機正常，RTL8153 取得 IP 並連到閘道。#48 在 A 槽安裝版從手機供電 Hub 切回 Mac，Device／Sink、充電和 USB SSH 在同次開機恢復。 | USB 2.0 High-Speed。USB 3 裝置可退回 USB 2，USB-C 無原生 DisplayPort／HDMI。 |
| USB 網路及串列 | ECM 網路／SSH、ACM 串列可用，另有同台手機和 Mac 的 NCM 實測。 | USB 枚舉、主機網卡、IP 和 SSH 需分別判定。 |
| USB-C 充電與接頭保護 | 基本充電、OTG 後回到 Sink 曾實測。手機上的軟體故障案例確認 Source 關閉且維持鎖定，乾燥回復後 Sink 可充電、ECM 可用。5 V／1.5 A 設定已帶低功耗滑鼠。 | 實體過熱、進水、短路／過流及持續 1.5 A 實際負載尚未驗證。 |
| 電池溫度保護 | 讀回 PMI8998 硬體 hard JEITA，SMBX 實作六區軟體 JEITA。手機中斷 Fuel Gauge 時停充、重綁後恢復。7.4 #31 另實測三次 PM stop／readback／restore。 device 14-r30 另加使用者空間保護：41°C 停充、43／45／47°C 限制 CPU／GPU、60°C 關機，已用假溫度檔實機驗證。 | 尚未量測電池真實冷／熱門檻或休眠全程持續充電。 |
| SoC 溫控 | 14-r26 實際 CPU 負載驗證 75／78°C 降頻、110°C 臨界門檻仍保留。早期實機以軟體溫度驗證 CPU／DDR、GPU 上下兩區；GPU 上限 710→675 MHz 後回復。PMIC、UFS 和 RF PA 溫度已讀回。 | UFS／PA 65°C 是通知事件。GPU 長時間真實負載和完整電源組合另驗。 |
| 休眠、實體鍵 | RTC 與電源鍵喚醒曾實測。選定 s2idle 案例復測觸控／BLE、Wi-Fi、USB SSH、SSC、充電及外供電 Hub。短按息屏／喚亮、長按關機及 Xfce 音量鍵已測。 | 長時間待機、全部 Hub 與 charging 組合、watchdog 觸發重啟及恢復外電另驗。 |

[OTG、接頭保護與 JEITA 證據](porting/USB-POWER.zh-TW.md) · [CPU 負載與降頻](BUILD-R26.md#2026-12-02-自建映像實機驗收)

### 已知核心訊息：`dwc3 a600000.usb: remote wakeup not configured`

自 14-r51 起，手機用 USB 線接著電腦、而電腦進入睡眠時，`dmesg` 和 `journalctl -p err` 可能出現這行。它是 err 等級，訊息本身無害；但如果它在電腦醒著時仍持續出現，表示 USB 連線卡在暫停狀態，USB 網路已經斷了，處理方式見下方「14-r51 已知問題」。

**訊息由來**
- 手機用 USB 當網路卡（ECM）時，核心的共用網路層 `drivers/usb/gadget/function/u_ether.c` 有「喚醒主機」功能。原始碼註解把它比作 WOL（Wake-on-LAN）。
- 電腦睡眠時會讓 USB 匯流排暫停（suspend）。之後手機只要有封包要送，u_ether 就呼叫 `usb_gadget_wakeup()`，請 USB 控制器 DWC3 向電腦發出遠端喚醒。
- DWC3 的 `dwc3_gadget_wakeup()`（`drivers/usb/dwc3/gadget.c`）會先檢查電腦是否允許遠端喚醒。不允許時，它印出這行訊息並放棄喚醒。

**觸發條件**（三項同時成立）
1. 手機以 USB device 模式接著電腦。
2. 電腦睡眠，USB 匯流排進入暫停。
3. 手機在 USB 網路介面 `usb0` 上有封包要送出，例如 avahi 的 mDNS 公告或回應、systemd-resolved 的 LLMNR、IPv6 鄰居探索或 DHCP 回覆。

在 USB 連接埠恢復之前，手機每次要送封包都會再試一次，所以會持續出現：2026-12-10 到 11 一夜實測約每 20 秒一行，共 1148 行（見下方「14-r51 已知問題」）。沒接 USB，或手機接的是充電器，都不會出現。

**設計目的**
- 遠端喚醒讓 USB 裝置在有資料時把睡眠中的主機叫醒。電腦允許與否，由 USB 設定描述元的 `bmAttributes` 決定：
  - `0x80`：不宣告遠端喚醒。這是 configfs 和官方 postmarketOS 的預設值。
  - `0xa0`：宣告遠端喚醒。電腦在睡前會用標準的 `SET_FEATURE(DEVICE_REMOTE_WAKEUP)` 啟用它。
- DWC3 印出這行訊息，是要提醒開發者：功能驅動要求了喚醒，但主機沒有啟用。

**這個專案的取捨：兩種設定各有代價**

| 設定 | 好處 | 代價 |
| --- | --- | --- |
| `0xa0`（14-r50 以前） | 電腦睡過之後，手機一有封包就叫醒電腦，USB 網路和 USB 串列一直可用。 | 手機的每個背景封包都會叫醒電腦。2026-12-10 實測，一台睡眠的 Mac 在 3.5 小時內被叫醒約 150 次；USB 網路因此反覆重新連線，USB 串列 getty 重啟 156 次。 |
| `0x80`（14-r51，官方預設） | 手機不會叫醒電腦。實測一夜，Mac 被 USB 裝置喚醒（`USB2_wake`）的次數是 0。 | 電腦睡過之後，USB 網路和 USB 串列不會自己恢復（見下節）。核心也會持續記錄這行訊息。 |

2026-11-24 改成 `0xa0` 時，紀錄寫的目的是消除這行訊息。但它實際上也讓 USB 網路撐過電腦睡眠：當時 p61 測試等了約四小時，仍能經 USB SSH 連線。14-r51 改回 `0x80` 時沒有先評估這一點，是過夜測試才發現的。

### 14-r51 已知問題：電腦睡眠後 USB 網路不會自己恢復

**現象**
- 手機用 USB 接著 Mac，Mac 睡過一次之後，Mac 上連手機的網卡（例如 `en40`）變成 `status: inactive`、沒有 IP，`ssh user@172.16.42.1` 逾時。Mac 醒來、開始使用後也不會恢復。
- USB 串列 `/dev/cu.usbmodem…` 走同一條 USB 連線，同樣不通。
- 手機端看起來正常：`usb0` 是 UP、carrier 為 1，UDC 狀態是 `configured`。但核心每約 20 秒記錄一次 `remote wakeup not configured`。
- 2026-12-10 到 11 實測：Mac 在 23:53 開始睡眠後就斷線，到隔天下午 Mac 已經醒著好幾個小時，仍然沒有恢復，直到手動處理。

**原因**
- Mac 睡眠時會把這個 USB 裝置暫停（suspend）。用 `0x80` 時，手機不能要求喚醒，只能等 Mac 自己恢復這個裝置。
- 實測中 Mac 醒來後沒有恢復這個裝置。手機要送的封包一直送不出去，Mac 也收不到手機的連線狀態，網卡就一直維持 inactive。
- 用 `0xa0` 時，手機一有封包就會喚醒匯流排，所以不會卡住。這正是上表 `0xa0` 那一列的好處。

**如何處理（恢復連線）**，任選一種：
1. 拔掉 USB 線再插回。
2. 從 Wi-Fi SSH 或手機本機登入，執行 `sudo systemctl restart z01r-usb-gadget`。手機會重新接上 USB，電腦重新認到裝置並取得 IP。

USB 串列也走同一條線，斷線時不能用它來處理。

**處理後的結果**
2026-12-11 用第 2 種方法實測：重啟後約 15 秒內，Mac 的 `en40` 恢復 `active`、取得 172.16.42.2，USB SSH 可以登入。

**可能造成的問題**
- 只靠 USB 管理手機（沒有 Wi-Fi）時，電腦睡過之後就會失去連線，必須實際拔插線或在手機本機操作。
- 重新連線時，USB 網路和 USB 串列都會中斷，正在進行的 USB SSH 或序列埠工作階段會斷掉。
- 這行 err 等級訊息出現得很頻繁（實測一夜 1148 行），會擠掉 `dmesg` 緩衝區裡較早的訊息。用 `journalctl -p err` 或監控工具找錯誤時，要先排除它。
- 充電不受影響：實測一夜電池維持 99%、Full。
- 目前只在 Mac（macOS）上觀察過，其他作業系統的電腦睡眠後會不會自己恢復，還沒有測試。
- 修正方向還沒決定：回到 `0xa0`、在手機端偵測到這種狀況時自動重新連線，或維持現狀。

**為什麼不消除這行訊息**
- 這行訊息本身無害。要去掉它又不喚醒電腦，就得修改上游核心的 u_ether 或 DWC3，讓它在主機未啟用時不要求喚醒。為了一行記錄訊息讓核心偏離上游，不值得，也會增加日後同步上游的負擔。
- 要不要回到 `0xa0`，是在「電腦能好好睡」和「USB 網路不斷線」之間取捨，和這行訊息無關。
- 如果上游日後修改這個行為，訊息會隨核心更新自然消失。

### 14-r52 以前的問題：待機時每天寫入快閃記憶體約 5.5 GB（14-r53 已修正）

**現象**：手機放著不用，根分割區每小時仍寫入約 140～280 MB，半夜也不停，一天約 5.5 GB、一年約 2 TB，會加快內部 UFS 的磨損。手機本身運作正常，所以不會察覺。使用 p61-r18 核心的 14-r47 到 14-r52 都受影響（在 14-r52 上實測；更早的版本沒有量測）。

**量測**：用 `sudo` 比較各行程 `/proc/<pid>/io` 的 `write_bytes` 在 5 分鐘內的差值，根分割區共寫入 44 MB，其中 40 MB 來自 `systemd-journald`。但日誌一小時只有約 55 筆，日誌檔總共只有 42 MB，journald 30 秒內只醒來 2 次。用 `logger` 寫 1 行日誌，根分割區就寫入約 6.4 MB；不寫日誌時，40 秒只寫入約 0.45 MB。

**原因**：
- 核心的透明大頁（THP）是 `always`。這是主線 `mm/Kconfig` 的預設，pmaports 裡開了 THP 的 73 個核心有 72 個是 `always`。
- 新版核心的 ext4 支援大區塊快取（large folio），journald 用 mmap 開啟的日誌檔，因此以 2 MB 一塊的大頁快取（`/proc/meminfo` 的 `FileHugePages` 約 835 MB）。
- 寫一行日誌會改到檔頭、資料、雜湊表、entry array 等幾個位置，分散在不同的 2 MB 大頁。寫回時整個大頁寫出，所以一行約 6 MB。
- 暫時把 THP 改成 `madvise`，每行仍有 0.5～1.5 MB，只是減輕。

**修正**（`device-asus-z01r` 14-r53）：日誌改存記憶體，THP 維持預設。
- `device-asus-z01r-systemd` 新增 `/usr/lib/systemd/journald.conf.d/90-z01r-volatile-journal.conf`（`Storage=volatile`、`RuntimeMaxUse=32M`），日誌存在 `/run/log/journal`，重開機清空。postmarketOS 的 OpenRC 版（busybox syslogd `-C4048`，4 MB 記憶體緩衝區）和 Android 的 logcat 也是放在記憶體。
- 改完後實測，寫 5 行日誌的 40 秒內寫入 0.3～0.6 MB，和待機相同。

**使用方式**：
- 要查當機或開機問題時，執行 `sudo z01r-persistent-log on`，日誌會寫到 `/var/log/journal` 並保留到下次開機。查完務必執行 `sudo z01r-persistent-log off`。`z01r-persistent-log status` 顯示目前模式，以及記憶體和磁碟上的日誌大小。
- 只存記憶體時，`journalctl -b -1` 和 `journalctl --list-boots` 只看得到以前存在磁碟的舊開機紀錄。判斷有沒有重開機請看 `/proc/sys/kernel/random/boot_id`。
- 升級前的舊日誌留在 `/var/log/journal`，仍可用 `journalctl` 讀取。

**自行檢查**：把下面的 `loop0p2` 換成 `findmnt -no SOURCE /` 顯示的裝置名稱，等 1 分鐘不操作後執行：

```sh
d(){ awk '$3=="loop0p2"{print $10}' /proc/diskstats; }
a=$(d); logger -t iotest test; sleep 40; b=$(d); echo "$(( (b-a)/2 )) KB"
```

結果有好幾 MB，代表還沒升級到 14-r53，或開著 `z01r-persistent-log on`。待機時仍有約 8 KB/s（約 0.7 GB／天）的寫入，來自其他程式，與日誌無關，仍在觀察。

## 顯示、儲存、通訊及周邊

| 功能 | 手機實機驗收 | 適用範圍 |
| --- | --- | --- |
| 螢幕、觸控與桌面 | DSI 螢幕、背光、FT8716 觸控、Console／BuffyBoard、Xfce／LightDM、X11 四向螢幕及觸控對齊。 | 14-r27 手動 Xfce 安裝須補 `xf86-input-libinput`，補裝後觸控恢復。 |
| 圖形與影片 | Adreno 630 的 Freedreno GBM 與 Turnip Vulkan 通過。Venus 另有 30 幀 2560×1440 H.264 實機硬解，以 `v4l2m2m-copy` 輸出 NV12。 p61-r6 起，1080p60 H.264 在 Parole（GStreamer `v4l2h264dec`、`xvimagesink`）播放流暢，Venus 200 MHz。4K30 H.264 以免複製 DMABuf 可解到 37.6 fps，但測過的顯示路徑（xvimagesink、glimagesink、mpv `v4l2m2m-copy`）都只有 10–18 fps。 | 測試版本的 mpv 預設軟解，須明確啟用。長時間硬解和其他編碼另驗。 |
| UFS、microSD | 已驗證配對的內部 A 槽與獨立 microSD 開機。內建 microSD 槽已寫入、同步並直接讀回校驗。 | 基本資料比對和整碟／長時間壓測分開。 |
| 內建 Wi-Fi | WCN3990、2.4／5 GHz、本機一般使用者 `nmtui`、區網 SSH、DHCP／DNS／HTTPS 和重開後自動連線。已核對工廠 MAC 及校正資料。 | 法規域及頻道受地區和 AP 影響，USB 串列授權和本機 seat 不同。 |
| 藍牙鍵鼠及耳機 | Logitech M585／M590、Apple 巧控鍵盤有實際輸入與重連。QCY AilyPods 入盒取出可用 A2DP 播放，14-r27 標準包測過無登入重開及短 s2idle 回復出聲。 | 耳機麥克風及 PAN 資料面尚待驗收。 |
| 喇叭、麥克風及 3.5 mm | 內建左右／雙聲道確實出聲、內建麥克風有錄音；3.5 mm 驗證插拔、左右聲道及 Apple 耳麥播放。 | 有線耳麥收音與線控仍待驗。WCD934x TX11 回授與已驗的內建收音是不同路由。 |
| 動作、光學、震動 | SSC 加速度、陀螺儀、磁力及融合方向，Xfce 自動旋轉（board-profile 1-r5 起為選用，預設關閉，用 `z01r-autorotate on` 開啟）。正面光線／接近、背面 RGB 皆讀到 raw 變化。早期 Console 關屏時 BuffyBoard 觸控震動停止也有觀測。 | 照度校準、接近事件、羅盤絕對精度與完整震動模式尚待驗。 |

[核心顯示與 USB](porting/KERNEL-DISPLAY-USB.zh-TW.md) · [音訊、GPU 與感測修正](porting/KERNEL-IO.zh-TW.md) · [套件、網路與藍牙](porting/CONNECTIVITY.zh-TW.md)

## 尚待功能驗收

主鏡頭、廣角與前鏡頭拍攝、閃光燈／OIS、指紋辨識、NFC、SIM、通話、簡訊、行動數據與 GNSS 尚未列入可用功能。相關 binding、數據機／QRTR 枚舉及原廠驅動屬已有的整合證據。已觀察到正常卸載與同步、電源鍵關機，也有個別版本關機後再次開機的紀錄。長時間完全關機、watchdog 實際重啟和斷電恢復仍需獨立驗證。 [完整版本與驗證條件](porting/HISTORY.zh-TW.md)
