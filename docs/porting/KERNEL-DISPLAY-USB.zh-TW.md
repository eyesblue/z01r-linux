# 顯示、USB-C、充電與休眠核心問題

[English](KERNEL-DISPLAY-USB.md) · [核心補丁清單](KERNEL-PATCHSET.zh-TW.md) · [核心 I/O 和通訊](KERNEL-IO.zh-TW.md)

## 顯示與電源管理

### 從首次黑屏到第一個可用畫面

1. **7.4 初次開機全黑**。將 7.1 開發分支的 MR !150 板級支援移至 7.4 後，Fastboot 回 OKAY，但全黑且沒有可用的核心診斷。當時無證據可認定 panic。對照可開機的 7.1，並只在同組 7.4 kernel/initramfs 更換板級 DTB，確認核心可進入 initramfs。以同機既有基準調整電源、面板、USB 與儲存路徑。 [MR !150][mr150] · [初始整合][initial]
2. **核心啟動後仍一直黑屏**。bootloader 遺留 DPU INTF1 仍掃描舊 framebuffer，Linux 已切換 IOMMU。追蹤取得舊 IOVA 的 SMMU fault、DSI FIFO／HS underflow、命令和 DMA 忙碌，以及首次面板初始化約 4.2 秒。修正辨識 Z01R 的繼承輸出，在 attach IOMMU 前停止，且僅有舊輸出時等待 60 Hz 面板停掃的邊界。這次板級等待為 20 ms；後續將 pending CTL reset 限在已辨識的交接。 [停掃修正][scanout] · [CTL 範圍][ctl] · [交接條件][timing]
3. **失敗嘗試及實測**。延後 DSI video、像素時鐘 latch、只先停 DSI host 均未解決原問題。使用者空間強制 blank/unblank 可暫時恢復，卻掩蓋了初始畫面失敗，因此撤除無條件重設。追蹤候選的首次 DCS 初始化為 0.168 秒，面板電源／訊號讀值 `0x9c`／`0x80`。移除診斷後兩次 RAM 和一次正常開機通過，正常開機 fb0 約 1.28 秒，bootloader 結束仍有短暫黑屏。 [原移植紀錄](../PORTING.md) · [公開核心歷史][source]

### 休眠、interconnect 與 DSI 生命週期

| 問題 | 修法與證據 |
| --- | --- |
| MDSS idle bandwidth 與恢復投票 | 顯示停啟暴露 interconnect 相依。撤回讓 MDSS GDSC 常開的試驗，保留 SDM845 `mdp1-mem` 最小 idle vote，補上釋放與第二段 resume 失敗時的回滾。 [Idle vote][icc] · [回滾][unwind] |
| DSI runtime PM、PHY 失敗及關閉 | 取得 runtime PM 失敗時停止讀暫存器，失敗出口配平引用；PHY setup 失敗即停止 bridge 序列，避免繼續輸出。host poweroff 前同步收掉舊 DSI error work。 [暫存器讀取][pm] · [錯誤工作關閉][shutdown] · [PHY 錯誤][phy] |
| 面板亮度傳輸及 vblank 逾時 | 亮度傳輸失敗也恢復保存的 DSI LPM flags；只在 encoder 已 DISABLED 時略過不可能完成的舊 flush wait，保留正常送出中的超時檢查。 [Panel LPM][lpm] · [停用狀態檢查][flush] |
| Pixel PLL、OPP、CCF、RCG 候選 R31～R36 | 10 nm bonded clock 的已審查改動後來有 revert；曾比較原廠供電、PLL bias、clock parent 與 host 資源壽命。失敗傳輸不一定擁有獨立 OPP vote，盲目 rate-zero 或 rollback 會撤回 host 原有票。R35/R36 跑到註冊後的真實入口，以相同輸入重現舊失敗及候選結果。整組跨層候選未納入發布，建置或故障模型亦不涵蓋面板首幀和硬體休眠。 [時間線](../PORTING.md) · [提交索引][map] |

## USB 2.0、Type-C 與角色切換

### 前期故障與後續架構

- **早期 gadget 逾時與基底誤判**。USB-only QMP PHY aux-clock bridge 讓早期 probe 往前走，卻暴露 gadget 接管/rebind 的另一項競態。v28 恢復已驗證的載入順序及服務所有權。Gen1 r18～r20 試驗的基底又與 v28 開機映像及 rootfs 不一致；先恢復基底才重新隔離 Phase A，不能把最初的開機失敗直接歸因於 Type-C。
- **PMI8998 GEN1 板級整合**。沿用 Gen1 TCPC/TCPM 和 regulator 職責，QUSB2 的 GPIO/pinctrl 和 ADC 設定保留板級範圍。部分接法實測 Device/Sink，另有資料 Host／供電 Sink 的 Hub 規格。一般 Try.SNK 方案已撤回。健康 Sink/Device 可有 sticky VBUS detect 旗標，因此以診斷記錄；真正 fault notifier、TCPM 及安全恢復仍保留。 [公開核心][source] · [GEN1 旗標分級][gen1]
- **DWC3 角色通知與卸載**。角色切換跨工作執行緒、休眠及 callback 生命週期，採可 sleep/freezable 的序列化通知；role switch unregister 先排除新 callback。TCPM 的 discovery timer 在 worker 銷毀前後同步取消，處理已讀到舊 registered 狀態的回呼。沒有用較早、未驗的 prototype 取代已比對的版本。 [DWC3 路徑][dwc] · [Role switch 卸載][role] · [TCPM timer][tcpm]
- **ACM 拔除時的 request 所有權**。斷線時 completion 或 console 可能仍持有 request。先阻止新 console I/O，保留在途所有權並等待清理後才釋放。使用者空間 gadget 另只回滾自己取得的 UDC。14-r22 PID 1 卡住 `ttyGS0` 另由 agetty 設定處理。 [Request 生命週期][request] · [清理在途 I/O][pending] · [主控台服務](BOOT-SERVICES.zh-TW.md#usb-acm-與關機)

### VBUS、充電及保護

逐一核對了 500 mA 基準、1.5 A 設定帶低耗電滑鼠、獨立軟體 fault 範例、實機 Fuel Gauge 遺失停充，以及 #48 的 Host/Source 返回 Device/Sink。各結果和版本見 [OTG、電池和溫度保護](USB-POWER.zh-TW.md)。

VBUS provider 曾在保護資源準備完成前發布 regulator。probe defer 時，consumer 與 cleanup 可在 sysfs／refcount 上相遇。先完成可失敗的依賴與清理配置、以不自動啟用的方式配置 IRQ，準備好才發布；卸載先停止 IRQ 和 worker 再解除註冊。軟體注入涵蓋 20 個點，19 條失敗在發布前拒絕，固定及通用 regulator 路徑亦分開檢查。[Provider 順序][vbus]

ASP1690 初始化失敗時保留 Source 鎖定，避免使用半初始化資源。Connector recovery 序列化，OTG fault 後持續監看 Sink。SMBX 依上游條件選 DCIN 及 charge-state IRQ，保留板級電流回退，PM 恢復不得清除使用者或溫控的停止充電票。啟動初期 fuel gauge 尚未給可信溫度區間時，可有限等待並維持停充。未使用的 BSOC IRQ 維持靜止。已驗 PM callback 停充、讀回、恢復及軟體錯誤路徑；實體潮濕、過熱、過流和所有 PD 組合尚未驗證。[充電補丁清單](KERNEL-PATCHSET.zh-TW.md) · [上游 SMBX IRQ 條件][smbx]

### 周邊、休眠與限制

早期 USB 2.0 OTG 已測鍵鼠及儲存；#35 分別測外供電 Hub 的 Host/Sink、直連 OTG 和手機供電 Hub 的 Host/Source，含 RTL8153 DHCP、寫入與雜湊讀回。曾有一張卡的 FAT 標頭宣告約 29.7 GiB，分割區實際只有 16 MiB，換卡後才驗讀寫。USB-C 無原生 DisplayPort／HDMI 輸出。[硬體範圍](../HARDWARE.md)

外供電 Hub 的 RTC s2idle 試驗恢復 Wi-Fi、有線網路、滑鼠和儲存；其中一把已知有問題的鍵盤以 `-71`／`-32` 枚舉失敗，未列通過。藍牙滑鼠一輪在觀察時間內未自動重連，後來確實恢復操作，觸發點沒有採證。另有早期 p61 約 44 秒 RTC 恢復紀錄，不能外推每種 Hub、任意負載或長時間低功耗。 [硬體支援](../HARDWARE.md) · [移植技術紀錄](../PORTING.md)

## 未納入發布的候選與反例

早期共掃描 413 筆，含重複、已在基底、已被替換和其他平台。正式追蹤的 51 筆中，本批合入 20、基底已存在 10、沿用本地修正 1、採用 v3 後替代 1、僅參考 11、未找到合適修法 3、技術阻塞 5。之後另合入一項 DSI transfer runtime PM 錯誤出口，當時 Testing 有 21 個提交，較早交付的 APK 仍為 20。這是歷史統計；p61 實際發布另依 26 份配方補丁核對。

- **RCG 讀取失敗後跨層回報成功**。R31 provider 在讀取 EIO 後不寫入，單元對照與完整建置均通過；串接 OPP、CCF、RCG 真實函式後，CCF 回報成功，OPP 因而降票，硬體模型頻率仍維持原高頻。確認是候選的跨層錯誤傳遞問題。實機未證明低電壓故障，未單獨合入這份 provider 修正。
- **CCF 在已檢查 PM get 之前遺失原始錯誤**。QEMU 裡註冊的動態 parent 讓 clock 計算走到 descendant 的 `clk_recalc()`。未檢查的 resume 先回 `-EIO`，之後已檢查 get 卻看到 latched `-EINVAL`。R36 先取得 target provider PM 引用再計算，計算失敗時配平引用。同一個簽章模組、ramdisk、fixture DTB 下，R33 舊核心該例失敗，R36 通過 19 項。已執行真正 OPP、CCF、regmap、genpd，但 provider/register 副作用是模型，未執行實機 DSI host MMIO/DMA/IRQ、板級供電與實體 RPMh。
- **DWC3 Device → Host 同時出現舊 gadget reconnect**。MR !155 的隔離原型在 pre-role 已清 override，卻還沒 `gadget_exit`。舊 UDC 此時有合法的 soft reconnect 路徑，能重新寫入 override。16 種 eligibility/PM 組合有一個重現政策不一致，並未證明這就是本機實體枚舉失敗。經審閱的 deferred-role v3 用獨立方式驗證，未用原型擴大改動。上游 debugfs 已讓 endpoint 在 parent 尚存時清理，整棵移到更早 teardown 會破壞該順序。 [DWC3 歷史上游修正](https://github.com/torvalds/linux/commit/2a042767814bd0edf2619f06fecd374e266ea068) · [公開整合來源][source]

[mr150]: https://gitlab.com/sdm845-mainline/linux/-/merge_requests/150
[source]: https://github.com/eyesblue/z01r-linux/tree/z01r-v0.1.0-test2
[map]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv
[initial]: https://github.com/eyesblue/z01r-linux/commit/c51d3972a644
[scanout]: https://github.com/eyesblue/z01r-linux/commit/ed7971c24ac3
[ctl]: https://github.com/eyesblue/z01r-linux/commit/a28d24b18013
[timing]: https://github.com/eyesblue/z01r-linux/commit/5b1b50968889
[icc]: https://github.com/eyesblue/z01r-linux/commit/36894906356e
[unwind]: https://github.com/eyesblue/z01r-linux/commit/a1d05515fee3
[pm]: https://github.com/eyesblue/z01r-linux/commit/e770fc3918a7
[shutdown]: https://github.com/eyesblue/z01r-linux/commit/5a89eeba2112
[phy]: https://github.com/eyesblue/z01r-linux/commit/520863dd0673
[lpm]: https://github.com/eyesblue/z01r-linux/commit/0eed0c6f1fd6
[flush]: https://github.com/eyesblue/z01r-linux/commit/5a736ac3e935
[gen1]: https://github.com/eyesblue/z01r-linux/commit/91edc09cd9b0
[dwc]: https://github.com/eyesblue/z01r-linux/commit/305b79fe942f
[role]: https://github.com/eyesblue/z01r-linux/commit/36412bcfd53d
[tcpm]: https://github.com/eyesblue/z01r-linux/commit/1b4a17851415
[request]: https://github.com/eyesblue/z01r-linux/commit/8107f2264d3c
[pending]: https://github.com/eyesblue/z01r-linux/commit/2294bde65d23
[vbus]: https://github.com/eyesblue/z01r-linux/commit/d6f65cd5f35c
[smbx]: https://git.kernel.org/pub/scm/linux/kernel/git/sre/linux-power-supply.git/commit/?id=275c40e43b0d3671d79fa143e664eb4fc0bed96f
