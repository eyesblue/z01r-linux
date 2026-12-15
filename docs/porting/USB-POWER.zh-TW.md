# USB OTG、電池充電與溫度保護

[English](USB-POWER.md) · [硬體支援](../HARDWARE.md) · [驅動移植紀錄](KERNEL-DISPLAY-USB.zh-TW.md)

## USB OTG 實機驗收

ZenFone 5Z 的 USB-C 已驗證 USB 2.0 High-Speed OTG。手機替周邊供電時為資料 Host／供電 Source，搭配本次外供電 Hub 為 Host／Sink，連電腦做 ECM 網路及 ACM 串列則為 Device／Sink。High-Speed 的匯流排上限為 480 Mb/s。USB 3 隨身碟實際以 USB 2 枚舉；板級 DT 限定 High-Speed，沒有原生 DisplayPort／HDMI 輸出。 [公開裝置樹][dt] · [Linux Type-C 角色][typec]

| 實測版本與接法 | 通過項目 |
| --- | --- |
| 2026-11-10 早期 Gen1 RAM 基準 | 5 V／500 mA Source；直連 Logitech 滑鼠輸入，LX-1901 和多層 Hub 枚舉，包括 RTL8153、讀卡機、Sony 隨身碟。隨身碟重插恢復。RTL8153 資料面由後來的 #35 驗證。 |
| 7.4 #35 OTG 直連 | 鍵盤、滑鼠及 Sony 隨身碟均由使用者操作確認，隨身碟另通過 1 MiB 寫入、同步及直接讀回。 |
| 7.4 #35 手機供電 Hub | 讀回 Host／Source；鍵盤、滑鼠與 Sony 隨身碟正常，隨身碟通過 16 MiB 寫入、同步及逐位元組讀回。 |
| 7.4 #35 外供電 Hub | 讀回 Host／Sink，鍵鼠可用，Sony exFAT 完成 8 MiB 讀寫，替換 FAT32 卡通過 16 MiB SHA-256 比對，Hub microSD 槽直接讀取通過。RTL8153 取得 IP，能經該介面連通區網閘道。 |
| 7.4 #43、#48 RAM 開機 | 從 Mac Device／Sink 改接手機供電 Hub，切為 Host／Source。Logitech 滑鼠在 #43 有 3,111 筆事件、#48 有 1,421 筆。接回 Mac 恢復 Device／Sink、充電 online／Good、UDC configured 和 USB SSH。 |
| 7.4 #48 實體 A 槽 | 在正式安裝的同一次開機重測，滑鼠收到 2,958 筆事件。接回 Mac 後 USB SSH、充電 online／Good 恢復，boot ID 和兩槽映像皆維持原值。 |
| Hub 休眠喚醒 | #35 外供電 Hub 的 RTC s2idle 驗證 Wi-Fi、RTL8153、滑鼠與隨身碟恢復。個別故障鍵盤有枚舉或設定錯誤，另一輪藍牙未採到重連觸發點。#48 持久安裝測到 2 秒、16 秒兩次 s2idle 返回，醒後 SSC、USB SSH 與充電可用。 |

早期曾有卡片的分割區僅 16 MiB，FAT 標頭卻宣告約 29.7 GiB，因而發生 I/O 錯誤。換卡並實際做資料比對後才列讀寫通過。板級資料與供電角色相關的故障，另見 [USB 驅動歷程](KERNEL-DISPLAY-USB.zh-TW.md) 與 [USB 網路整合](CONNECTIVITY.zh-TW.md)。

## USB-C 接頭保護

500 mA 早期基準和 1.5 A 設定來自不同映像。早期 1.5 A RAM 候選讀回 5 V／1.5 A Source 設定、VBUS enabled、限值 `1500000 µA`，並實際驅動低功耗 Logitech 滑鼠。公開 p61 的 DT 保留 1.5 A 設定。讀回的是設定上限，尚未量測持續 1.5 A 實際負載。 [公開裝置樹][dt]

PMI8998 OTG 故障 IRQ、ASP1690 接頭溫度與 PM8998 VADC 進水偵測參與保護。故障後關閉並鎖定 Source。確認乾燥且接頭不再告警時，可先恢復 Sink 輸入。第一個自動進水候選把 IIO 的正值成功碼判成失敗，乾燥接頭也鎖定 Source；修正後低功耗周邊恢復。獨立實機測試映像用軟體模擬故障，讀回 VBUS 關閉、滑鼠熄燈、Source 保持鎖定，再經乾燥回復及重新接入 Mac，讀回 Sink／Device、`Charging` 和 ECM。這是實機執行的軟體故障測試。實體加熱、液體、短路與過流門檻未測。

7.4 曾在保護依賴完成前公開 regulator。調整順序，先處理可能失敗的初始化並配置卸載回收，之後才對外提供；IRQ、worker 和 connector recovery 各有清理及同步。PM 恢復重試保留使用者和溫度限制。健康 Sink 的 GEN1 sticky VBUS-detect 僅作診斷，真正故障仍通知 TCPM。 [7.4 充電與角色變更](KERNEL-DISPLAY-USB.zh-TW.md#vbus充電及保護)

## 電池溫度與充電策略

公開 p61 DT 在 PMI8998 SMB2 charger 節點開啟 `asus,soft-jeita`。第一版以根節點 compatible 啟用，bootloader 改成 `qcom,sdm845-mtp` 後導致策略沒有運作；後續改成檢查 charger 節點屬性。SMBX 從 PMI8998 Fuel Gauge 讀取電池溫度和電壓，執行軟體 JEITA，並保留硬體 hard JEITA。電池停充和 USB 接頭、使用者、進水、休眠的 USB 輸入限制分開處理。 [裝置樹][dt] · [SMBX 實作][smbx] · [Fuel Gauge][fg]

| 溫度（套用遲滯前） | 軟體 JEITA |
| --- | --- |
| 低於 0°C | 停充。 |
| 0°C 至未滿 10°C | 快充電流上限（FCC）0.9 A。 |
| 10°C 至未滿 20°C | FCC 1.5 A。 |
| 20°C 至未滿 50°C | 電池電壓 ≤4.25 V 時最高 1.95 A，否則 1.5 A。 |
| 50°C 至未滿 60°C | FCC 1.5 A，浮充電壓（FV）上限 4.0575 V；電池電壓 ≥4.10 V 停充。 |
| 60°C 或以上 | 停充。 |

相鄰區間回復時有低溫側 3／13／23°C、高溫側 47／57°C 的遲滯。FCC 和 FV 還會受電池額定值約束，正常 FV 上限 4.3575 V。策略變更先停充，再寫入兩個限值，兩者成功且該溫區允許才重新啟用。感測器缺失、讀值無效或寫入失敗時，要求停充並重試。開機前 30 秒尚未取得有效溫區時，等 Fuel Gauge 註冊期間可略過預期的缺感測器警告，停充路徑仍執行；停充寫入錯誤會回報。 [SMBX 實作][smbx] · [Linux power supply 單位][power]

### 實機及軟體證據

- **2026-11-11，7.1 衍生電池溫控 rev3**。實機約 33°C 時讀到 band 3、FCC 1.5 A、FV 4.3575 V、`jeita_cfg=0x1f`、`enabled=1`。早期實機已讀回硬體 hard JEITA 冷／熱門檻 0°C／60°C。解除 Fuel Gauge 綁定時讀到 `fcc_ua=0`、`enabled=0`，重綁後回 `1500000`、`enabled=1`。前版卸載曾因 notifier 與 delayed work 未清理而出現 alignment exception；修正解除註冊、同步取消工作、釋放供電引用，且讀取失敗時不使用未初始化狀態，rev3 實測通過。
- **驅動測試與 7.4 回歸**。早期已跑 21 項溫區遲滯及 19 項 worker 軟體測試。7.4 #31 另外通過九項模擬錯誤、三次實機 PM prepare/complete 停充、暫存器讀回與恢復，正常 A 槽開機讀到 band 3 且充電已啟用。實機極端電池溫度與整段休眠持續充電仍未量測。
- **狀態判讀**。`thermal_protection` 顯示目前策略、限值和最後下達的啟用狀態。實際充電需一併看 `power_supply` 的狀態、電流及電壓。如果暫存器通訊失敗，軟體不能確認硬體收到停充命令，硬體 JEITA 仍保持啟用。 [SMBX 實作][smbx] · [完整歷程](HISTORY.zh-TW.md)

## 使用者空間電池溫度保護（14-r58）

`qcom-battery` thermal zone 沒有 trip point，JEITA 只在充電時作用。`z01r-battery-thermal.service`（device 14-r28 加入，14-r58 改寫充電部分）每 5 秒讀一次電池溫度，等級 2 以上改為每秒：

| 電池溫度 | 動作 |
| --- | --- |
| ≥41°C | 電池充電電流 ≤1.5 A |
| ≥43°C | 電池充電電流 ≤1.0 A；大核 ≤1.9968 GHz、GPU ≤596 MHz |
| ≥45°C | 電池充電電流 ≤0.5 A；大核 ≤1.4592 GHz、小核 ≤1.3248 GHz、GPU ≤414 MHz |
| ≥47°C | 大核 ≤1.056 GHz、小核 ≤0.9792 GHz、GPU ≤257 MHz |
| ≥48°C | 停止充電電池，USB 仍供電給手機（電量 25 % 以下不停充；降到 20 % 一定恢復，因為老化電池低電量時可能斷電） |
| 連續三次 ≥60°C | 關機 |

充電電流的三段是原廠 ASUS `qcom,thermal-mitigation` 的 1500／1000／500 mA，透過 p61-r23 新增的 `charge_control_limit`（0–3）設定；停充用 `charge_behaviour` 的 `inhibit-charge`。溫度門檻參考同代 SDM845 手機：Pixel 3 約 39–42°C 開始分段降低充電、48°C 停充，OnePlus 6 在 45°C 降到 750 mA。

14-r57 以前在 41°C 以暫停 USB 輸入停充。這會讓電池負擔整支手機的耗電：實測 45°C 時電池以約 1.3 A 放電，溫度反而不易下降。改用 `inhibit-charge` 後，USB 繼續供電給手機，電池既不充電也不放電。

每一段在進入點以下 2°C 才解除。連續三次讀不到溫度時套用 45°C 的 CPU 限制作為保險，不會因此關機或限制充電。服務啟動和結束時都會把充電恢復為不限制，所以程式異常結束不會讓充電一直被限制。目前狀態：`cat /run/z01r-battery-thermal/state`；充電器實際收到的限制：`cat /sys/class/power_supply/pmi8998-charger/thermal_protection`。

實機測試（2026-12-14，p61-r23、電量 60 %、9 V PD 充電頭）：手動依序設定 `charge_control_limit` 1／2／3 時，電池充電電流為 1.54／1.03／0.54 A；設 `inhibit-charge` 後電池電流約 0.01 A、狀態 `Not charging`，USB 仍 `online=1`；恢復後回到 1.54 A。新門檻是以原廠電流表和其他移植的門檻訂定，實際發熱情境下的分段尚未完整重測。

## USB PD 供電合約（p61-r15）

p61-r14 以前，接頭宣告的 sink PDO 是 5 V／500 mA，這是最早移植 TCPM 時的暫時值，協商版本為 PD 3.0。接 Mac 的 USB-C 埠時，Mac 會在每次 PS_RDY 後約 36 ms 送出 Soft_Reset，接頭每秒重新協商約 12 次，`tcpm-source-psy` 每秒產生約 23 個 uevent。這段時間 PMI8998 PD PHY 沒有收到任何訊息（每輪 `msg-rx` 固定 4 次，`msg-rx-discarded` 沒有增加），而先前用同一台 Mac 測試 PD 2.0 時合約是穩定的。

補丁 0046 設定 `pd-revision = [02 00 01 00]`，並改為要求 5 V／3 A、操作功率 15 W，也就是原廠 ASUS `qcom,default-sink-caps`（5 V/3 A、9 V/3 A、12 V/2.25 A；原廠策略把 9 V 限制在 1.67 A）的第一組。更新後接 Mac 的合約為 `rev2`、5 V／3 A，不再重置，`tcpm-source-psy` 也沒有 uevent；接 VIA USB-C 擴充座同樣穩定。

自 p61-r18 起，SMBX 充電器的輸入上限依 PD 合約設定；沒有 PD 時依 Type-C Rp 的 1.5 A／3 A；都沒有時才依 APSD（SDP 500 mA，DCP／CDP 1.5 A）。補丁 0049 同時開啟 PMI8998 高電流模式；原本晶片停在 USB 2.0 模式，任何高於 500 mA 的上限都不會生效。電源電壓下降時，AICL 仍會降低上限。手機實測：5 V／3 A 的 PD 充電頭上限 3 A，AICL 穩定在約 2.3 A，電池以 1.5 A 充電（JEITA 快充上限）；PD 只給 5 V／0.5 A 的充電頭維持 500 mA；一個 USB-A 充電頭（BC1.2 DCP）被 AICL 壓在 325 mA。充電器日誌的 `input current limit … (BC1.2 …, Type-C …)` 會記錄每次判斷。

自 p61-r23 起，接頭另外宣告 9 V／1.67 A（原廠 9 V 的限制），操作功率仍為 15 W；PD 2.0 不變。不要求 12 V：原廠設定允許的 USB 輸入電壓範圍是 5–9 V，p61-r23 開機時同樣設為 5–9 V，之後接著線時不再改寫（在連線中改寫會讓 PMI8998 重新偵測）。手機實測：支援 9 V 的 PD 充電頭協商為 9 V，輸入上限 1650 mA。維持 PD 2.0 與原廠行為一致：原廠 Qualcomm policy engine 以 PD 3.0 開始，來源不支援 PPS 時降為 PD 2.0，所以原廠接 Mac 時同樣是 PD 2.0。

p61-r23 也修正接電腦時常停在 500 mA 的問題。上游驅動在 BC1.2 偵測（APSD）沒有結果時，會每秒重跑一次，沒有次數上限；每次重跑都把輸入上限打回 500 mA。原廠 ASUS 驅動在 PD 合約成立時不跑 APSD，其他情況也只重跑一次。p61-r23 改為：PD 合約成立時，或重跑兩次仍沒有結果時，當成 SDP 處理，不再重跑，輸入上限改由 PD 合約或 Type-C Rp 決定。實測 Mac 熱插拔時輸入上限 3000 mA，AICL 穩定在約 2.4 A。另外 USB 輸入恢復時會重新套用輸入上限，避免沿用暫停前的舊值。

## CPU、DDR、GPU、UFS 與 RF 溫度

| 路徑 | 已驗證與界線 |
| --- | --- |
| CPU／DDR | 早期驗證 cluster cooling bindings，軟體模擬 96°C 時 cooling state 上升，清除後恢復。14-r26 裝置 systemd udev 規則對八個 CPU 溫區設 75／78°C 被動門檻，保留 2°C 遲滯及 110°C 臨界值。八區讀回均吻合。14-r26 自建映像實機 CPU 負載峰值 81.8°C，大核上限從 2.65 降到 2.25、約 2.00 GHz，卸載後恢復。 |
| GPU | GPU top／bottom 各自有 85°C 被動降頻。實機分別將一區模擬 86°C，兩次 devfreq cooling state 都由 0→1、頻率上限 710→675 MHz，清除後復原。驗證的是實機 thermal 控制路徑，真實 GPU 持續負載仍待測。 |
| PMIC／UFS／RF PA | 實機已讀到合理溫度；UFS／PA 的 65°C 是通知事件，公開板級設定未提供儲存或 PA 的 cooling map。 |
| 影片負載 | 14-r25 以 75／78°C 設定播放近五分鐘 AV1 720p30，峰值 68.3°C、0／8,985 掉幀；更高畫質曾短暫超過 80°C。門檻代表開始降載。另一次 Venus H.264 硬解是不同測項。 |

[CPU 實機負載](../BUILD-R26.md#2026-12-02-自建映像實機驗收) · [udev 規則][udev] · [Venus 與 GPU 驗證](KERNEL-IO.zh-TW.md)
[dt]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/arch/arm64/boot/dts/qcom/sdm845-asus-zs620kl.dts#L5890-L5950
[typec]: https://docs.kernel.org/driver-api/usb/typec.html
[smbx]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/drivers/power/supply/qcom_smbx.c#L777-L877
[fg]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/drivers/power/supply/pmi8998_fg.c
[power]: https://docs.kernel.org/power/power_supply_class.html
[udev]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r/90-z01r-cpu-thermal.rules
