# 給 AI 與新維護者的交接

先讀 [發布版本與建置](RELEASE.md)、[問題與解法](PORTING.md)、[引用來源及本地經驗](PATCHES.md)。這三頁連同提交索引是本交接的一部分，包含問題再現、因果、整合、失敗試驗和證據邊界。目標是用全新的 ARM64 Linux 主機接續，原 UTM 的 VM、磁碟和帳號都可不存在。本頁區分公開可重建部分與維護者私下保存的裝置資料；先驗證兩者已可讀，再退役舊環境。

## 1. 確認你拿的是哪一版

- 唯一發布目標是 ASUS ZenFone 5Z ZS620KL／Z01R，ARM64 SDM845，DTB `qcom/sdm845-asus-zs620kl.dtb`。精確版本 Linux p61-r5、Nura Console systemd 14-r20。記錄當前 boot ID、mount backing device、kernel release、APK 版本、DTB／initramfs 雜湊和實際 A/B 讀值，切勿用早期報告的 active slot 代替當前狀態。
- 公開 Git：`https://github.com/kingofeyesblue/z01r-linux.git` 的 `z01r/integration` 和固定 tag `z01r-v0.1.0-test2`。共同上游起點 `5f71fe8ec51e7592c0c90858416eadf855e7c835`，原 MR !150 head `697a6cf0ff6ada775f3b15bf86d01de46aa5e6eb`。tag 的核心路徑與本地 `a2aa00a384b9ffa714c0c851d62efba1bff4129b` 相同，建置參數／配方另存在 release 目錄。公開版用已清理的 test1 祖先，別把本地原始歷史直接推上去。 [提交映射](https://github.com/kingofeyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/test1-commit-map.tsv)
- Nura 開發快照的完整 pmaports tree 版本 `81741c93a42ed9174ccada7798d647d0092f3ac8` 已匯出為 VM 外的 `pmaports-r20-tree.tar.gz`。公開 snapshot 下保留 [板級配方 overlay](https://github.com/kingofeyesblue/z01r-linux/tree/z01r-v0.1.0-test2/Documentation/z01r/release/pmaports-overlay) 與 [r20 補丁](https://github.com/kingofeyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/release/console-r20.patch)。r20 只在 systemd 子包納入 `/usr/lib/kernel-cmdline.d/90-z01r-console-boot.conf`，並精確釘選 kernel p61-r5 與共用套件版本。OpenRC 實驗線有另外的意圖，除非明確決定不要混用。
- 最後重裝流程是先覆寫既有 clean 14-r19 的 nested userdata，再借指定 SD 完成兩包升級和 boot_a 配對。內部 A 槽已實機重新啟動。SD 冷開 14-r20 的一般使用者 nmtui、tty1、鍵盤、ECM/ACM、喇叭、獨立錄音與長按電源通過。p61-r5 尚未重驗全部長時間 suspend、Hub、桌面或電話功能。

## 2. 重建輸入和 VM 外復原資料

| 資料 | 從哪裡恢復 | 如何驗證 |
| --- | --- | --- |
| Linux source / config | 公開 tag 和 release/config-asus-z01r.aarch64 | 公開 tag、追溯提交、比對 kernel-only tree；歷史純核心 tree f199a4c8bf05bdd55d6a820e3f98c60e8760dca8。 |
| 歷史 kernel APK 原始輸入 | [原始配方及 26 補丁](https://github.com/kingofeyesblue/z01r-linux/tree/z01r-v0.1.0-test2/Documentation/z01r/release/kernel-aports)，以及維護者 VM 外保存的 `linux-z01r-8061504e4e0e.tar.gz` | SHA-256 b7277fd7d21d890fc119ce7cb00c93b5acc8359263aa0444879122d2771204da。歷史的 archive 基底 8061504e4e0e 不是 !150 起點。用配方的 SHA-512 確認每一輸入，按順序重播；直接使用發布 tag 時其程式已包含差異，勿再重套。 |
| Nura 套件樹、配方與原有版本 | 私人復原資料的 `pmaports-r20-tree.tar.gz` 及公開 overlay；查 APKBUILD 的 repository、source、Python/Bash 和 systemd 依賴 | 對照固定提交及歸檔 SHA-256，從 14-r20 的 APK metadata、乾淨系統 package list、apk world 和 repo 索引核對。移動中的 edge 索引可能不再提供舊二進位，保留已驗簽 APK 或用該 snapshot 重建。 |
| 原廠裝置資料 | 從同一物理手機的 factory persist／vendor 及私有救援備份唯讀取得。ASUS MR16 source ZIP 可從 PATCHES 的官方鏈結取得 | ZIP SHA-256 db95a8642ed528520d396b83ce7935952c1abf5328007daee1730bddaa272692；ZAP 四檔、Wi-Fi MAC、校正資料逐位元或以指紋核對。含 journal 的 ext4 工廠分割區，唯讀採 ro,noload 以避免 replay。禁止用別台 MAC 或校正。 |
| 原部署成品與回復 | Mac 專案內既有 `artifacts/z01r-r18-btf-20261127`、`artifacts/z01r-nura-console-r20-20261128`、`firmware/android-a` 與 `extracted` | 依原 SHA256SUMS 檢查完整檔案。保存快照與回復映像只作私有參考並使用一致配對；開機映像含原廠韌體及特定 UUID，避免公開及跨設備重用。舊 SSH／rootfs 設定需用安全方式重置。 |
| 證據 | 公開 [證據摘要](evidence/README.md)；私有 Mac 內 `docs/` 和 `workspaces/nura-maintenance/reports/` | 用日期、報告名、版號和 manifest 對照。歷史日誌的 VM 路徑只是標籤，原 VM 不是讀取報告的前提。 |

若需要從零建置，安裝 ARM64 Linux 實機或使用任一可執行 ARM64 Linux 的 VM；UTM 不具特定功能依賴。使用與 RELEASE 相同 LLVM/pahole 版本，存放乾淨的原始碼、獨立 O=、小型驗收結果及簽章庫。實際完整 kernel build 前查可用空間，至少 15 GiB，目標 30 GiB，最多兩個 active kernel worktree 和完整輸出。舊試驗先保存 commits、唯一輸入和證據。用 git worktree remove，勿刪 branch 或 Git objects 擠出空間。歷史快照的私有簽章金鑰是否仍可用由維護者確認。全新環境可以持有新的私鑰並重簽相依的 kernel、module 和 APK，發佈時只提供公鑰，歷史 artifact hash 不應拿來宣稱二進位等同。

## 3. 實際把 Linux 和 Nura 接起來

1. 依 RELEASE 建 kernel，核對 config 變更、kernel.release、Image.gz、ASUS DTB、1175 個簽章 module 的清單。從 `vmlinux` 檢查 BTF section；module 留 BTF 與正確 vermagic。打包到 Nura 時使用對應版本的 Alpine/abuild 與 Nura mkinitfs 配方，先建立簽章小型 APK repo，務必驗證索引與 APK。SD 安裝前從 `apk --simulate` 讀預期交易。任何 M= 單模組重建需核對實際 O= 產物、build ID、live symbol，不能從工具結束碼推定部署成功。
2. 以正常交易裝入匹配的 kernel 與裝置包。乾淨 ARM64 測試環境可用 chroot/VM；完整驗證需獨立掛載 /boot 與 /tmp，讓 df、boot-deploy 及 mount lineage 正確。先做離線交易，實機之後驗 systemd 觸發。物理手機的 SD 維護交易不允許一般 boot-deploy hooks 意外寫 UFS，需用 VM 已對齊的產物並記錄所省略 hook。
3. initramfs 除早期 storage/USB/firmware 及正確 release 模組，還要四個 OEM ZAP 檔。在這版本由 mkinitfs 的 `30-asus-z01r-gpu.files` 找到備妥的 staging 檔。來源 `a630_zap.mdt` 最終名為 `a630_zap.mbn`，另有 b00/b01/b02。檢查完整 cpio manifest，不能從 OEM 刷寫工具取得別機資料或把 capsule 等同固定 ROM。
4. Android legacy boot 使用 append-DTB 的 Image.gz，載入位址 kernel 0x00008000、ramdisk 0x01000000，page size 4096。歷史驗收核心+DTB 為 16,710,139 bytes，離 ramdisk 34,309 bytes。每次重建檢查尺寸、offset、UUID 和 DTB 完整性。可用 [既有重包工具](https://github.com/kingofeyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/release/repack-boot-dtb.py) 將可信的同型 Boot header、正確 DTB、kernel、ramdisk 配對。
5. SD 使用一般 512-byte GPT 的兩個分割區。內部使用 userdata 上 4 KiB sector 的 nested GPT，root ext4、boot ext2，分開 UUID。由實際掛載提取 `pmos_boot_uuid` 與 `pmos_root_uuid` 到命令列。在 SD 使用 CID／UUID 守衛，驗證已進入指定 root 再採集。使用 `fastboot boot` 第一次驗 kernel，屏幕和 USB 可分開失效。重寫 userdata 清除原有資料，必須取得當次同意。不要把 SD 的 UUID 寫到內部 Boot，也不要藉測試更動 A/B、OEM persist 或 modem 分割區。
6. 讀回 kernel release、實際開機 boot ID、root 和 boot 的 UUID／backing pathname、`/boot/boot.img` 和分割區同長前綴雜湊、initramfs、BTF 和 module 版本。以 UFS 統計、兩槽全長 hash、主備 GPT、槽成功旗標、工廠 MAC 指紋做前後對比。不要以多週前的基準取代同輪測前讀值。正式 A 安裝後才檢查成功標記及試開額度。維護時保留可用回退和進入 Fastboot 的方式。

## 4. 下一輪應怎麼接

- 有新故障先分類：Fastboot 傳輸、kernel 落地、initramfs、rootfs、實體顯示及 userspace。首開空白先用 serial / USB、pstore、已驗證對照映像；沒有 Linux 輸出時可以說未取得證據。圖形要比第一個 frame，audio 同時測音、PCM 與狀態；供電更改先核對原廠行為及 fail-closed，保留保護。
- TX11 守住兩條開機警告。找到匹配 OTA／vendor 後找 `mixer_paths*.xml`、`audio_platform_info*.xml` 和 HAL 的 `SPKR_VI_2` 操作，追到實體 `VIINPUT`、擴大器、時鐘和 Q6 endpoint。TX9／10／13 有實測，TX11 只有固定 PCM 的對照。不要加虛構 DAPM 路由來消訊息。
- GLINK、DWC3、TCPM、ath10k、ICC 有作者公開版本、維護者討論或等價上游差異。先用 patch ID、程式語意和最新 maintainer branch 比對，再決定撤回本地變更。對齊 build ID 後用符號化定位 panic；用 firmware/SMMU/IRQ 事件和可單獨改動的對照證明因果。拒用「編過」當作功能驗收。
- 目前可做的實機擴展為：長 idle USB、Mac 睡眠喚醒、各供電 Hub、OTG role、Bluetooth PAN、耳機和 PWM／sensor 回歸。先列完整驗收矩陣及備份，正式發布維持已證明的 Console 功能。電話、SIM、行動數據與 XFCE 不在本版範圍。
- 新功能先查 Linux、sdm845-next、同族機型、Nura、共用包的直接／間接依賴、子包與 install_if。沿用已有人審的功能。確有必要才偏離上游，說明板級證據、相容性和維護成本。清楚標示 AI 參與及人審狀態。
