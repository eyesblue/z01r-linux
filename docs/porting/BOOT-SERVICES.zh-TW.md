# 早期開機、主控台與桌面整合

[English](BOOT-SERVICES.md) · [套件清單](PACKAGES.zh-TW.md)

## 開機與安裝

| 現象 | 根因、處理與驗證 |
| --- | --- |
| 試開到 initramfs 卻找不到手機根檔案系統 | 使用 VM 匯出的 boot.img，`pmos_boot_uuid`、`pmos_root_uuid` 指向 VM。以手機 rootfs 的 UUID 重組後恢復。後續直接比對 Android header、DTB、ramdisk、主備 GPT 和兩個檔案系統。內部 userdata 用 4 KiB 扇區 GPT；microSD 是另一組 GPT 和 UUID。早期 `system_b` 試驗的參數不能套用新版 userdata。 [裝置設定][device] |
| Loop 主裝置出現，卻沒有根分割區 | 核心建立 loop 子分割區節點有延遲。太早探測、接著 detach，會放棄正確的 userdata。加上限時等待及 backing device／UUID 核對。重複建置曾留下失效的 chroot bind mount，該次正常關閉對應 pmbootstrap 工作區後再匯出才解決。 [initramfs][initfs] |
| 乾淨映像又選回上游 initramfs | APK resolver 選到較新的上游 `3.12.6-r0`，覆蓋本地修正。改由裝置包明確依賴具名 `postmarketos-initramfs-z01r`，宣告原套件能力和替代關係。六項 testlib 通過，從乾淨 rootfs 和 boot ramdisk 核對正確選包。 [initramfs][initfs] |
| 新 userdata 只有約 1.2 GiB | e2fsprogs 1.47.4 在最後完整檢查早於上一次掛載時，拒絕離線擴容。保留第二階段 fsck，只對核對過的內部 `p2` 在掛載後擴容。4 KiB QEMU 與 14-r22 實機均擴至約 108 GiB，microSD 沿用一般流程。 [擴容提交][resize] · [14-r22 實測](../CONSOLE-R22.md#乾淨安裝與首次開機) |
| 合併 initramfs 內查不到預期模組 | 完整 rootfs 的索引指向未打包模組。mkinitfs 先核對封裝集合及依賴、篩選模組順序，透過 kmod `depmod -b` 重建索引，保留既有 boot-deploy。 [mkinitfs 補丁][reindex] |
| 首開或 RAM 試開可能影響 A/B 旗標 | 早期 OpenRC one-shot 讓正常退出不再被視為常駐 daemon crashed，但 RAM 試開也可能帶 `_a`。合成 GPT 中早期本地和共用服務都可能誤寫。現行 systemd preset 預設關閉 qbootctl；安裝端核對序號、實際 A 槽、userdata backing、兩個 UUID、實體 `boot_a` 雜湊和 `multi-user.target`，才建立一次性 `/run` 標記並呼叫共用 qbootctl。r24/r25 與 14-r27 有重開後保持成功的實測；14-r22 曾漏標，時點未採足證據。 [槽位保護][slots] · [安裝驗證](../INSTALL.md#3-完成-a-槽安裝) |

## 系統服務

### 時鐘、韌體與開機診斷

- **時間回到 1970**。live DT 有 `allow-set-time`，PM8998 寫入仍被 SPMI 韌體存取規則拒絕。保留持久時間工具，早期 cleanup 等 RTC 初始化後還原先前可信值，再交給連網校時。實機離線重開時間可還原，raw RTC 仍是 1970。通用 swclock-offset 在 RTC 歸零、資料損毀和可信時間案例未達標。[裝置套件][device] · [相依比較](PACKAGES.zh-TW.md#曾比對的-nuraqualcomm-共用套件)
- **開機時重複還原時間**。`swclock-offset-boot.service` 是放在 `sysinit.target.wants` 的 oneshot 單元，但沒有設 `RemainAfterExit`。執行完會回到 inactive，之後拉進 `sysinit.target` 的 transaction（例如 udev 啟動的 `systemd-backlight@`）會讓它再跑兩到三次，systemd-resolved 因此記錄 `Clock change detected`。`swclock-offset 0.3.0-r2` 加上 `RemainAfterExit=yes`，實機只在 6.06 秒執行一次，也沒有時間變更訊息。用 `sudo apk update && sudo apk upgrade` 更新。[配方](https://github.com/eyesblue/z01r-linux/tree/z01r/swclock-offset-r2/main/swclock-offset)
- **早期韌體 tmpfs 掛載失敗**。`/run/msm-firmware-loader` 尚未建立就 mount。沿用先建立目錄的上游方案，保留原 firmware loader。r8 開機路徑完成驗證。14-r50 起改用已包含此修正的官方 msm-firmware-loader 1.10.0-r1。[loader 補丁][loader]
- **OpenRC swap 提供者重複**。實體 swap 和 zram 都宣告虛擬 `swap`。透過既有 `rc.conf.d` 的設定移除 zram 的重複宣告，保留 zram 服務。r8 核對 OpenRC 依賴快取。[裝置套件][device]
- **systemd 的 BPF 檔案系統限制失敗**。p61-r4 已有 BPF 與 BPF LSM，卻缺 vmlinux BTF。p61-r5 參照 Nura SDM845 的 DWARF5/pahole 方案為核心與模組產生 BTF。讀回 1,175 個含 BTF 模組，限制測試允許 ext4、拒絕 tmpfs。[核心實測](../RELEASE.md#驗收證據)

### tty1 與 BuffyBoard

1. **滑鼠已重連卻無游標**。BlueZ 和 evdev 已恢復，BuffyBoard 沒開新 fd。3.6.0 建立 udev monitor、設 filter、加入 epoll，但缺 `udev_monitor_enable_receiving()`。沿既有錯誤清理路徑補上，3.6.0-r1 實測同一個程序能接回 Bluetooth 滑鼠普通電源重開及外供電 USB Hub 拔插後的新節點。 [BuffyBox 補丁][buffy]
2. **gpm 試驗失敗**。熱插後仍握已刪除的 event fd。gpm evdev 的 16-byte 讀取假設也與 AArch64 的 24-byte `input_event` 和觀測到的 `EINVAL` 一致。撤除 gpm 和輪詢 helper。BuffyBoard 游標範圍是虛擬鍵盤區。 [BuffyBoard 上游][buffy-upstream]
3. **第一個畫面沒有完整鍵盤**。Nura 已將鍵盤排在 `getty@tty1` 後，但 `Type=idle` 可在 agetty 尚未開啟 tty 先顯示 started。只將 tty1 改用 `Type=exec`，沿用 BuffyBoard 重畫與尺寸調整。另一個顯示服務曾在打開 VT 取得 controlling tty、導致 SIGHUP，兩處 open 加 `O_NOCTTY`。 [Getty 順序][getty] · [VT open 提交][noctty]
4. **登入提示重印**。link/IP 改變可觸發空的 `/etc/issue` 重讀。util-linux 2.42.3 的修正涵蓋有內容的 issue buffer，2.42.4 仍有空 issue 路徑。tty1 使用 `--noissue` 和 `--noclear`，USB 串列保留原服務。microSD 冷開驗證完整鍵盤及單一提示。 [Getty 修正][issue]

### USB ACM 與關機

14-r22 之前，PID 1 清理 ttyGS0 時可在核心 `gs_close` 阻塞約 15 秒。加上裝置專用 serial-getty override，讓 agetty 管理終端，保留 udev 啟動。實測 ACM 登入及 sudo，也在獨立掛載 `/boot` 的 VM 驗證簽章 APK 升級。14-r22 仍有關機後 USB 再出現、boot ID 改變的案例。後續有卸載與同步紀錄，但最終 root 卸載與長時間維持關機尚缺完整觀測。[ACM 修正][acm] · [14-r22 關機](../CONSOLE-R22.md) · [14-r26 關機與溫控](../../CONSOLE-R26.md#關機與溫控)

### 自動熄屏、Plymouth、LightDM 與 Xfce

- **黑屏但背光亮**。VT blank、framebuffer blank 和 WLED 是三種狀態，只讀亮度會誤判第一次短按。板級工具按序解除 blank、恢復背光及重畫 BuffyBoard。r8 用既有 backlight power API 保持亮度設定，曾驗六組喚亮事件及實體鍵鼠。此處為顯示息屏，整機 suspend 另驗。[背光提交][backlight]
- **Plymouth／LightDM**。14-r19 的 `plymouth quit` SIGSEGV 未取得 core。另有 SD 上舊 LightDM 卡在 quit-wait。14-r20 用 Nura `kernel-cmdline.d` 移除 splash 並選 Console。14-r26 以 `multi-user.target` 為預設並移除強制 `systemd.unit=`，讓圖形系統可正常選用 graphical target；LightDM drop-in 沿用 Plymouth quit。 [裝置設定][device]
- **Xfce 觸控及旋轉**。14-r27 手動安裝缺 Xorg `xf86-input-libinput`，核心有觸控事件、登入畫面卻無法點。補裝後恢復。board-profile 1-r4 使用板級加速度計矩陣、IIO 回報、XRandR 與 XInput 同步顯示及觸控方向。14-r25 實測四向。 [板級配方][profile]
- **電源鍵與 watchdog**。Nura Console 關閉 logind 的預設電源鍵動作。將原 evdev helper 封裝為 systemd 服務，OpenRC 路徑也保留，約四秒長按是正常關機請求。Xfce 中 DPMS 喚亮與 screensaver 解鎖視窗分開驗證。server-recovery 依真實硬體 watchdog 啟動 BusyBox，正常開機與狀態讀回不能證明 watchdog 真正重啟或恢復外電後自動開機。 [裝置服務][device] · [恢復套件][recovery]

### CPU 降頻

電池六區 JEITA 和 USB-C 接頭保護在核心驅動中執行。裝置 systemd 的 udev 規則負責 CPU 被動門檻。實機停止充電、恢復、CPU 負載與 GPU 溫度模擬各有測試。[電池與 SoC 溫控](USB-POWER.zh-TW.md#電池溫度與充電策略)

14-r26 以 udev 設定八個 CPU 溫區的 75°C／78°C 被動門檻，保留 2°C 遲滯與 110°C 臨界保護。14-r26 自建實機 CPU 滿載時 cooling state 提升且可用頻率下降，卸載後復原。14-r25 的 AV1 播放是不同負載；被動門檻是開始降頻的溫度，並非最高溫度。[14-r26 實測](../BUILD-R26.md#2026-12-02-自建映像實機驗收)
[device]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r
[initfs]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/postmarketos-initramfs-z01r
[resize]: https://github.com/eyesblue/z01r-linux/commit/650928fc180f
[reindex]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/postmarketos-mkinitfs/0001-z01r-reindex-merged-initramfs-modules.patch
[slots]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r/90-z01r-installed-boot.conf
[loader]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/msm-firmware-loader/0001-fix-tmpfs-mounting.patch
[buffy]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/main/buffybox/0001-enable-udev-input-monitor.patch
[buffy-upstream]: https://gitlab.postmarketos.org/postmarketOS/buffybox/-/tree/3.6.0/buffyboard
[getty]: https://github.com/eyesblue/z01r-linux/commit/45c0054399ae
[noctty]: https://github.com/eyesblue/z01r-linux/commit/5e295f9e1990
[issue]: https://github.com/eyesblue/z01r-linux/commit/0d451f250abe
[acm]: https://github.com/eyesblue/z01r-linux/commit/6721bb25ac9e
[backlight]: https://github.com/eyesblue/z01r-linux/commit/a3e5499eb9a7
[profile]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-board-profile
[recovery]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/z01r-server-recovery
