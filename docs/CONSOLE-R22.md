# Nura Console 14-r22／p61-r5

14-r22 的 systemd 子套件內建 ttyGS0 修正，讓 agetty 管理 USB ACM 終端。修正前 systemd PID 1 在關閉 ttyGS0 時卡在核心 gs_close 約 15 秒。核心 p61-r5、DTB 與 initramfs 3.12.5.1-r4 維持既有版本。

本頁記錄 14-r22 的實機測試。[新版下載與刷機](INSTALL.md)

## 實機驗收

本頁的 5 V／500 mA 讀值來自當次連電腦的 Sink 角色。直連 OTG、Hub Source、及充電恢復的其他版本已驗結果見 [OTG 實測](porting/USB-POWER.zh-TW.md#usb-otg-實機驗收)。

- 原地升級僅更換 14-r22 裝置主套件及 systemd 子套件。備份並移開手動 ttyGS0 覆寫，確認 systemd 使用 APK 內的設定。USB ACM 登入、ttyGS0 終端及 sudo 均通過。
- ZS620KL 從內部 A 槽開機，核心、DTB、initramfs 與 boot_a 配對，boot_b 與 GPT 雜湊一致。系統保留既有 ext4、Xfce 套件與資料。VM 也通過正常 APK 升級。
- 關機指令後 Plymouth 於 0.838 秒啟動，systemd 於 1.599 秒到達關機目標。**已知問題**：USB 斷線 17.121 秒後裝置再次出現，讀回新開機 ID 確認已重新開機。保持關機 120 秒未通過。
- Watchdog 設定仍是 runtime 0、reboot 10 分鐘、kexec 0。實機仍可看到 CDC_IF TX11 MUX 與 CDC_IF TX11 INP1 MUX 兩條警告。

## 乾淨安裝與首次開機

另以全新 14-r22 Console 映像擦除並重寫手機 userdata 和 boot_a。實機從內部 A 槽首次開機，systemd 初始化 machine ID，ext4 自動從 1.2 GiB 擴到 108 GiB，與根分割區的 116,014,374,912 bytes 一致。套件自帶的 ttyGS0 生效，USB ACM 登入及 sudo 通過。刷寫後 A 槽 successful 旗標讀為未標記，B 槽旗標與 boot_b 保持既有狀態。保持在第一次開機，沒有在此輪重新驗證關機。OpenRC APK 已簽署，本輪實機驗收使用 systemd。

這次測試的 14-r22 標準安裝包初次登入帳號為 `user`，密碼為 `00000000`。登入後請用 `passwd` 更改密碼。

### 用 Fastboot 試開後，重開機可能回到另一套系統

用 `fastboot boot boot.img` 試開時，指定的映像只供這一次開機使用。下次正常重開機，手機會載入內部目前可開機槽位上的映像。如果內部還留著舊版或另一套系統，重開機後就可能看到舊版套件、找不到試開時的 Wi-Fi 設定，或發現 `nmtui` 的授權行為不同。這是 Fastboot 臨時開機的正常行為，並非安裝包有問題。

若要確認目前開到哪一套系統，可用 `sudo qbootctl -c` 查看開機槽，並用 `findmnt -no SOURCE,UUID /` 查看實際掛載的根檔案系統。

### 首次開機核心日誌與第二次啟動

首次開機約 11.68 秒時，USB Type-C TCPM 在 `tcpm_vdm_discovery_work` 出現核心 WARN 與 call trace。系統繼續進入內部 A 槽，第一次 USB ACM 登入成功。日誌另有開機映像對齊警告、Qualcomm UART 報告收到 0 bytes、服務公告失敗，以及原有兩條 TX11 警告。A 槽 successful 仍為未標記，B 槽已標記成功。因 TCPM 警告值得留意，這次暫停第二次開機與 USB 串列複驗。

### TCPM 離線比對與 USB／充電

- 固定核心來源為 `a2aa00a384b9`。VM 的既有 Linux／SDM845 Git 歷史中，Discover Identity 警告與重試、VDM running flag、Soft Reset 與 Discover Modes 修正已包含在本版。未找到處理這條 VDM 探索狀態不一致的後續修正。與保存的 SDM845 7.4 基準相比，本地 TCPM 差異只在移除埠時的 worker／timer 清理。
- 觸發 WARN 時，探索 worker 持有埠 mutex，`vdm_sm_running=false`，但 `vdm_state>DONE`，舊 VDO 也未命中 Discover Identity 例外。一條可達路徑是 VDM 已排隊為 READY，主埠暫時不允許發送，worker 只清 running flag。主埠回到 ready 後，探索可再次排入訊息並覆寫舊 VDM。接收無需回覆的 VDM、埠重設與收到 Soft Reset 也有只清旗標的分支。這次缺少事發前的狀態轉移與封包，觸發分支仍待確認。
- 首次乾淨開機有同一條 WARN，後續觀察到的 LightDM 開機在當時的 dmesg 未出現。僅有一次命中，無法歸因於乾淨安裝。兩次 USB gadget 均為 High-Speed，ECM／SSH 可用。首次 USB ACM 登入與 sudo 通過，LightDM 那次 ACM 服務為 active。
- 兩次都是 USB device、供電 sink，TCPM 回報供電上線、5 V／500 mA。TCPM 的 `current_now` 取自電流限制值。電池分別為 97% 和 99%，PMI8998 回報 Full、充電電流 0。這些讀值尚未驗證電池實際充電、快充或其他配件。
