# ZenFone 5Z 完整移植歷程

[English](HISTORY.md) · [技術章節](README.zh-TW.md) · [硬體驗收](../HARDWARE.md)

本頁按原始專案紀錄，整理 2026 年 10 至 12 月 ASUS ZenFone 5Z 的故障、決策和驗證。`vNN`、核心 `#NN`、`p61-rN`、裝置 APK `14-rN` 及映像 `14-r27.N` 屬不同版本序列。後來的映像可沿用已驗證改動，各項實測仍按當時版本列出。

## 1. 第一次開機、儲存及通訊 · 10 月 29 日至 11 月初

| 階段 | 問題、決策及證據 |
| --- | --- |
| Bootloader 與 Android header | 第一次 `mkbootimg` 缺 `second_offset`。修正 legacy header 的板級 offsets、在核心尾端附上 ASUS DTB。原廠映像能 Fastboot 暫載，自建映像則很快退回且缺核心輸出。隔離原廠 Android DTBO 才證明 overlay 相容問題。現行安裝使用配對的 boot_a／userdata。 |
| 首次診斷主控台 | 加入板級 ramoops／pstore 和 built-in RAM backend。有顯示卻無文字時補 `console=tty0`。後來發現原廠 RAM 舊紀錄的 ECC 佈局不符，移除該 ECC 設定後仍保留 pstore。 |
| 第一次完整 rootfs | UFS 內部分割區為 4 KiB 扇區，512-byte 巢狀 GPT 找不到 root。調整後進 OpenRC 登入。內建 `uinput` 與 BuffyBoard 配合才有觸控打字，另啟用 zram 與 nftables。核心 UDC 完成後，再由 configfs／使用者空間建立 USB ECM。 |
| Qualcomm 服務與 Wi-Fi | 單有 `tqftpserv` 還缺 RMTFS；加入 `rmtfs`，保留 built-in QRTR／SMD／PD Mapper，WLFW 和 `wlan0` 才能出現。ASUS 校正選中後第一個 WMI vdev 仍崩潰。比較 host-cap 及追蹤 WMI，定位 quiet-mode 命令，略過受影響裝置後可掃描連線。後續又辨識出 OpenRC 在 `wlan0` 出現前啟動 supplicant 的時間差，改由就緒流程及 NetworkManager 管理。 |
| 藍牙、GPU、儲存 | 藍牙驗收從配對延伸到 UHID、evdev 及應用程式接收。GPU 補 SQE／GMU 和板級 ZAP 後以實際離屏繪圖／讀回驗證。microSD 修正插卡極性；預插卡進一步重現 loop 時序，加入有界等待。 |
| RTC、USB PHY 與早期休眠 | 即使加 DT 屬性，PM8998 RTC 仍拒絕寫入，改從持久紀錄還原時間。USB QMP aux-clock 試驗推進 probe，卻暴露另一條 gadget 交接/rebind 競態。v28 恢復穩定的載入順序。v29／v30 逐步修 FT8716 與 DWC3，實測 s2idle、RTC／電源鍵喚醒、觸控與 BLE 輸入。 |

[開機與主控台](BOOT-SERVICES.zh-TW.md) · [Wi-Fi、韌體與服務](CONNECTIVITY.zh-TW.md) · [核心通訊](KERNEL-IO.zh-TW.md)

## 2. Type-C、充電與 Nura 整合 · 11 月 4–12 日

| 階段 | 問題、決策及證據 |
| --- | --- |
| Gen1 TCPM Phase A | r18～r20 同時有 Type-C／PDPHY 板級描述放錯，以及開機/rootfs 回退成不匹配的基底。撤回先前 r21 組合，恢復 v28 配對和內層分割區後，r22 通過 Sink／Device、枚舉及 ECM SSH。Fastboot 完成傳輸、root 掛載失敗，都不能單獨判定 Type-C 驅動有錯。 |
| DWC3／PD Phase B | 比對 OnePlus 6T 和 Qualcomm，試延後註冊、固定 Device/Sink、flattened glue。PD 3.0 重插曾有重複 Soft Reset，改 PD 2.0 的一輪改善尚不能套用另一顆晶片的 GoodCRC 成因。最後保留共用 role-switch、TCPM 和 regulator 分工。 |
| OTG 與接頭安全 | 11 月 10 日 500 mA 基準實測直連、Hub 及重插。1.5 A 設定後驗證低功耗滑鼠。修正 IIO 正值成功碼偵測後，乾燥接頭不再誤判。獨立測試映像模擬故障，驗證 VBUS 停止、Source 鎖定與乾燥後的 Sink／ECM 恢復。持續 1.5 A 負載和實體故障門檻尚未量測。 |
| 電池溫度、熱區及休眠 | bootloader 改 root compatible，改用 charger-specific DT 屬性才啟用 JEITA。Fuel Gauge 解除綁定先重現 notifier/work 生命週期問題；修正後 rev3 通過失去感測器停充及回復。CPU、DDR、兩個 GPU 熱區的軟體溫度輸入在實機導致調節。早期進水輪詢曾拒絕 s2idle，需把 PM vote 和健康／安全限制分開。 |
| Nura bootstrap 和持久安裝 | 對齊 7.1 本機基準與 Nura 配方、分別提供早期和執行期韌體。r24 首試 VM UUID 與手機舊 rootfs 不符，early initramfs 又缺 ECM。校正後恢復。具名 initramfs 套件防止 resolver 回到高版本上游。正式安裝及 APK boot-deploy 逐一讀回 UUID、實體槽位及雜湊。 |
| Console 和套件作業 | 保留 BuffyBoard 鍵盤區游標；撤掉握到已刪除 fd、遇到 ARM64 事件讀取大小不符的 gpm 試驗。修 buffybox 3.6.0 udev monitor 並實測同程序熱插拔。VT、背光及重畫、工廠藍牙位址另外處理。CI 逐項修正，從實際 APK 簽章查到索引和 APK 使用不同簽署鍵，加入正確公鑰驗證。 |

[OTG、JEITA 與降頻證據](USB-POWER.zh-TW.md) · [使用者空間配方](PACKAGES.zh-TW.md) · [initramfs 與 Console](BOOT-SERVICES.zh-TW.md)

## 3. 來源與回歸審視 · 11 月 13–15 日

比對 Linux mainline、SDM845、Nura、ASUS 同機型來源。Shallow fetch 不足以證明上游沒有提交，有 Reviewed-by 也要確認後續是否撤回。413 筆是搜尋語料，含重複、既有、淘汰及外平台項目；51 筆重點候選的當批合入數為 20，另加一筆 DSI 資源取得失敗處理成 Testing 21，前批 APK 仍是 20。p61 的 26 份配方補丁是另一個階段。

控制組曾在 DSI PLL／CCF orphan reparent 發生警告。父時鐘先失敗與清理不平衡可依順序定位，10 nm 的缺失證據及已撤回的 bonded clock 修法不能重用。R31 單元過關但串接 CCF/OPP 後失敗；R36 修正先檢查目標 provider PM 的次序，同一測試輸入下通過 QEMU 註冊核心 19 項對照，仍未涵蓋實機 DSI MMIO/DMA、電氣順序及實體 RPMh。整組候選未納入發布。DWC3 deferred-role 經獨立比對，保留已有的 debugfs 退出依賴。7.1 p2-r2 另做 A 槽暖開、冷開與雜湊傳輸，後續仍追蹤 Type-C／DPU 訊息。 [候選決策](KERNEL-DISPLAY-USB.zh-TW.md#未納入發布的候選與反例) · [補丁來源](../PATCHES.md)

## 4. 7.4 與周邊驗收、systemd · 11 月 15–30 日

| 階段 | 問題、決策及證據 |
| --- | --- |
| 7.4 首開到可用首幀 | MR !150 基礎在 7.4 初次全黑且沒有 panic 證據。同一 kernel／initramfs 換 DTB 能進 initramfs。後續追到 IOMMU attach 時 DPU 還在掃舊位址，在 attach 前處理 timing/CTL，再移除使用者空間無條件 blank/unblank。後續補有限的 interconnect vote 與 DSI PM 清理。 |
| Wi-Fi 與崩潰 | QRTR 本機 HELLO 尚未送出時第一批公告被拒。舊封裝誤用 O= 模組，確認新符號在 ramdisk 後重做對照，最終採 Joonhoe Kim 重公告、撤回本地 retry。p61-r3 GLINK 冷開 panic 來自 RX wake 過早碰 endpoint，p61-r4 採作者 v2。工廠 MAC、簽章法規資料、Polkit 本機 seat／遠端權限均獨立核對。 |
| 音訊、影音與光學 | MBHC 讀值快取與板級門檻分開修。SD0 無聲，雙 TFA9874 接 ASUS SD1、搭配 ASUS UCM 後實際聽測左右／雙聲道。SlimBus 與 DAPM 清理回歸，重新綁定後要看到 jack 和 PCM；TX11 探索只得固定值，撤回；內建 mic 走 TX0，另驗錄音。Venus 以 `v4l2m2m-copy` 禁止軟解回退，實機解 2560×1440 H.264 為 NV12。兩顆光學感測補新樣本等待。 |
| 實體 USB／溫控 | 7.4 #35 驗直連、手機 Hub、外供電 Hub、鍵鼠、儲存資料及 RTL8153 DHCP。#43、#48 RAM 及 #48 A 槽驗從 Mac 到 Hub 再接回，USB、充電恢復。#31 驗 JEITA band 3 和三次 PM callback 停充／讀回／恢復。有限的 s2idle 周邊回歸按測項記錄。 |
| systemd、更新與裝機 | 14-r16 補依賴，r17 解首次鍵盤和 getty 排序，r18 停止空 issue 重印，p61-r5 加 BTF。r21/r22 解 ext4 擴容及 ACM 關機阻塞，以一次性標記守住 A 槽。r24/r25 實測 Console／Xfce 開機與四向旋轉觸控，r26 用 CPU 實際負載驗 75／78°C 規則。 |

[顯示與 Type-C](KERNEL-DISPLAY-USB.zh-TW.md) · [音訊、感測與儲存](KERNEL-IO.zh-TW.md) · [套件採用與相依](PACKAGES.zh-TW.md)

## 5. 公開 14-r27 映像 · 12 月 2–3 日

r27 沿用 PipeWire BlueZ plugin，用板級位址準備及單一已信任、已配對 A2DP 的限時重連。標準安裝包的 QCY 耳機實測無人登入重開和短 s2idle 出聲；手動裝 Xfce 仍需補 `xf86-input-libinput`。14-r27 自建和公開映像分別有 A 槽首開、冷開紀錄。r27.1 加手機端 Fastboot 指令和簽署 APK 索引，於 microSD 驗證。r27.2 沿用同一開機映像，修改首次登入密碼並核對帳密、檔案系統、配對及公開 SHA-256。整套 r27.2 實機刷寫仍待複驗，舊版本已通過的 OTG、充電溫控和影音驗收保留在各項紀錄。 [建置](../BUILD-R27.md) · [安裝](../INSTALL.md) · [硬體支援](../HARDWARE.md)

## 公開來源

公開核心提交索引保留來源、重建的提交與不同階段。對應的套件版本、未採用的實驗及發布映像的證據可沿各章查閱。 [核心提交索引](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/canonical-commits.tsv) · [固定的 Nura 配方樹](https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b) · [公開發布](https://github.com/eyesblue/z01r-linux/releases/tag/14-r27.2)
