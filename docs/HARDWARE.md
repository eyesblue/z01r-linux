# ASUS ZenFone 5Z 硬體支援與驗收

[English](HARDWARE.en.md) · [安裝指南](INSTALL.md) · [完整移植歷程](porting/HISTORY.zh-TW.md)

本頁適用 ZS620KL／Z01R。實測結果依功能、版本和測試方式列出。公開 14-r27.2 使用 14-r27.1 的開機映像並通過映像檢查，以下硬體驗收則包含不同時期的開發版、已安裝核心與公開映像。

## USB、充電與溫度保護

2026-12-23～30 把手機用到的驅動逐一檢查並修正，全部收在核心 7.4.0-r31／裝置套件 14-r112。修正內容、測試結果與已知問題見[驅動檢查紀錄](porting/CONCURRENCY-AUDIT.zh-TW.md)。

| 功能 | 手機實機驗收 | 適用範圍 |
| --- | --- | --- |
| USB 2.0 OTG | 7.4 #35 實測鍵盤、滑鼠、隨身碟直連、手機供電 Hub（Host／Source）及外供電 Hub（Host／Sink）。隨身碟、卡片資料寫入及讀回一致。讀卡機正常，RTL8153 取得 IP 並連到閘道。#48 在 A 槽安裝版從手機供電 Hub 切回 Mac，Device／Sink、充電和 USB SSH 在同次開機恢復。 | USB 2.0 High-Speed。USB 3 裝置可退回 USB 2，USB-C 無原生 DisplayPort／HDMI。 |
| USB 網路及串列 | NCM 網路／SSH（14-r69 起預設，可改 ECM）、ACM 串列可用。 | USB 枚舉、主機網卡、IP 和 SSH 需分別判定。 |
| USB-C 充電與接頭保護 | 基本充電、OTG 後回到 Sink 曾實測。手機上的軟體故障案例確認 Source 關閉且維持鎖定，乾燥回復後 Sink 可充電、ECM 可用。5 V／1.5 A 設定已帶低功耗滑鼠。 | 實體過熱、進水、短路／過流及持續 1.5 A 實際負載尚未驗證。 |
| 電池溫度保護 | 讀回 PMI8998 硬體 hard JEITA，SMBX 實作六區軟體 JEITA。手機中斷 Fuel Gauge 時停充、重綁後恢復。7.4 #31 另實測三次 PM stop／readback／restore。 device 14-r30 起另有使用者空間保護；14-r58 起為 41／43／45°C 分段降低電池充電電流、48°C 停充、43／45／47°C 限制 CPU／GPU、60°C 關機。14-r112 起依電池使用時間把充電電壓由 4.3575 V 降到 4.30／4.25 V（滿 12／18 個月），電量耗盡時正常關機。 | 尚未量測電池真實冷／熱門檻或休眠全程持續充電。 |
| SoC 溫控 | 14-r26 實際 CPU 負載驗證 75／78°C 降頻、110°C 臨界門檻仍保留。早期實機以軟體溫度驗證 CPU／DDR、GPU 上下兩區；GPU 上限 710→675 MHz 後回復。PMIC、UFS 和 RF PA 溫度已讀回。 | UFS／PA 65°C 是通知事件。GPU 長時間真實負載和完整電源組合另驗。 |
| 休眠、實體鍵 | RTC 與電源鍵喚醒曾實測。選定 s2idle 案例復測觸控／BLE、Wi-Fi、USB SSH、SSC、充電及外供電 Hub。短按息屏／喚亮、長按關機及 Xfce 音量鍵已測。 | 長時間待機、全部 Hub 與 charging 組合、watchdog 觸發重啟及恢復外電另驗。 |

[OTG、接頭保護與 JEITA 證據](porting/USB-POWER.zh-TW.md) · [CPU 負載與降頻](BUILD-R26.md#2026-12-02-自建映像實機驗收)

### 已知核心訊息：`dwc3 a600000.usb: remote wakeup not configured`

自 14-r51 起，手機用 USB 線接著電腦、而電腦進入睡眠時，`dmesg` 和 `journalctl -p err` 可能出現這行。它是 err 等級，訊息本身無害，14-r69 改用 NCM 後仍會出現；但如果它在電腦醒著時仍持續出現，表示 USB 連線卡在暫停狀態，USB 網路已經斷了，處理方式見下方「14-r51 已知問題」。

**訊息由來**
- 手機用 USB 當網路卡（ECM 或 NCM）時，核心的共用網路層 `drivers/usb/gadget/function/u_ether.c` 有「喚醒主機」功能。原始碼註解把它比作 WOL（Wake-on-LAN）。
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

### 14-r73 修正的問題：USB-C hub、拔線偵測、有線網路、喇叭與螢幕

核心 p61-r37（補丁 0056–0061）與裝置套件 14-r73 修正以下問題。已安裝的手機執行 `sudo apk update && sudo apk upgrade` 後重開機即可。

| 現象 | 原因 | 修正 |
| --- | --- | --- |
| 先把 hub 插到手機、再接上 hub 電源，USB 約每 2 秒斷線重連一次 | 供電角色互換（PR_SWAP）途中，兩端短暫都是受電端。PMI8998 Type-C 硬體判成拔除並忘記插頭方向，手機送出的 PS_RDY 因此得不到回應，連線重設後又重來 | 補丁 0060：連線期間由軟體固定 CC 接點，與原廠驅動相同。0056–0059 另外補齊原廠的暫存器解鎖、500 ms 放電等待、CC 判定時間與 5 V 慢速啟動；單靠這四項不能解決斷線 |
| 拔掉電腦的線後，手機仍顯示 `configured`、`usb0` 仍有線路，並持續記錄 `remote wakeup not configured` | `dwc3-qcom-legacy` 一直保留 VBUS 覆寫，使用 USB role switch 的板子沒有任何程式會解除，控制器看不到拔線 | 補丁 0061：USB 角色變成 none 時解除覆寫 |
| 接過 hub（或接著 hub 開機）後改接電腦，電腦只拿到 `169.254.x.x` | USB 網路服務重新啟動時，沒有一併啟動發 IP 的 `unudhcpd@usb0` | `z01r-usb-gadget.service` 加上 `Wants=unudhcpd@usb0.service` |
| 部分 USB 有線網卡有 IPv6 卻沒有 IPv4 | postmarketOS 預設把有線網卡換成虛擬 MAC；使用通用 `cdc_ether` 驅動的某些晶片只收寄給原廠 MAC 的封包 | `21-factory-ethernet-mac.conf` 讓有線網卡使用原廠 MAC。路由器會看到真實 MAC |
| 喇叭音量 100% 仍很小聲 | PipeWire 選用 24 位元（`S24_LE`）時，QDSP6 播放路徑小聲約 48 dB | WirePlumber 規則把內建音效固定為 16 位元。這是避開問題，核心的 24 位元路徑尚未修正 |
| 關螢幕後只有背光關閉，面板仍在運作；睡眠醒來時背光亮著沒有畫面 | 螢幕鍵盤停止時切換主控台，核心又把面板打開 | `z01r-power-key.py` 發現面板仍開著時再關一次。關螢幕時的整機耗電由約 0.58 W 降到 0.32 W（拔線、Wi-Fi 開啟） |

**實測**（2026-12-17～18，Mac 與兩款外接電源的 hub）：原本 12 次供電互換全部失敗，修正後都一次成功，約 0.7–0.9 秒，hub 沒有斷線；插頭兩面都測過。hub 外接電源、100M 網卡雙向滿載 55 分鐘沒有斷線（p61-r35）。實際拔線後 UDC 回報 `not attached`。接著 Mac 睡一整晚（5 小時）沒有斷線，醒來後 3 秒內恢復（p61-r36）。

**限制**：

- 只靠手機供電時，同一個 hub 雙向滿載約 45 秒後斷線一次並自行恢復，原因未確定。大量傳輸請接上 hub 的電源。
- 拔掉 hub 的電源時，手機約 1.8 秒後重新供電，hub 上的裝置約 2～7 秒恢復。
- 超過 1.5 A 的對外供電尚未測試。桌面環境（Xorg）關螢幕走不同路徑，這次沒有改動。

### 14-r69 起 USB 網路預設用 NCM

14-r51～14-r68 用 ECM 時，Mac 睡過之後 USB 網路不會自己恢復（見下節）。14-r69 起 initramfs 和 `z01r-usb-gadget` 都改用 NCM，`bmAttributes` 維持 `0x80`，所以手機也不會叫醒電腦。

**實測**：2026-12-12 用暫時設定讓 Mac 睡 30 分鐘，2026-12-16 用 14-r69 正式套件讓 Mac 睡約 2 分鐘，醒來後 USB 網路都自己恢復，不需拔插。 2026-12-17 再讓 Mac 睡一整晚（約 6 小時，期間 macOS 自行短暫喚醒共 24 次，單次連續睡眠最長約 17 分鐘），每次喚醒後都不需拔插，USB 網路在 12 秒內穩定可用。

**電腦支援**：macOS 和 Linux 接上就能用。**Windows 10 不會自動套用 NCM 驅動**，要手動指定一次：

1. 在「裝置管理員」找到沒有驅動的 NCM 裝置，按右鍵選「更新驅動程式」。
2. 選「瀏覽電腦上的驅動程式」→「讓我從電腦上的可用驅動程式清單中挑選」→「網路介面卡」。
3. 製造商選 Microsoft，型號選「UsbNcm Host Device」，出現警告時按「是」。

2026-12-18 在一台 Windows 10 電腦上實測：手動指定後電腦取得 `172.16.42.2`，ping 和 SSH 到手機都正常。從手機 ping 電腦沒有回應，是 Windows 防火牆的預設行為。

**改回 ECM**（接其他沒有 NCM 驅動的電腦時；Windows 沒有內建 ECM 驅動，改了也不能用）：先從 Wi-Fi SSH 或手機本機執行，再重開機。

```sh
sudo mkdir -p /etc/conf.d
echo 'z01r_usb_network=ecm' | sudo tee /etc/conf.d/z01r-usb-gadget
sudo reboot
```

刪除這個檔案再重開機就回到 NCM。這個設定只影響系統啟動後的服務，開機最初幾秒的 initramfs 仍是 NCM。改回 ECM 後，下節的睡眠問題也會回來。2026-12-17 在刷入 14-r69 映像的手機上依說明改成 ECM 並重開：Mac 自動連線，USB SSH 可用（手機到 Mac 約 40 MB/s），序列埠仍在；刪除設定再重開後回到 NCM。

### 14-r51 已知問題：電腦睡眠後 USB 網路不會自己恢復

> 14-r69 改用 NCM 後已解決。以下適用於 14-r51～14-r68，以及自行改回 ECM 的情況。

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
- 實例：2026-12-14 追查 [Venus 編碼器當機](#venus-硬體編碼器一幀都編不出來結束時讓整支手機卡死14-r68-已修正)時，事先開了 `z01r-persistent-log on`，強制關機重開後仍能用 `journalctl -b -1` 看到當機前的完整經過。要注意的是，如果當機原因會讓儲存卡住（例如這次的中斷風暴），日誌只會寫到儲存卡住之前，之後的訊息（包括關機過程）不會留下；只存記憶體時則什麼都不會留下。
- 升級前的舊日誌留在 `/var/log/journal`，仍可用 `journalctl` 讀取。

**自行檢查**：把下面的 `loop0p2` 換成 `findmnt -no SOURCE /` 顯示的裝置名稱，等 1 分鐘不操作後執行：

```sh
d(){ awk '$3=="loop0p2"{print $10}' /proc/diskstats; }
a=$(d); logger -t iotest test; sleep 40; b=$(d); echo "$(( (b-a)/2 )) KB"
```

結果有好幾 MB，代表還沒升級到 14-r53，或開著 `z01r-persistent-log on`。待機時仍有約 8 KB/s（約 0.7 GB／天）的寫入，來自其他程式，與日誌無關，仍在觀察。

### 14-r57 以前的問題：只用 5 V 充電、接電腦常停在 500 mA、過熱停充時電池反而放電（14-r58 已修正）

14-r58（核心 p61-r23）一次修正下面五個問題。完整的溫控表與 PD 設定見 [USB、充電與溫控](porting/USB-POWER.zh-TW.md#使用者空間電池溫度保護14-r58)。

#### 1. PD 充電頭只用 5 V

**現象**：接支援 9 V 的 PD 充電頭，仍只協商到 5 V，輸入最多 5 V／3 A，充電頭的快充能力用不到。

**原因**：p61-r15 為了解決 Mac 的 PD 3.0 重置迴圈，把接頭宣告的供電需求（sink PDO）改成只有 5 V／3 A 一組。原廠 ASUS 的設定其實有 5 V／3 A、9 V／3 A、12 V／2.25 A 三組，並在策略上把 9 V 限制在 1.67 A。

**修正**（補丁 0050、0051）：
- 接頭另外宣告 9 V／1.67 A，操作功率維持 15 W，和原廠 9 V 的上限相同。
- 驅動在任何電壓下都依 PD 合約的電流設定輸入上限，原本只在 5 V 時套用。
- **不要求 12 V**：原廠允許的 USB 輸入電壓範圍（PMI8998 `USBIN_ADAPTER_ALLOW_CFG`，0x1360）是 5–9 V（值 `0x08`），開機時設定一次，之後不再改。我們也照做。
- **開發中踩到的問題**：中間版本曾在每次接上充電器時改寫這個範圍（拔掉時改回只收 5 V，接上 PD 時改成 5–9 V）。結果每次改寫都會讓 PMI8998 重新偵測充電器類型，接 Mac 時偵測一直沒有結果，電流停在 500 mA。改回「只在開機時設定、接著線時絕不改寫」後就正常了。
- PD 版本仍維持 2.0。原廠的 Qualcomm policy engine 也是先以 PD 3.0 開始，來源不支援 PPS 時降為 2.0，所以原廠接 Mac 時同樣是 PD 2.0。主線 TCPM 沒有這個降級邏輯，直接用 3.0 會遇到 p61-r15 修掉的 Mac 重置迴圈。

**實測**：支援 9 V 的 PD 充電頭協商為 9 V，輸入上限 1650 mA；拔掉改接 Mac，再接回 PD，2 秒內重新協商到 9 V。

#### 2. 接電腦（Mac）熱插拔時常停在 500 mA

**現象**：手機接 Mac 的 USB-C 埠，PD 合約是 5 V／3 A，但輸入上限停在 500 mA，電池只充進約 0.4 A。`usb_type` 一直是 `Unknown`。

**怎麼查到**：每 2 秒記錄一次充電器狀態，發現充電器類型偵測（BC1.2 的 APSD）一直沒有結果，驅動每秒重跑一次偵測，每次重跑都把輸入上限重設為 USB 2.0 的 500 mA，所以永遠走不到「依 PD 合約設定 3 A」那一步。

**原因**：上游 `qcom_smbx` 在 APSD 回報未完成（`-EAGAIN`）時，每秒重跑一次，沒有次數上限。原廠 ASUS 驅動（`smb-lib.c`）的做法不同：PD 合約成立時直接關閉 APSD，由 PD 決定電流；其他情況只在特定時機（QC／HVDCP、micro-USB、明確要求）重跑一次。

**修正**（補丁 0052）：PD 合約成立時不重跑；沒有 PD 時最多重跑兩次。之後當成 SDP，輸入上限交給 PD 合約或 Type-C Rp 決定。USB 拔掉時重設計數。

**實測**：Mac 熱插拔，輸入上限 3000 mA，晶片的 AICL 依 Mac 實際供電調到約 2375 mA（原本 500 mA），電池從 82 % 充到 90 %。

#### 3. 溫控恢復充電後，輸入上限沿用暫停前的舊值

**現象**：溫控暫停充電後恢復，輸入上限停在 1650 mA，沒有改成當時接著的 Mac 的 3000 mA。1650 mA 是更早接 9 V PD 充電頭時留下的值。

**原因**：暫停期間 USB 輸入被關閉，驅動把 USB 當成沒接上，跳過設定電流；恢復時驅動沒有重新計算，而且記錄的「上次設定值」和要設的值相同時會略過寫入，所以一直沿用舊值。這次的舊值剛好比較低，沒有危害；反過來（先接 3 A 充電頭，暫停期間換成只能給 500 mA 的電腦埠），恢復後上限可能還停在 3 A，只能靠晶片的 AICL 自動降流。

**修正**（補丁 0053）：USB 輸入一恢復（不論是溫控、使用者或休眠造成的暫停），100 ms 後重新計算並套用輸入上限；USB 離線時清掉記錄的上限，確保下次一定重新寫入。

**實測**（真實過熱，2026-12-14）：電池 41.0°C 暫停充電；暫停期間把 Mac 換成 PD 充電頭；降到 38.8°C 恢復，約 10 秒內核心記錄 `input current limit 1650 mA (… PD at 9000 mV)`，依新充電頭重新設定。

#### 4. 過熱停充時，電池反而要負擔整支手機的耗電

**現象**：14-r30 到 14-r57 的溫控在電池 41°C 時暫停充電。實際過熱測試中，暫停的 20 分鐘裡電池一直在放電，45°C 時仍以約 1.3 A 放電，電量從 97 % 掉到 88 %，溫度不易下降。另外，41°C 就完全停充、43°C 才開始降頻，順序也不合理：充電一下子從全速變成零，沒有中間段。

**原因**：舊版溫控用「暫停 USB 輸入」來停止充電（寫 `status`，驅動設定 USBIN suspend）。USB 輸入一關，手機的耗電全部改由電池供應；放電本身也會讓電池發熱，等於越暫停越熱。原廠 ASUS、Pixel 等手機的做法是**只停止對電池充電，USB 照樣供電給手機**，並且先分段降低充電電流。

**修正**：
- 核心（補丁 0054）新增主線 Linux 標準的兩個充電控制介面：
  - `charge_control_limit`（0–3）：分段降低電池充電電流，數值用原廠 ASUS `qcom,thermal-mitigation` 的不限／1500／1000／500 mA；
  - `charge_behaviour` 的 `inhibit-charge`：只停止對電池充電，USB 輸入照常供電。
  - 兩者都由軟體 JEITA 的 worker 套用，和溫度區間的限制取較小值；`thermal_protection` 會顯示目前的 `charge_limit` 與 `charge_inhibit`。
- `z01r-battery-thermal`（device 14-r58）改用這兩個介面：41／43／45°C 分段降到 1.5／1.0／0.5 A，48°C 停止充電電池，CPU 降頻維持 43／45／47°C，60°C 關機不變。溫度門檻參考同代 SDM845 手機（Pixel 3 約 39–42°C 開始降、48°C 停充；OnePlus 6 在 45°C 降到 750 mA）。原廠的 `thermal-engine` 設定檔在 `vendor` 分割區裡是加密格式，無法直接讀出原廠門檻。
- 電量 25 % 以下不停充、降到 20 % 一定恢復，因為老化電池低電量時負擔整機可能斷電。

**實測**（2026-12-14，電量 60 %、9 V PD 充電頭）：

| 設定 | 充電上限 | 實測電池電流 | 狀態 |
| --- | --- | --- | --- |
| 不限制 | 1.5 A（JEITA 快充上限） | 1.54 A | 充電中 |
| `charge_control_limit` 2 | 1.0 A | 1.03 A | 充電中 |
| `charge_control_limit` 3 | 0.5 A | 0.54 A | 充電中 |
| `inhibit-charge` | — | 0.01 A | `Not charging`，USB 仍 `online=1` |
| 恢復 | 1.5 A | 1.54 A | 充電中 |

停充時電池電流接近 0，不再放電。新門檻在真實發熱情境下的分段尚未完整重測。

#### 5. 除錯注意：不要讀 PMIC 的 regmap debugfs

追查第 2 個問題時，曾用 `grep` 一次讀取 `/sys/kernel/debug/regmap/*/registers`（包含 PMIC 全部暫存器），手機當場重開。讀取某些 PMIC 暫存器本身有副作用（例如清除狀態或觸發硬體動作），整批讀取不安全。需要暫存器值時，改在驅動裡用 `dev_dbg`／`dev_info` 記錄特定暫存器。

## 顯示、儲存、通訊及周邊

| 功能 | 手機實機驗收 | 適用範圍 |
| --- | --- | --- |
| 螢幕、觸控與桌面 | DSI 螢幕、背光、FT8716 觸控、Console／BuffyBoard、Xfce／LightDM、X11 四向螢幕及觸控對齊。 | 14-r27 手動 Xfce 安裝須補 `xf86-input-libinput`，補裝後觸控恢復。 |
| 圖形與影片 | Adreno 630 的 Freedreno GBM 與 Turnip Vulkan 通過。Venus 另有 30 幀 2560×1440 H.264 實機硬解，以 `v4l2m2m-copy` 輸出 NV12。 p61-r6 起，1080p60 H.264 在 Parole（GStreamer `v4l2h264dec`、`xvimagesink`）播放流暢，Venus 200 MHz。4K30 H.264 以免複製 DMABuf 可解到 37.6 fps，但測過的顯示路徑（xvimagesink、glimagesink、mpv `v4l2m2m-copy`）都只有 10–18 fps。 | 測試版本的 mpv 預設軟解，須明確啟用。長時間硬解另驗。硬體**編碼**自 p61-r33（14-r68）起可用，輸入須為 NV12，見 [Venus 硬體編碼器](#venus-硬體編碼器一幀都編不出來結束時讓整支手機卡死14-r68-已修正)。 |
| UFS、microSD | 已驗證配對的內部 A 槽與獨立 microSD 開機。內建 microSD 槽已寫入、同步並直接讀回校驗。 | 基本資料比對和整碟／長時間壓測分開。 |
| 內建 Wi-Fi | WCN3990、2.4／5 GHz、本機一般使用者 `nmtui`、區網 SSH、DHCP／DNS／HTTPS 和重開後自動連線。已核對工廠 MAC 及校正資料。 | 法規域及頻道受地區和 AP 影響，USB 串列授權和本機 seat 不同。 |
| 藍牙鍵鼠及耳機 | Logitech M585／M590、Apple 巧控鍵盤有實際輸入與重連。QCY AilyPods 入盒取出可用 A2DP 播放，14-r27 標準包測過無登入重開及短 s2idle 回復出聲。 | 耳機麥克風及 PAN 資料面尚待驗收。 |
| 喇叭、麥克風及 3.5 mm | 內建左右／雙聲道確實出聲、內建麥克風有錄音；3.5 mm 驗證插拔、左右聲道及 Apple 耳麥播放。 | 14-r112 起有線耳麥可收音（只確認音量，沒有聽錄音內容），線控中間鍵可用，插上耳機自動切換輸出。Android 規格線控的音量鍵與三段耳機沒有測；Apple 耳機的音量鍵不是電阻式，沒有作用。WCD934x TX11 回授與已驗的內建收音是不同路由。 |
| 動作、光學、震動 | SSC 加速度、陀螺儀、磁力及融合方向，Xfce 自動旋轉（board-profile 1-r5 起為選用，預設關閉，用 `z01r-autorotate on` 開啟）。正面光線／接近、背面 RGB 皆讀到 raw 變化。早期 Console 關屏時 BuffyBoard 觸控震動停止也有觀測。 | 照度校準、接近事件、羅盤絕對精度與完整震動模式尚待驗。 |

[核心顯示與 USB](porting/KERNEL-DISPLAY-USB.zh-TW.md) · [音訊、GPU 與感測修正](porting/KERNEL-IO.zh-TW.md) · [套件、網路與藍牙](porting/CONNECTIVITY.zh-TW.md)

### Venus 硬體編碼器：一幀都編不出來，結束時讓整支手機卡死（14-r68 已修正）

p61-r33（device 14-r68）起，Venus H.264 硬體編碼可以正常使用。14-r58 以前（核心 p61-r23 以前）的核心仍有這個問題，請先升級再使用編碼器。

#### 現象

- 用 GStreamer `v4l2h264enc` 以 NV12 編碼（例如 `videotestsrc ! video/x-raw,format=NV12,width=1920,height=1080 ! v4l2h264enc`），一幀都編不出來，看起來只是一直在等。
- 約 1 分鐘後（GStreamer 逾時、送出結束標記時）整支手機變得很慢，load average 超過 20，關機時卡住（畫面出現藍牙 `memdump timeout`），只能長按電源鍵強制關機。
- 硬體**解碼**不受影響。

日誌（2026-12-14，p61-r23，`z01r-persistent-log on`）：

```
arm-smmu 15000000.iommu: Unhandled context fault: fsr=0x402, iova=0xdd757700, fsynr=0x33, cbfrsynra=0x10b0, cb=9
qcom-venus aa00000.video-codec: no valid instance(pkt session_id:ff, pkt:21001)
qcom-venus-encoder aa00000.video-codec:video-core1: enc: event session error 0
qcom-venus aa00000.video-codec: SFR message from FW: Exception: TID = Unknown IP = 0x91e0 FA = 0xdfc00058 cause = 0x10
```

之後依序出現：Venus 中斷（GIC 206）每秒約 4.9 萬次、IO 壓力 43 %、I2C 匯流排停擺、`blk_mq_timeout_work` 與 RCU stall。日誌在 RCU stall 後停止寫入，因為儲存已經卡住。OnePlus 6T（同樣是 SDM845）在 7.4 主線核心也有同樣的錯誤位址，所以這是主線 Venus 驅動在 SDM845 編碼上的問題，不是 ASUS 韌體（`VIDEO.VE.5.2-00051`，和 linux-firmware 的 venus-5.2 同一系列）的問題。

#### 原因

三個主線驅動的問題疊在一起：

1. **輸出（CAPTURE）buffer 太小，韌體全部拒收。** 驅動照應用程式要求的大小配置輸出 buffer，1080p 時 GStreamer 要 2,076,672 bytes；但韌體回報的需求（bufreq）是 2,088,960 bytes。韌體對每一個太小的輸出 buffer 回報 `SESSION_ERROR 0x1008`（`HFI_ERR_SESSION_UNSUPPORTED_SETTING`），而主線驅動把這個錯誤當成不嚴重、不印出也不中止。結果韌體吃了 3 張輸入就停住，沒有任何輸出。
2. **結束標記用了假位址。** 編碼結束（EOS）時，驅動送給韌體一個空的結束 buffer，位址是寫死的 `0xdeadb000`，這個位址在 SMMU 裡沒有映射。韌體會去讀它，回報 `SESSION_FATAL 0x1001`，接著觸發 SMMU 錯誤並當機。解碼器很早就改用一塊真正配置、有映射的 buffer，只有編碼器還留著假位址。
3. **韌體當機後的中斷風暴拖垮整支手機。** Venus 的中斷是準位觸發，韌體一直死著，中斷就一直響，前段（hard IRQ）每秒被呼叫數萬次，把 CPU0 佔滿；CPU0 上的區塊 IO 工作搶不到時間，UFS 逾時、RCU stall，整支手機卡死。

#### 怎麼查到

用一系列只供測試的核心（p61-r24～r32，未發布）逐步加上追蹤：記錄每個送給韌體的 HFI 命令與設定項目、韌體回傳的事件與錯誤碼、每類 buffer 的需求。r26 看到 4 次 `0x1008`，r27 確認二十多項編碼設定都被接受、被拒的是 4 個輸出 buffer，r28 把輸出 buffer 加大後韌體開始輸出 H.264，但在結束時回報 `0x1001`、資料欄是 `0xdeadb000`，接著 SMMU 錯誤，與 12-14 的當機一致。

#### 修正

核心補丁 `0055-media-venus-fix-encoding-with-the-SDM845-v4-firmware.patch`（p61-r33）：

- 輸出 buffer 至少配置成韌體回報的大小。
- 結束標記改用真正配置、有映射的 buffer（和解碼器相同的做法）。
- 在 Venus 中斷的最前端加上速率保護：每秒超過 2 萬次就停用這個中斷。觸發時影片編解碼要重開機才能恢復，但手機不會再被拖垮。正常編碼每秒只有數百次中斷，不會誤觸。這個保護在實測中沒有被觸發過，屬於預防措施。

#### 實測（2026-12-15）

- 正式版 p61-r33（只含 0055）：以一般帳號（`video` 群組）跑 1920×1080、1080×2246（直向）、2246×1080（橫向）NV12 各 60 張，重複兩輪，全部輸出 H.264 Baseline，ffmpeg 解碼 0 錯誤，結束標記正常，沒有 SMMU 或韌體錯誤，Venus 中斷總共 839 次。
- 含同一修正的測試核心：1080×2246 NV12 直接送入編碼器約 137 fps；以 30 fps 連續編碼 3 小時 9 分鐘（329,516 張），沒有錯誤。

#### 使用注意

- **權限**：一般帳號要在 `video` 群組才能開啟 `/dev/video*`。預製映像的 `user` 預設不在，請執行 `sudo addgroup user video`，重新登入後生效（systemd 使用者服務要重開機才會拿到新群組）。
- **輸入只能是 NV12**：SDM845 韌體不接受 RGB 輸入。送 RGBA8888 時，韌體在查詢 buffer 需求時回 `0x1002` 並發生 `Err_Fatal`（驅動會自行恢復，但編碼失敗）；高通原廠驅動也從不送 RGB 給韌體，而是在使用者空間轉換。畫面類來源（螢幕、相機的 RGB）要先轉成 NV12：
  - CPU：GStreamer `videoconvert n-threads=2`，前後加 `queue`，1080×2246 約 126 fps；不加 `queue` 只有約 76 fps。
  - GPU：把來源 DMA-BUF 匯入 EGL，用 shader 直接寫進編碼器以 `VIDIOC_EXPBUF` 匯出的 NV12 buffer（Y 當 `R8`、UV 當 `GR88`），1080×2246 約 130 fps，CPU 每張約 1 ms。
  - 例：wayvnc／neatvnc 1.0.4 的 V4L2 編碼路徑只送 RGB，日誌會出現 `Failed to find a proper pixel format`，然後退回不壓縮的傳輸。
- **輸入 buffer 有對齊**：NV12 的 stride 對齊 128、Y 行數對齊 32（1080×2246 時 stride 1152、Y 2272 行，UV 從 2,617,344 bytes 開始）。直接使用 V4L2 的程式要在 OUTPUT 佇列用 `VIDIOC_S_SELECTION`（`V4L2_SEL_TGT_CROP`）設定實際畫面大小，否則輸出會是對齊後的大小，右側與下方多出綠邊。
- **buffer 數量**：`VIDIOC_REQBUFS` 實際配置的 CAPTURE buffer 可能比要求的多，程式要以回傳的 `count` 為準（neatvnc 1.0.4 照要求的數量開陣列，會寫出界而當掉）。
- **幀率上限 480**：GStreamer caps 的 framerate 設得更高（例如 `1000/1`）會協商失敗（not-negotiated）。
- **X11 螢幕擷取速度**：Xorg（modesetting + glamor）下 `ximagesrc` 在 1080×2246 約只有 25 fps，瓶頸是從 GPU 讀回畫面，不是編碼器。要更快需要免複製的路徑（DRI3 取得 pixmap 的 DMA-BUF 交給 GPU 轉換）。

## 尚待功能驗收

主鏡頭、廣角與前鏡頭拍攝、閃光燈／OIS、指紋辨識、NFC、SIM、通話、簡訊、行動數據與 GNSS 尚未列入可用功能。相關 binding、數據機／QRTR 枚舉及原廠驅動屬已有的整合證據。已觀察到正常卸載與同步、電源鍵關機，也有個別版本關機後再次開機的紀錄。長時間完全關機、watchdog 實際重啟和斷電恢復仍需獨立驗證。 [完整版本與驗證條件](porting/HISTORY.zh-TW.md)
