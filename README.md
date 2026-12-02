# ASUS ZenFone 5Z (ZS620KL / Z01R) · Linux 7.4 and Nura

> [!WARNING]
> 這是測試用映像，系統可能仍有錯誤。請先確認你了解刷機步驟、影響範圍及復原方式，並備份重要資料。刷寫會清除手機的 `userdata` 分割區。使用本映像的風險由使用者自行承擔，作者對因刷寫或使用本映像造成的任何損失概不負責。

## 14-r27 下載

ASUS ZenFone 5Z（ZS620KL／Z01R）的 Console 配對映像。刷寫前請先核對 SHA-256，再依 Release 的手動 Fastboot 步驟安裝到實體 A 槽。

[手動 Fastboot 步驟與首次登入](https://github.com/kingofeyesblue/z01r-linux/releases/tag/14-r27) · [boot.img](https://github.com/kingofeyesblue/z01r-linux/releases/download/14-r27/boot.img) · [asus-z01r.img](https://github.com/kingofeyesblue/z01r-linux/releases/download/14-r27/asus-z01r.img) · [SHA256SUMS](https://github.com/kingofeyesblue/z01r-linux/releases/download/14-r27/SHA256SUMS)

## 試開前先看

- **Fastboot 臨時開機**。`fastboot boot boot.img` 只對當次有效。正常重開後，手機會依內部 A／B 槽的狀態載入已安裝的系統。若內部留著舊環境，重開後可能看到舊版套件、不同的 Wi-Fi 設定或 `nmtui` 授權。這些差異是 Fastboot 試開的正常結果。
- **預製 Nura Console 安裝映像首次登入**。帳號 `user`，初始密碼 `00000000`。登入後請用 `passwd` 更改密碼。

[預製包刷機](#14-r26-刷機步驟) · [檔案系統](#檔案系統) · [自行編譯](#用-pmbootstrap-自行編譯)

## 硬體支援一覽

### 已可使用

- **顯示與輸入**。內建螢幕、觸控、Console、Xfce 與 Adreno 630 圖形加速。Xfce 可選裝四方向自動旋轉，觸控也會跟著轉向。
- **儲存與網路**。內部 UFS 和 microSD 開機、Wi-Fi、USB 網路和 USB 串列主控台。
- **USB-C 與藍牙輸入**。本機 USB-C 資料傳輸僅支援 **USB 2.0**，不支援 USB 3。已實測 OTG USB 鍵鼠、隨身碟、讀卡機、RTL8153 有線網卡，以及藍牙滑鼠和鍵盤。
- **音訊與感測**。內建雙喇叭、內建麥克風及 3.5 mm 播放。QCY AilyPods 的 A2DP 播放與取出充電盒後的自動重連均已通過實測。14-r27 預製映像已驗證在耳機保持開啟時，重開後無須登入或手動連線即可出聲，休眠喚醒後也能出聲。加速度計可作螢幕旋轉，光學感測可讀取光線、接近與 RGB 原始值。
- **充電與按鍵**。USB-C 基本充電及 Xfce 的實體音量鍵已實測。

### 尚未提供的功能

相機、閃光燈及 OIS 尚未完成。指紋辨識、行動通訊、衛星定位與 NFC 尚未列入可用功能。USB-C 連接埠使用 USB 2.0，原生螢幕輸出不在本機規格內。耳麥收音與線控尚待驗證，其他細節見[硬體支援與使用說明](docs/HARDWARE.md)。

## 14-r26 刷機步驟

**這是內部 A 槽乾淨安裝，會擦除整個 `userdata`。** 先備份手機資料，並確認 ZenFone 5Z（ZS620KL／Z01R）的 bootloader 已解鎖。

1. 準備完整的 **14-r26 預製安裝包**，保留 `install-clean.sh`、`verify-installed-a.sh` 和 `payload/` 的原始目錄結構。包內的 `boot.img` 和 `userdata.img` 必須配對。**GitHub 目前尚未提供這組預製映像的下載。** 已取得安裝包才可繼續。
2. 電腦準備 Fastboot、Bash、Python 3 和 OpenSSH。手機進入 bootloader Fastboot 後用 USB 連接，執行 `fastboot devices` 取得序號，並確認要安裝的裝置目前選定 A 槽。 [Android SDK Platform-Tools](https://developer.android.com/tools/releases/platform-tools)
3. 在安裝包目錄執行 `bash install-clean.sh '手機的序號' user`，把引號內文字換成實際序號。安裝程式先核對 SHA-256，再刷寫 `userdata` 和 `boot_a`，接著正常重開。
4. 保持 USB 連線，主機需能連到手機的 USB SSH 位址 `172.16.42.1`。依提示登入，等安裝程式驗證 A 槽、根檔案系統和溫控，看到 `R26_INSTALLED_A_SUCCESS` 才算完成。

14-r26 的 pmbootstrap 自建映像已通過實體 A 槽冷開機、Console 與 75／78°C 負載降頻測試。14-r25 已驗證 Xfce／LightDM 圖形開機。[14-r26 實機驗收](docs/BUILD-R26.md#2026-12-02-自建映像實機驗收) · [預製包刷機說明](CONSOLE-R26.md#內部-a-槽安裝)

### 從 Nura 重開進 Fastboot

systemd 的 `--reboot-argument` 會把 `bootloader` 傳給 Linux 核心。ZenFone 5Z 的裝置樹在 Qualcomm PON 節點定義了 `mode-bootloader = <0x02>`。在此機型上，這個模式會進入 Fastboot，已用 14-r27 實機確認。[systemd 參數說明](https://www.freedesktop.org/software/systemd/man/latest/systemctl.html#--reboot-argument=) · [ZenFone 5Z 裝置樹](https://github.com/kingofeyesblue/z01r-linux/blob/54ea45a14fbaf9a8aff602dffa244ba7dfa99091/arch/arm64/boot/dts/qcom/sdm845-asus-zs620kl.dts#L5745-L5749)

在 ZenFone 5Z 的 Nura Console 執行：

```sh
sudo systemctl --reboot-argument=bootloader reboot
```

手機顯示 Fastboot 後，在電腦執行 `fastboot devices -l` 核對序號。若已在 Fastboot 並要重新進入 bootloader，從電腦執行 `fastboot -s 序號 reboot bootloader`。[Android Fastboot 指令](https://source.android.com/docs/core/architecture/bootloader/fastbootd#fastboot-commands)

### 檔案系統

`boot.img` 寫到實體 `boot_a`，內含核心、DTB 和 initramfs。`userdata.img` 是寫入內部 `userdata` 的 Android sparse 映像，裡面已建好 4 KiB 扇區的 GPT、**ext4 根檔案系統 `/`** 和 **ext2 開機檔案系統 `/boot`**。刷寫時使用配對映像，無須另外格式化或手動建立分割區。[檔案系統配置與開機後檢查](CONSOLE-R26.md#檔案系統配置)

## 用 pmbootstrap 自行編譯

1. Clone [`z01r/pmaports-r26`](https://github.com/kingofeyesblue/z01r-linux/tree/z01r/pmaports-r26) 分支，將該目錄交給 `pmbootstrap --aports`。
2. 執行 `pmbootstrap init`，選 `asus`／`z01r`、Console、systemd。依完整說明建置配方並設定 Console。
3. 用 `pmbootstrap install --no-split --sparse --filesystem ext4 --sector-size 4096` 產生映像，再用 `pmbootstrap export` 匯出配對的 `boot.img` 與 `asus-z01r.img`。

[14-r27 編譯、匯出及自行刷寫](docs/BUILD-R27.md) · [14-r26 建置與驗收](docs/BUILD-R26.md)

## 程式碼

- [Z01R 核心原始碼](https://github.com/kingofeyesblue/z01r-linux/tree/z01r/integration) · [發布標籤](https://github.com/kingofeyesblue/z01r-linux/tags)
- [14-r26 裝置套件來源](packages/device-asus-z01r/) · [CPU 降頻規則](packages/device-asus-z01r/90-z01r-cpu-thermal.rules)

## 說明文件

- [硬體支援、限制與待完成功能](docs/HARDWARE.md)
- [14-r26 安裝、開機、Xfce、關機與溫控](CONSOLE-R26.md) · [14-r22 USB 串列與關機紀錄](docs/CONSOLE-R22.md)
- [核心發布與建置](docs/RELEASE.md) · [移植過程](docs/PORTING.md) · [補丁來源](docs/PATCHES.md)
- [維護交接](docs/AI-HANDOFF.md) · [驗收證據索引](docs/evidence/README.md)
