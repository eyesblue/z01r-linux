# Nura Console 14-r26 安裝與驗收紀錄

本頁適用於手上已有的 14-r26 標準安裝包。從 GitHub 下載新版請看[目前的刷機指南](docs/INSTALL.md)。

適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）。14-r26 使用 **p61-r5** 核心。預製映像與 APK 已完成建置及 SHA-256 校驗。14-r26 的 pmbootstrap 自建映像已通過實體 A 槽冷開機、Console 與 75／78°C 負載降頻測試。14-r25 已在實機通過乾淨安裝與圖形開機。這次 14-r26 實機驗收使用自建映像，預製包及其 USB SSH 安裝流程仍待完整複驗。[自建映像實機紀錄](docs/BUILD-R26.md#2026-12-02-自建映像實機驗收)

## 試開前先看

- `fastboot boot boot.img` **只對當次開機有效**。正常重開後，bootloader 會選擇內部可開機槽位上的映像。若內部還留有另一版系統，看到不同的套件、Wi-Fi 設定或 `nmtui` 授權是 Fastboot 試開的正常結果。
- 此 14-r26 標準安裝包的首次登入帳號為 **`user`**，初始密碼為 **`00000000`**。登入後可用 `passwd` 更改。

## 內部 A 槽安裝

**適用於已解鎖的 ZS620KL／Z01R。乾淨安裝會清除整個 `userdata`，請先備份。** 需要同一包的 `install-clean.sh`、`verify-installed-a.sh` 和完整的 `payload/`，包括配對映像、`SHA256SUMS` 和包內的 USB SSH 主機公鑰。這組 14-r26 標準安裝包未上架 GitHub Releases。

1. 電腦準備 Bash、Python 3、OpenSSH 和 Fastboot。手機進入 bootloader Fastboot 並連上 USB。 [Android SDK Platform-Tools](https://developer.android.com/tools/releases/platform-tools)
2. 用 `fastboot devices` 取得序號，再用 `fastboot -s '手機的序號' getvar current-slot` 確認回報 `a`。如回報其他槽位、A 槽不可開機，或無法確認裝置及分割區，先查明再安裝。
3. 切到完整安裝包目錄，將下方指令中的序號換成實際值。程式會校驗檔案與分割區容量，擦除並寫入 `userdata`，刷寫 `boot_a`，再正常重開機。

   ```sh
   bash install-clean.sh '手機的序號' user
   ```

4. 保持 USB 連線，讓電腦能透過 USB 網路連到 `172.16.42.1` 的 SSH，依提示登入並完成驗收。看到 `R26_INSTALLED_A_SUCCESS` 才算成功。若停在首次開機或 SSH 未出現，先排查開機狀態，再決定是否重啟。

刷寫 `boot_a` 後，A 槽的成功旗標會清除。主機在觸發正常重啟後，驗證手機序號、A 槽、內部 `userdata` 掛載來源、root 與 boot UUID、實體 `boot_a` 雜湊，以及 systemd 已啟動至 `multi-user.target`，才讓既有的 `qbootctl.service` 以一次性標記確認成功。暫時 Fastboot 或 SD 試開不會觸發這項成功標記。

若已從內部 A 槽開機，重開卻進入 B 槽，可用 `sudo qbootctl` 及 `findmnt -no SOURCE,UUID /` 核對實際槽位、旗標和根檔案系統。A 槽未持久標記成功且重試用盡時，bootloader 可能回退至 B。r24 實機的下一次正常重開讀回 A 槽 `Successful=1`、`Bootable=1`；r25 乾淨安裝也讀回 A 槽成功。[Android A/B 開機流程](https://source.android.com/docs/core/architecture/bootloader/updating)

### 檔案系統配置

| 隨包檔案 | 寫入位置 | 內容 |
| --- | --- | --- |
| `payload/boot.img` | 實體 `boot_a` | Android 開機映像，內含 p61-r5 核心、Z01R DTB、initramfs 與配對的 root、boot UUID。 |
| `payload/userdata.img` | 內部 `userdata` | Android sparse 映像，內含 4 KiB 扇區的 GPT。第一個分割區以 ext2 掛載為 `/boot`，第二個分割區以 ext4 掛載為 `/`。 |

開機時會從 `userdata` 啟用內部的 loop 分割區。系統啟動後可分別執行 `findmnt -no SOURCE,FSTYPE,UUID /` 和 `findmnt -no SOURCE,FSTYPE,UUID /boot`，核對檔案系統類型與 UUID。這組映像供內部安裝使用，microSD 有獨立的映像與分割配置。

## Console、Xfce 與旋轉

- Console 預設使用 Terminus **12 × 24**（`ter-v24n`），是原 8 × 16 的 1.5 倍。16 × 32 可在 `/etc/vconsole.conf` 選用 `ter-v32n`。
- 開機預設由 systemd 的 `multi-user.target` 控制，kernel 命令列已移除 `systemd.unit=multi-user.target`。安裝並啟用 Xfce／LightDM 後，可執行 `sudo systemctl set-default graphical.target` 並重開。回到 Console 時將目標改為 `multi-user.target` 並重開。
- 裝置套件讓 LightDM 啟動前執行既有的 `plymouth quit`。14-r25 實機的 Console 開機啟動 tty1 和 BuffyBoard，圖形開機進入 Slick Greeter，兩次都完成 Plymouth 等待工作。
- 選裝 `device-asus-z01r-board-profile-xfce4` **1-r4** 可讓 Xfce X11 的畫面與觸控跟隨機身。直向、左右橫向和倒轉均經實機操作確認。

## 關機與溫控

本版的 CPU udev 規則與原有 PMI8998 電池溫控同時存在。兩種保護的實機驗收和接頭保護見 [OTG、電池與 SoC 溫控](docs/porting/USB-POWER.zh-TW.md)。

14-r22 的 USB ACM 修正讓 `agetty` 管理 `ttyGS0`。14-r25 的正常重開日誌已記錄卸載 `/boot` 和韌體掛載、到達卸載目標、同步檔案系統與區塊裝置，下一次啟動也正常掛載 ext4。14-r26 自建映像執行 poweroff 後 USB Console 離線，按電源鍵後重新啟動並讀到新開機 ID。根檔案系統在 journald 結束後的最後卸載或切為唯讀，以及長時間維持關機，仍待直接觀測。

14-r26 裝置 systemd 套件透過 udev 在開機時將八個 CPU 熱區的被動降頻門檻設為 **75°C／78°C**，保留 2°C 遲滯與 **110°C** 臨界保護。實機重放熱區裝置事件後，八核都讀回預期值。以相同門檻在 14-r25 播放 YouTube AV1 720p30 近五分鐘，最熱核心峰值 68.3°C，播放器顯示 0／8,985 掉幀。更高畫質曾短暫超過 80°C；75／78°C 是降頻啟動門檻。

## 實機檢查

- 從 USB ACM 串列登入後，可用 `sudo qbootctl` 查 A／B 旗標、`cat /proc/cmdline` 查本次開機參數、`findmnt -nro SOURCE,FSTYPE,UUID /` 查實際根檔案系統，並用 `apk info -v device-asus-z01r device-asus-z01r-systemd` 讀回裝置套件版本。追查上次開機的成功標記可用 `sudo journalctl -b -1 -u qbootctl.service --no-pager`。r22 的首次乾淨安裝曾讀到 A 尚未標記成功，確切漏標時點缺少完整日誌。
- 核對上次重開的卸載與同步時，可用 `sudo journalctl -b -1 -o short-monotonic --no-pager`。下一次開機的 ext4 訊息可用 `sudo journalctl -b -k --grep=EXT4-fs --no-pager` 讀取。
- 播放測試可讀取 `/sys/class/thermal/thermal_zone*/temp`，依同目錄的 `type` 選出 `cpu0-thermal` 至 `cpu7-thermal`，溫度單位為千分之一 °C。頻率可讀取 `/sys/devices/system/cpu/cpufreq/policy*/scaling_cur_freq`（kHz），並同時記錄 CPU 降頻裝置的 `cur_state` 及播放器顯示的 codec、解析度、掉幀數。

後續文件更新見 [GitHub 發布首頁](https://github.com/eyesblue/z01r-linux)。

[14-r26 裝置套件配方](packages/device-asus-z01r/APKBUILD) · [CPU 降頻規則](packages/device-asus-z01r/90-z01r-cpu-thermal.rules)
