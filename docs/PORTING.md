# 從 !150 到 7.4：移植問題、因果與驗收

[移植技術紀錄及套件總覽](porting/README.zh-TW.md) · [English](porting/README.md)

本頁記錄 ZS620KL／Z01R 從 2026-11-15 首次測試 Linux 7.4，到 2026-11-28 驗收 p61-r5／14-r20 的移植工作。後來的預製映像見[下載與刷機](INSTALL.md)。更早的 7.1 工作在此僅列為 7.4 保留或重整的輸入。下列每段區分實際在 Z01R 觀察到的故障、源碼／注入證據與尚未重現的風險。提交 ID 可用 [映射表](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/test1-commit-map.tsv) 轉到公開歷史。完整試驗序列見 [提交索引](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv)。發行版本的公開測試摘要與套件校驗值見[測試結果](evidence/README.md)。

## 1. 先取得核心證據

- **原 !150 套入 7.4 後黑屏。** 原作者 Saswata Bhattacharya 的四個提交涵蓋八個差異檔。最早的移植透過保存的八檔差異重建作者匯入；DTS、panel 與 binding 對應提案，config fragment 依 7.4 調整插入位置。基底為 SDM845 `5f71fe8ec51e`。第一次 Fastboot 回報 OKAY，但全黑且無 USB debug，沒有可歸因到核心的 panic 證據。用已知 7.1 RAM 控制組確認 debug USB 後，只用已驗證的板級 DTB 替換 7.4 Boot 的 DTB，7.4 才到 initramfs shell。同一核心、模組及 initramfs 可枚舉 ACM／ECM、讀 UFS，無永久 rootfs 掛載。這證明板級組合是重要變因；控制組中間另經一次開機，單一 DTS 節點的根因仍未知。證據為 `codeberg-firstboot-2026-11-15`、`codeberg-ramboot-20261115`。 [原 !150](https://gitlab.com/sdm845-mainline/linux/-/merge_requests/150)
- **穩定板級基準與封裝。** `120264ed7444` 把已驗證的 7.1 板級接線、安全功能和設定帶入 7.4。移除早期匯入的固定 MAC，使用各部手機自己的資料。早期 debug 只檢查 kernel／initramfs，之後明確分開暫載、SD root、實際內部開機與外接韌體的驗收。後續修正 loop 探測應等待同一 backing device 的兩個分割區，錯誤候選立即解除 loop。UFS、內部 A/B 與 Mac 端的 USB 驗證皆以唯讀對照開始。傳送中斷或最後 USB 回覆遺失時，分開查 Fastboot、ACM 與 boot ID。
- **舊系統應能回復。** 一開始保留 7.1 的 `boot_a + userdata`，7.4 先用 RAM，後使用 `boot_b + system_a` 隔離。最終已驗收 7.4 A 槽則使用 `boot_a + userdata` 的巢狀 GPT。相同槽名在不同階段會指不同版本。任何擦寫前都要讀 backing device、UUID、實際 A/B 旗標與 boot hash。Fastboot 直接寫 boot_a 可能重設 A 的成功旗標及重試額度。SD 不應標記槽成功。

## 2. 顯示能枚舉但沒有畫面

- **DPU 停用 encoder 的等待。** 初次有 ACM shell 時，DRM 已回報 DSI connected、msmdrmfb 和背光 4095，實體畫面仍黑。DPU 早期等待無法由停用的 video encoder 完成，`8951ad625376` 略過該狀態的 flush wait。這一項排除了超時來源，持續黑屏還需要下面的韌體移交修正。
- **Bootloader 遺留 scanout。** 首次初始化抓到舊 framebuffer IOVA 的 SMMU fault、DSI FIFO／DMA 卡住、資料 underflow、DCS 流量約 4.2 秒及 GET_POWER_MODE timeout。原廠啟動的 DSI INTF1 還在掃描，當 Linux/IOMMU 開始換映射就仍讀舊位址。曾用 panel power cycle 暫時恢復，因此必須測「第一次初始化」，下面修正移除該 userspace workaround。`2518a313ace7 → 9cd06cd491fc` 在 IOMMU attach 前建立 DPU 資源、停掃並等待 20 ms frame drain。診斷版收到 0x9c／0x80，初始化 0.168 s；乾淨 RAM 及正常開機 fb0 約 1.3 s。實機仍短暫黑一下。驗證只到這款 60 Hz 面板。實驗的 DSI 改序、診斷讀與逐次 FIFO 日誌已移除。相關試驗見 `codeberg-display-trace-20261116`、`codeberg-display-continuity-20261116`。
- **CTL 與 OEM compatible。** 韌體遺留 CTL 在 timing 停止後仍可能有 pending flush。早期 reset scope 太廣，後續限定 Z01R，解析 OEM root compatible，依已驗證的 active timing gate 決定 CTL，並在 timing 關閉後 reset。關鍵提交 `522fa2c90182`、`b8ff4d5e4c45`、`11789e731656`、`29ce2046ff6f`、`aad057c3396d`、`71911027deb6`。新板先以寄存器和 IOMMU 事件證實 firmware ownership，再採用同類修正。
- **DSI 資源生命週期。** clock parent 錯誤需要回傳，runtime PM acquire 失敗時不能繼續讀寫／配時鐘，link setup 及 PHY 初始化部分成功時要按取得次序回滾。處理 shutdown 時 IRQ 仍可排 error work 的窗口；追蹤版與兩個早期候選已撤回，最後保留 `1690b1921c2b` 與 `282140152097`。面板 backlight command 失敗要還原 LPM flags（`ce8480028a9c`）。gated pixel RCG 及 parent 選擇實驗可由提交索引追到，不能用試驗的開機結果代替最終分支結果。
- **MDSS idle interconnect。** 曾用「GDSC 常開」隔離供電變因，後續撤回。`747d6ac8b40d` 採用 SDM845 mdp1-mem 最小 idle vote 方向。後續修正 ICC path 的釋放、resume 第二段失敗時回滾第一段 vote（`dbac9ac904a6`）。目前只對已測機型及電源流程背書。外供電 Hub、內供電 Hub 和直連的休眠回歸要分開做。 [RFC 原文討論](https://lists.openwall.net/linux-kernel/2026/06/27/373)

## 3. USB-C、充電、電池與休眠

- **VBUS current constraint -22。** 首次有 7.4 shell 時看到 regulator 註冊錯誤。移植修正 DTS 電流單位（`181920d68916`），固定 selector 的 setter 驗證要求及硬體讀回。避免把固定限制改成可任意調整的輸出。
- **Provider probe 先發布後失敗。** Type-C 在 regulator 已公開、fault IRQ／ASP1690 依賴仍未完成時平行取得 VBUS。provider defer 後 devres cleanup 堆疊出現 open_count warning，consumer 又遇到已移除的 sysfs link。將所有可失敗的準備提前，IRQ 用 NO_AUTOEN，先配置 cleanup，再發布並啟用已有效的 rdev，IRQ/work teardown 在 unregister 前完成。`888965d5d715` 有 20 個注入階段，19 條失敗在發布前拒絕；另驗固定 selector 與通用路徑。證據 `codeberg-vbus-20261116`。
- **GEN1 Type-C 與 Source 保護。** 用錯誤上下文定位，將 VBUS detect 狀態當診斷，撤回兩個一般 Try.SNK 選擇試驗。保留故障 notifier、安全相依、序列化 connector recovery、故障後繼續檢查 Sink 潮濕／熱；ASP1690 失敗需 fail closed 並重試，Source latch 留著，失敗不能存取半初始化資源。保留 board-only QUSB2 pinctrl／GPIO 處理，GEN1 IRQ 內刪除多餘診斷讀。相關提交 `a8b8f36ca829`、`fee49b5ac0a2`、`1ab3c3f7ffdc`、`314e04c18a8a`、`274c4d49a6ab`、`e5125b303ada`。
- **SMBX 與 fuel gauge。** 移植 DCIN + charger state IRQ 的 binding 和 DTS，維持通用 IRQ 選用條件與 Z01R 電池電流 fallback。保護 charger devres 與 board callback 的競態，另外追蹤 PM 恢復充電的待辦，勿清除使用者和熱保護票。PMI8998 FG 對 unused firmware BSOC IRQ 做靜止處理。已測三次 PM callback 停充／讀回／恢復。濕、熱、過流的物理故障未注入。JEITA 首 30 秒尚無有效 band 才容許等待 fuel gauge，期間維持停充；寄存器失敗立即回報。改用適用的 `system_percpu_wq`，普通 band 及 ASP1690 成功訊息降至動態除錯，硬體錯誤仍保留。
- **USB role teardown。** DWC3 glue 用可 sleep/freezable 路徑序列化 role 通知，role switch 先禁止新的 callback，再以正確 lock order 停止，TCPM unregister 在 worker 銷毀前後同步取消 hrtimer（7.4 的 `vdm_discovery_timer`）。人審版本和本地整合依 [補丁清單](PATCHES.md) 區分。拔插、Mac 睡眠、RTC s2idle、OTG host 以及不同供電 Hub 各走不同資料／電源流程。曾在 p61-r3/r4 驗證約 44 秒 RTC wake 後 ECM、USB SSH 和充電恢復；p61-r5 的 SD／內部啟動不可替代每類 Hub 的長時循環。
- **USB gadget request ownership。** 斷線或停用 gadget 當未完成 request 仍可能在 callback 中，保存 request 所有權，停止 console I/O 並等待清理。核心 `8942b7589ffa`、`32a562aea251`（公開 test1 對應見索引）。userspace descriptor 寫入出錯立即停止，ECM/ACM 部分成功時只解除本次取得的 UDC；保留服務的 policy 錯誤。重複綁定及取消後仍需試不同主機、線材、Hub 與 suspend。

## 4. QRTR、GLINK、韌體及網路

- **HELLO 競態。** Z01R trace 顯示遠端 HELLO 後本機第一個服務公告 -EAGAIN，本地 HELLO 尚未送出時 7.4 gate 拒絕非 HELLO 封包。公告清單被放棄，modem 約 40 s 後崩潰，Wi-Fi 到 107–153 s 才起來。自製 delayed retry 確認因果（注入 + 觀察），擴充模組最初由 M= 產在 source tree，第一次 Boot 內仍是舊 O= 版本，因此無效作為修正證據。核對符號、簽章和 initramfs 才確認 v2 生效。最後撤掉自製 retry 與 modem 輪詢，改用維護者採用的 Joonhoe Kim HELLO 後重公告提交（見補丁清單）。偶發新公告錯誤無足夠 errno／目的節點資訊，保留訊息。
- **GLINK p61-r3 RX panic。** 14-r11 以舊實作冷開曾在 SMEM IRQ 擷取到 Oops。對齊 release 的符號／偏移後定位 RX wakeup 取用未建立的 `ept.rpdev`。p61-r4 採作者 v2 1/2 的 callback／`recv_lock` 範圍並使用 endpoint device 的 hard wakeup 介面。早期喚醒、IRQ、mailbox ready 和驅動重新綁定須拆分驗證。先以 r8 原 SD payload 暫載隔離核心變更，再測整合網路映像。初次、兩次暖重啟、兩次冷開均無同樣 panic，四個 GLINK QRTR 通道和 remoteproc 讀回正常，RTC wake 復原 USB。r5 只在相同程式上增加 BTF。
- **WCN3990 quiet mode。** HL3.2 系列韌體會宣告節流能力，實際 quiet-mode WMI 路徑可使 firmware crash。Z01R 工作先做實機 WMI 逐命令追蹤，最後恢復作者提案的機型檢查位置及 debug 層級 `98f85f7a1fce`。其他 5 GHz 掃描 workaround 有不同條件，不能跟著一起採用。 [原作者提案和硬體證據](https://lists.infradead.org/pipermail/ath10k/2026-April/016893.html)
- **Factory WLAN MAC／法規網路。** p61 保留從本機 persist 驗證並載入工廠資料；以硬體路徑識別實體 Wi-Fi、保持 NM preserve policy、避免競速且失敗復原原介面狀態。開始時的臨時地址、p2p IPv4 forwarding 及頻道統計 frequency 0 須分辨。原廠 MAC 的實機指紋測前後吻合。wireless-regdb 使用標準簽章資料庫，開機可用 rule 驗證。早期 Console 缺 NM／repo；修正後測 DNS、HTTPS、apk update、Wi-Fi與 ECM 共存。14-r11 缺 polkit daemon 造成非 root 權限 unknown，最終 systemd Console 已在本地 tty1 用一般帳號 nmtui 實測。Bluetooth 已驗控制器枚舉，PANU／NAP 需要對端。
- **GPU／IPA 與早期韌體。** 首開缺韌體和錯誤路徑會讓 render node 枚舉或 GPU 啟動失敗。以 OEM 資料與上游 loader 核對 ZAP mdt 分段的命名，保留 Qualcomm 介面及正確 IPA／Adreno 路徑。早期 initramfs 需四個 ZAP 檔，與本機備份雜湊比對，Freedreno／Turnip 依裝置與 Mesa 實測。此流程僅讀取 vendor 與 persist 分割區。

## 5. 音訊、SlimBus、感測與儲存

- **WCD9340 / 3.5 mm。** 先只開 codec 的耳機路徑，撤除別板 speaker link。保留 micbias、capture clocks 和 Q6ASM reset；jack 反覆偵測查到 MBHC conversion result/status 不宜 cache，按 ASUS ADC 門檻修正 DTS。兩個本地提交 `6e2d0604a92d`、`9a0f6f680ee7`。已有插拔與 Apple 耳麥播放實測；相同證據不能替代每一款配件及通話。
- **雙 TFA9874。** I²C 確認 0x34 與 0x35 型號後才綁雙功放、QUAT MI2S 與原廠校正；SD0 三段無聲，SD1 以 48 kHz／24-bit PCM、32-bit slot 三段可聽，修正板級 pin 與 DAI。MTP 僅允許核對校正、擋 programming。workqueue／firmware callback 完成後才 publish usable，掛載及移除先停 IRQ，再 drain 工作，卸載次序避免 IRQ 或 callback 接觸已釋放資源。測兩顆功放的 Re25 指紋、路由及關閉後狀態。
- **SlimBus NGD 裝置生命週期。** 診斷過重複 QMI UP、DSP DOWN/remove 重複清理、clients remove 時 bus 過早不可用、restart work 和 RX/master work 未收束、BAM DMA callback 尚持有緩衝。先保留 bus 讓 clients 正常離開，再停止 callback，序列化 DSP DOWN 和 DMA teardown，callback 清完才釋放 DMA buffer，僅在 register 成功後 unregister。使用擷取函式注入、實機重綁和 generation 記錄。避免在實機不受控地卸載有活躍串流的 bus。
- **DAPM cache 與 regmap。** #40 ramoops 落在 `dapm_wcache_lookup`，卡重綁時舊 widget cache 必須清；保留上游逐 widget 清理並補 context 清空。WCD regmap、IRQ chip、穩壓器和子裝置依 ownership 分開撤；先 remove children 再 power off。修正 on/off 只動故障的 SlimBus IRQ bit，順序寫入、回報真正初始化失敗。#41 三次重綁成功但 ALSA jack 未重建，#42 card bind 重置初始化狀態；不可只看無 Oops，還要查控制項、耳機和 PCM。
- **TX0／TX9–13／sidetone。** 原碼註冊有未接線 mux。用 ASUS routing 與 clock/register 標號接 SRC 和 RX interpolator 及 TX9、TX10、TX13；每埠重算 decimator，無輸入則不寫 FS。初試 TX11 選 DEC0、1、5，DAPM active 仍只錄固定值，TX13 對照有變動樣本，故撤回 TX11 連線。r5 正常 mic 經 ADC1 → DEC0 → TX0 → SLIMBUS_0_TX，40 s PCM 通過。原廠通用 codec 讓 `SPKR_VI_2` 啟動 TX11/TX12，經 AIF4 VI → TX15 → SLIMBUS_4_TX → Q6（8 kHz/S32_LE，預設雙聲道）。本板雙 TFA 則有 QUAT_MI2S_TX → Q6 AFE 路由（預設 48 kHz/S24_LE，雙聲道）。DTB/DTBO 的 AIF4 VI 和 9.6 MHz MCLK 連線不提供 VIINPUT 的實體輸入。未找到匹配 OTA／vendor XML/HAL，無法證實正常 Android 是否設定 SPKR_VI_2。保留兩條警告。 [ASUS MR16 原始碼](https://dlcdnets.asus.com/pub/ASUS/ZenFone/ZS620KL/zenfone5_zs620kl.MR16-100.10.107.110.zip)
- **光學、觸控及振動。** CM36656 讀取先等 settling margin；TCS3400 必須清 AEN、等待相應積分時間及新 AVALID，避免 stale sample。用 raw 讀值及驅動重載確認。保留板級 touchscreen shutdown 行為。補 BU64748 參照、PMIC haptics binding 例子、板級 audio/optical binding 並移除無效的停用 DP endpoint。binding/schema 合格與相應周邊實機完整驗收要分開。
- **UFS 與 SPMI。** 原廠資料與實機對照顯示 UFS 需要 VCC/VCCQ2 和 HBA power domain，描述 always-on S4，保留未證實的 fallback 診斷。SPMI 已清掉 unmapped IRQ 卻沒計入 handled，造成 parent IRQ dump。實際 ACK 後累加，細節用動態除錯；真正沒有已處理事件的 IRQ 84 仍偶發。禁止從 IRQ 84 直接假定 APID。ext2 `/boot` 的 unchecked 先採卸載、備份和 e2fsck，再合理設定 fsck pass。RTC 初始 1970、PSCI 模式、GIC ITS、Image 對齊和 QRTR 公告仍有診斷記錄。

## 6. Nura 到可使用的文字系統

- **初始化分工。** 原 initramfs 多數沿用 Nura，專案只改巢狀 root／loop 判定和板級必要檔。SSC/modem service 根據 remoteproc 名稱與失敗清理重試；藍牙工廠地址探測 persist 使用唯讀且禁止 journal replay。OpenRC 測試套件曾出現 clock skew、swap 名稱、tty Terminated 及 ZAP 提前需求，採早期校時、獨立 zram/tmpfs 與標準 firmware loader。ModemManager 與 polkit 曾重複自動啟動，移除衝突 runlevel，保留既有板級服務。SIM／voice／IMS 另案。
- **Nura systemd。** 補 Console package 的 Bash／generator 所需執行環境和 `pipewire-pulse` 的標準相依；以一般帳號 socket、WirePlumber 和 pactl 驗證。BuffyBoard 首畫面以前需要觸碰重繪，修正 getty／畫面初始化順序。重複 login 也有獨立原因：`agetty --noclear` 配空 issue 時，route netlink 會觸發重印。用 util-linux `--noissue` 限於 tty1。各開機三次 tty1 取樣，93×135、一個 login、無 respawn，冷開擷取完整鍵盤。缺選用的 buffyboard.conf 可看到提示，預設配置可用。長按約四秒由電源鍵服務呼叫 systemctl poweroff，測到持久日誌 System Power Off 和 sync。
- **BTF 與 initramfs。** systemd 262.2 的 bpf-restrict-fs 載入失敗，SD 確認 BPF syscall/LSM 已有但無 vmlinux BTF。依 Nura 參考使用 DWARF5、pahole 1.25、BTF module。編譯後核對 vmlinux 與 1,175 modules，實機限制 tmpfs 並以 ext4 作對照。無需新增功能腳本或重寫 systemd policy。
- **Plymouth／LightDM。** 14-r19 內部 Plymouth quit SIGSEGV 有日誌但沒有 core。SD 單獨去 splash 時曾被試裝 XFCE 留下的 LightDM job 卡在 quit-wait；測試卡與內部環境的差異使原始崩潰原因仍未知。14-r20 systemd package 沿用 Nura 的 vendor cmdline 機制帶 `-splash` 及 `systemd.unit=multi-user.target`，在沒有同名 /etc overlay 時驗證 parser。VM 腳本要提供獨立 /boot 和 /tmp，boot-deploy 的 df 需要有效掛載點。VM 允許原生 hooks，手機 SD 採寫入配對檔案的隔離交易，避免 hooks 觸碰內部 Boot。比對出 `boot_a` 在本輪測試前已被其他工作修改，因此採本輪唯讀基準，測前後同一分類的雜湊。最後內部用乾淨映像重寫並確認 A 槽起來。
