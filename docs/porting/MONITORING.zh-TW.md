# Z01R 執行狀態監控指南（給在手機上定期巡檢的 Claude）

適用版本：linux-asus-z01r p61-r15、device-asus-z01r 14-r41（2026-12-08）。
這份文件說明要看什麼、正常值是多少、什麼情況算異常、可能是哪裡的資源沒有釋放。所有數字都是 2026-12-08 在這支手機上實測的基準。

---

## 0. 巡檢規則（先讀）

1. **只讀不改**。巡檢時不要重開機、刷寫、安裝或移除套件，也不要停止或重啟服務。發現異常時，整理成報告交給使用者決定。
2. **絕對不要做的事**：
   - 不要 `echo stop > /sys/class/remoteproc/*/state`，任何 DSP 都不行。
     - 停止數據機（4080000.remoteproc）會出現 `port failed halt`，曾有一半機率整機硬重開。
     - 數據機重啟後，Wi-Fi 會壞到重開機為止（ath10k `-22`）。
   - 不要 `systemctl restart rmtfs` 或 `systemctl stop rmtfs`。
   - 不要 `systemctl restart hexagonrpcd-sdsp`，除非使用者同意。
   - 不要結束 xev、rustdesk、lightdm 這幾個行程。
3. **借用除錯功能後一定要關掉**。tracefs 事件和 dynamic debug 只能短時間開。用完要恢復，而且快照腳本的「debug features left on」段落必須是空的。
4. **用相同條件比較**：每次用 `z01r-health-snapshot.sh 30` 取樣 30 秒。結果存成 `~/z01r-monitor/snap-YYYYmmdd-HHMM.txt`，與前一次和本文的基準比較。
5. **注意當下的使用狀態**，會影響數字：
   - 是否停在登入畫面（greeter）或已登入 XFCE；
   - 有沒有接 USB 線或擴充座；
   - 有沒有 RustDesk 或 SSH 連線。
6. **巡檢頻率建議**：
   - 每 30～60 分鐘跑一次快照；
   - 每天比較一次記憶體和 fd 趨勢；
   - 重開機後 5 分鐘內跑一次，確認開機狀態。

---

## 1. 快照工具

腳本在本 repo 的 [`tools/z01r-health-snapshot.sh`](../../tools/z01r-health-snapshot.sh)，請複製到手機的 `~/z01r-monitor/`。

```sh
~/z01r-monitor/z01r-health-snapshot.sh 30 > ~/z01r-monitor/snap-$(date +%Y%m%d-%H%M).txt
```

- 腳本需要 sudo：要讀 dmesg、`/proc/<pid>/fd`、debugfs 和 tracefs。
- 它只會暫時開啟 `sched_process_exec` 事件 30 秒，用來統計啟動了哪些程式，結束後自動關閉。
- 如果該事件原本就是開著的，腳本不會去碰它。

---

## 2. 基準值（登入畫面、接 Mac 或擴充座、待機）

| 項目 | 正常值 | 要回報的門檻 |
|---|---|---|
| uevent 總數 | 每 5～6 秒 1 組（pmi8998-charger + qcom-battery），約 0.4/s | 連續 30 秒超過 2/s，或出現其他裝置大量重複 |
| tcpm-source-psy uevent | 0（插拔當下例外） | 任何持續出現 |
| PD 中斷 msg-rx / msg-tx | 合約建立後不再增加 | 30 秒內增加超過 4 |
| tcpm log 的 SOFT_RESET | 只在插拔時出現 | 未插拔卻持續增加 |
| arch_timer | 約 1600～1700/s（8 核合計） | 超過 4000/s |
| IPI1 Function call | 約 850～1050/s（大多來自 RustDesk 的輪詢） | 超過 3000/s |
| IPI5 IRQ work | 約 150/s | 超過 1000/s |
| a88000.i2c（接頭溫度和濕度保護，ASP1690） | 約 12/s | 超過 50/s，或變成 0（輪詢停止，保護失效） |
| pm-adc5 | 約 3/s | 超過 20/s |
| WLAN_CE_1 | 有 SSH 流量時 5～20/s | 閒置時持續超過 200/s |
| xhci-hcd:usb1 | 接擴充座時約 50/s，沒接時約 0 | 超過 500/s |
| ufshcd | 0～10/s | 閒置時持續超過 100/s |
| 每 30 秒啟動的程式 | flatpak-spawn 約 240、loginctl 約 60、sh 和 cat 各約 30，都來自 RustDesk 本體 | 出現新的高頻程式；focus-fix 相關的 xdotool、xprop 在非登入畫面時出現 |
| systemd-udevd CPU | 低於 1% | 超過 10% |
| rustdesk-focus-fix CPU | 約 0.1% | 超過 2% |
| SUnreclaim | 約 80 MB | 每天成長超過 20 MB，或超過 200 MB |
| MemAvailable | 約 4.6 GB（共 5.4 GB） | 低於 1 GB |
| Swap（zram）使用量 | 0 | 待機時持續超過 500 MB |
| 系統 file handles | 約 3450 | 每天成長超過 500 |
| journal 容量 | 上限 1 GB，滿了會自動輪替 | `journalctl --disk-usage` 超過 1.1 GB |
| 開機 120 秒後的核心訊息 | 只有 USB 插拔訊息（擴充座、滑鼠、r8152 等） | 任何 error、warn、call trace、`-22`、timed out |

---

## 3. 可能有資源沒釋放的地方（逐項檢查）

### 3.1 DSP 和 fastrpc（最重要）
- **背景**：SLPI 或 CDSP 重啟後，fastrpc 曾經因為 SDSP 記憶體區段重複指派失敗（SCM `-22`），導致 rpmsg 裝置無限 add/remove，每秒約 1100 個 uevent。結果 udevd 被拖死，連 USB 滑鼠都沒反應。r11 已修好。
- **檢查**：
  - `/sys/class/remoteproc/*/state` 四個都要是 `running`：adsp、cdsp、slpi、4080000.remoteproc（數據機）。
  - `/dev/fastrpc-adsp`、`-cdsp`、`-cdsp-secure`、`-sdsp` 都要存在。
  - `systemctl show -p NRestarts hexagonrpcd-sdsp` 要維持 0。
  - dmesg 不應出現 `fastrpc`、`qcom_scm`、`Assign memory protection`、`-22`。
  - uevent 裡不應大量出現 `rpmsg` 或 `fastrpc`。
- **若有 DSP 曾經重啟**：`/proc/interrupts` 裡的 `shutdown-ack` 計數會增加，SLPI 在 r14 之後才有接這個中斷。這時要回報，並確認 sensors 還能讀（見 3.7）。

### 3.2 數據機和 rmtfs
- rmtfs 的命令列必須是 `/usr/bin/rmtfs -r -P`，**不能帶 `-s`**。帶 `-s` 會在關機時停數據機，有硬重開的風險。
- 數據機只能由 `z01r-modem.service` 啟動一次。
- dmesg 出現 `port failed halt`、`ath10k_snoc failed to assign msa map permissions` 或 `Assign memory protection call failed -22` 時要立刻回報。這代表數據機曾被重啟，Wi-Fi 可能已經壞了。

### 3.3 RustDesk 和 flatpak 的短命行程
- RustDesk（flatpak 版）每秒約 8 次 `flatpak-spawn --host loginctl`，另外每秒執行 1 次 `sh -c cat`，由 RustDesk 的 frb_workerpool 執行緒發起。這是上游的寫法，屬於已知狀況。
- **要注意的是沒有被回收的行程**：
  - `pgrep -c flatpak-spawn` 和 `pgrep -c loginctl` 平常應該是 0～2。持續上升代表子行程卡住。
  - `ps -eo stat,pid,ppid,comm | awk '$1 ~ /^Z/'` 不應有殭屍行程。
- RustDesk 的 fd 數基準約 52～54。持續成長要回報。
- 經過 xdg-dbus-proxy 和 dbus-broker 的 fd 數：系統 dbus-broker 約 79，使用者的約 45。持續成長要回報。

### 3.4 rustdesk-focus-fix（2026-12-08 改成事件驅動）
- 這是 `/usr/local/libexec/rustdesk-focus-fix`，一個 Python 程式。
- 停在登入畫面時，`pgrep -fc 'xev -root -event substructure'` 必須是 **1**；登入 XFCE 後必須是 **0**。
  - 大於 1 代表 xev 外洩：X 重啟後舊的 xev 沒收掉。
- log 應該只在 session 切換時出現 `Active session class: ...`，以及在 RustDesk 視窗出現時出現 `Hiding RustDesk window`。登出回到登入畫面時，通常會連續出現 1～3 次 Hiding。
  - 如果 Hiding 每秒都在出現，代表 RustDesk 和它互相拉鋸，要回報。
- RSS 約 31 MB，記憶體不應持續成長。
- XFCE 工作階段裡另有一個 `xev -root -event randr`，屬於 `z01r-xfce-touch-rotation.py`，是正常的。

### 3.5 USB Type-C 和 PD
- r15 把 PD 固定在 2.0，sink 改要求 5V/3A。之前用 PD 3.0 接 Mac 時，每約 87 ms 就被 Soft_Reset 一次。
- **檢查**：
  - `/proc/interrupts` 的 `msg-rx`、`msg-tx`，在合約建立後不應增加。
  - `sudo cat /sys/kernel/debug/usb/tcpm-*/log` 不應持續出現 `SOFT_RESET`。注意：讀取這個 log 會清空它。
  - `tcpm-source-psy-*` 的 uevent 應該是 0。
- **充電**：`pmi8998-charger` 的 `CURRENT_MAX` 由 APSD 決定，不看 PD 合約。
  - 接 Mac 時約 500 mA（SDP）。
  - 接擴充座時看到 1.15 A（DCP）。
  - 這兩種都正常，不要誤報成「PD 3A 沒生效」。
- **USB 接頭溫度和濕度保護**（`usb-vbus-regulator@1100`）：
  - 每秒讀一次 ASP1690 和 ADC，所以 a88000.i2c 每秒約 12 次中斷。
  - dmesg 出現 `connector ADC blocked OTG enable`、`OTG enable failed and latched` 或 `connector dry: USB input restored` 時要回報，代表偵測到濕氣或過熱。

### 3.6 udev 和熱插拔
- `systemd-udevd` 的 CPU 應低於 1%。
- `sudo udevadm control --ping` 應在 1 秒內返回。
- 新插的 USB 裝置（滑鼠、鍵盤）要能載入 `hid-generic`，dmesg 會出現 `hid-generic ... Mouse`。

### 3.7 感測器（SLPI）
- `hexagonrpcd-sdsp` 和 `iio-sensor-proxy` 必須是 active。
- 用 `timeout 5 monitor-sensor` 確認有加速度計或光感讀數，這個指令可能需要在使用者工作階段裡跑。

### 3.8 電源鍵和顯示活動監看
- `z01r-power-key.py` 每 1 秒重新掃描一次輸入裝置，每 0.25 秒檢查一次螢幕狀態，CPU 約 1～1.5%。
- 它開啟的 fd 數應該等於目前 USB 和藍牙輸入裝置的數量加上少量固定值。拔掉裝置後 fd 數要跟著下降，否則就是 fd 外洩。

### 3.9 記憶體與核心配置
- 每次快照記下 `SUnreclaim`、`Slab`、`VmallocUsed`、`CmaFree`、`PageTables`。
- 比較 RSS 前幾名的趨勢：Xorg（約 180 MB）、rustdesk（約 177 MB）、wireplumber（約 158 MB）、onboard（約 100 MB）、tailscaled（約 60 MB）。
- lightdm 的 cgroup 記憶體約 240 MB，包含 greeter 和 Xorg。登入、登出多次後，如果每次都增加卻沒有回落，就要回報。
- `loginctl list-sessions` 的數量：每個 SSH 連線都是一個 session，正常會隨連線增減。只增不減就要回報。

### 3.10 除錯殘留
- `grep -l '^1' /sys/kernel/tracing/events/*/*/enable` 應該是空的。
- `/proc/dynamic_debug/control` 裡，typec、tcpm、q6v5、sysmon、fastrpc 等驅動不應有 `=p`。init/main.c 本來就是開的，不用管。

---

## 4. 要監測的不正常事件

### 4.1 核心訊息（`sudo dmesg`）
看到以下任何一種都要回報，並附上前後 20 行：
- `Call trace`、`BUG:`、`WARNING:`、`Oops`、`watchdog: BUG: soft lockup`、`rcu_sched detected stalls`、`hung_task`
- `remoteproc` 加上 `crash`、`fatal`、`watchdog`、`start timed out`、`recovery`
- `qcom_q6v5`、`sysmon`、`port failed halt`、`stop-ack`
- `fastrpc`、`qcom_scm`、`Assign memory protection`
- `ath10k` 加上 `firmware crashed`、`failed`、`msa`；`wlan0: deauthenticating` 一直重複
- `ufshcd` 加上 `error`、`abort`、`reset`；`EXT4-fs error`、`I/O error`
- `Out of memory`、`oom-kill`
- `Bluetooth: hci0:` 一直重複出現（開機時出現 1 次 `Frame reassembly failed` 屬於已知）
- `tcpm`、`typec`、`pdphy` 的錯誤；`OTG`、`connector`、`vbus` 的錯誤
- `thermal` 或 `critical temperature`

開機時出現一次的已知項目，不必回報：
- `Kernel image misaligned`
- `ITS: No ITS available`
- `wcd934x ... has no paths`
- `no backend DAIs enabled for MultiMedia`
- `EXT4-fs (loop0p2): mounting unchecked fs`
- `rtl8153a-4.fw` 載入失敗（擴充座網卡會改用內建韌體）

### 4.2 systemd 和 journal
- `systemctl --failed` 必須是空的。
- 重點服務的 `NRestarts` 和上次相比不能增加。
  - 唯一的例外是 `rustdesk-prelogin`：開機時重啟 1 次是已知的，因為它要等 Xorg 就緒。
- `journalctl --since -1h -p err`：登入時出現 `gkr-pam: unable to locate daemon control file` 是已知的，可以忽略。

### 4.3 溫度和電池
- 電池 `TEMP`（單位 0.1 °C）：正常 30～40 °C。超過 45 °C 要回報，超過 50 °C 要立即回報。
  - `z01r-battery-thermal` 會依 ASUS 的六段 JEITA 規則停止充電。
- CPU 和 cluster thermal zone：待機約 42～44 °C。待機時持續超過 60 °C 要回報。
- 電池 `CAPACITY` 和 `STATUS`：接著電源卻一直是 `Discharging` 而且電量持續下降，要回報。

### 4.4 網路
- `wlan0` 是 UP 且有 IPv4；`tailscale0` 存在。
- 接 Mac 時 `usb0` 是 UP，接擴充座時通常是 DOWN，這是正常的。
- `systemctl is-active NetworkManager wpa_supplicant tailscaled` 都要是 active。

### 4.5 開機和關機
- `qbootctl`：slot _a 必須是 Active、Successful、Bootable 都為 1。
  - 如果 Successful 是 0，連續開機約 7 次後會退回 slot B 的舊測試系統，要立即回報。
- 上一次關機：`journalctl -b -1 | tail` 應該以 `Journal stopped` 結束。
  - 如果最後幾行停在一般運作訊息，代表上次是異常斷電或硬重開，要回報並附上最後 50 行。
- 關機時 DSP 不會被正常停止，會直接被 PSCI 斷電。這是刻意的設計，不是問題。

---

## 5. 回報格式

```
[Z01R 巡檢] 2026-12-08 12:00 （uptime 5h，登入畫面，接 Mac）
結論：正常 / 有 N 項異常
異常：
1. <項目>：<數值>（基準 <值>），<首次出現時間>，<相關 log 摘錄>
趨勢：SUnreclaim 80→85 MB、rustdesk fd 54→54、NRestarts 全部 0
除錯殘留：無
```

不要自行修復，等使用者決定。
