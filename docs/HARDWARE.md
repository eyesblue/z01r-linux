# ZenFone 5Z 硬體支援與使用說明

[English](HARDWARE.en.md) · [移植技術紀錄](porting/README.zh-TW.md)

適用於 ASUS ZenFone 5Z（ZS620KL／Z01R）的 Nura Linux 移植。下表列出歷來在這支手機上實際用過的功能，各項範圍以實測紀錄為準。[新版下載與刷機](INSTALL.md)

## 已可使用

| 裝置 | 使用方式與實測結果 |
| --- | --- |
| 螢幕、觸控與桌面 | Nura Console、觸控鍵盤 BuffyBoard、Xfce／LightDM 均可使用。14-r25 已通過內部 A 槽乾淨安裝及 Console、Xfce 兩種開機。選裝 Xfce 自動旋轉後，可跟隨四個方向旋轉畫面並調整觸控座標。 |
| Adreno 630 | Freedreno 的 GBM 繪圖及 Turnip 的 Vulkan 渲染都曾在實機通過。 |
| 內部 UFS 與 microSD | 可從內部 A 槽開機，也可從測試 microSD 啟動。手機的 microSD 插槽已實測檔案讀寫。 |
| 內建 Wi-Fi | 可用手機 Console 的一般帳號透過 `nmtui` 連線。已驗證區網 SSH 和重開後自動連線。 |
| USB-C 連電腦 | 支援 USB 虛擬網路（ECM）及 USB 串列主控台（ACM）。另外曾在同一台手機和 Mac 上驗證 NCM。 |
| USB-C OTG／Hub | 直連和手機供電 Hub 已實測鍵盤、滑鼠及 Sony 隨身碟。外供電 Hub 也驗過 FAT32 讀卡機及 RTL8153 網卡，包含儲存裝置讀寫，以及網卡取得 IP 並連通區網閘道。 |
| 藍牙輸入 | Logitech M585／M590 滑鼠已實測配對與輸入。Apple 巧控鍵盤也曾實測配對、按鍵，以及鍵盤電源重開後連回。 |
| 藍牙耳機播放 | 14-r26 自建映像已用 QCY AilyPods 驗證 A2DP 播放，使用者確認聽到測試音。這次測試先從手機原廠資料暫時初始化控制器位址，並安裝 `pipewire-spa-bluez`。 |
| 內建雙喇叭、內建麥克風 | 內建雙喇叭已實際聽測左右聲道與雙聲道。內建麥克風已在 p61-r5／14-r20 驗證錄音，PipeWire 的 PulseAudio 相容服務可用。 |
| 3.5 mm 音訊 | 已驗插拔辨識、3.5 mm 左右聲道播放及 Apple 四節耳麥辨識。較後的 7.4 #48 也複驗了耳機插拔事件。 |
| 動作與光學感測 | SSC 已讀到加速度、陀螺儀、磁力及融合羅盤樣本。加速度計已用於 Xfce 自動旋轉。正面光線及接近感測器已驗遮光、貼近與移開，背面 RGB 感測器已驗三色色卡響應，可讀取對應原始值。 |
| 電源、充電與休眠 | Xfce 的實體音量加減鍵已實測。已驗 USB-C 基本充電、電源鍵觸發關機流程、正常重開時卸載與同步，以及 RTC 喚醒後恢復 Wi-Fi 或 USB SSH。實體電源鍵也經使用者實測可從休眠喚醒。 |

## 各項功能的使用範圍

- **Xfce 觸控**。14-r27 手動裝 Xfce 後，如登入畫面沒有觸控，請從 Console 或 USB SSH 安裝 `xf86-input-libinput`，再重開圖形登入。這個套件已在實機補裝並成功登入。
- **USB-C 規格**。ZenFone 5Z（ZS620KL）的 USB-C 資料傳輸僅支援 **USB 2.0 High-Speed（最高 480 Mb/s）**，不支援 USB 3。此機型也不支援透過 USB-C 原生輸出 DisplayPort 或 HDMI。 [ASUS 官方規格](https://www.asus.com/cz/news/5m7xdgqkbjx8hkeu/) · [發布版裝置樹](https://github.com/eyesblue/z01r-linux/blob/54ea45a14fbaf9a8aff602dffa244ba7dfa99091/arch/arm64/boot/dts/qcom/sdm845-asus-zs620kl.dts#L5006-L5020)
- **QCY AilyPods 自動重連**。第一次配對時控制器未開啟可配對模式，BlueZ 曾顯示 `Paired: yes`、`Bonded: no`，斷線後配對狀態消失。重新配對前暫時執行 `bluetoothctl pairable on`，核對核心顯示 `bondable`。配對後確認 `Bonded: yes` 和磁碟上的 LinkKey 紀錄，將耳機設為信任，再關閉可配對模式。放回充電盒確實斷線，取出後自動連回，PipeWire 也重新出現 A2DP 輸出。 [BlueZ 配對與 bonding 文件](https://github.com/bluez/bluez/blob/master/doc/bluetoothctl-mgmt.rst)
- **QCY AilyPods 重開與休眠**。14-r27 標準預製映像在 ZenFone 5Z 實體 A 槽乾淨安裝後，重新配對並保存金鑰。最終一輪在重開前取出並戴好耳機，重開後全程未登入或手動連線，也未把耳機放回盒。日誌確認 A2DP 自動連線、輸出進入 `RUNNING` 並播完測試音，使用者確認有出聲。另一次約 26 秒的 `s2idle` 測試中，RTC 喚醒後無須手動連線，使用者也確認出聲。休眠期間的連線狀態未觀測。開機流程從手機原廠分割區讀取本機控制器位址，使用 BlueZ 儲存的配對資料尋找單一已保存金鑰且受信任的 A2DP 裝置。若有多個符合的裝置，可手動選擇。[14-r27 配方](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports-r27)
- **藍牙與音訊**。藍牙耳機麥克風、藍牙網路分享，以及 3.5 mm 耳麥的實際收音與線控尚待驗證。WCD934x 的 TX11 是另一路專用回授，內建麥克風錄音已另外驗收。
- **感測與視訊**。目前提供光學原始值，照度校準及接近／遠離事件尚未整合。動作感測已有樣本與旋轉驗收，羅盤的絕對準度仍待確認。圖形加速已驗，影音硬體解碼待用實際串流驗證。
- **電源**。原廠快充在移植版的表現與長時間休眠仍待驗證。曾觀察到關機後再次開機。[關機、卸載與重開紀錄](../CONSOLE-R26.md#關機與溫控)

## 尚未完成的手機功能

| 裝置 | 目前進度 |
| --- | --- |
| 主鏡頭、廣角、前鏡頭、閃光燈、OIS | Z01R 的相機板級整合尚未完成，公開測試映像尚無可用的拍攝流程。 |
| 指紋辨識 | 原廠板級資料描述 Goodix 感測器，Linux 的完整指紋辨識流程尚未驗收。 |
| SIM、通話、簡訊、行動數據與 GNSS | 已做數據機底層整合，行動通訊及衛星定位尚未列入可用功能。 |
| NFC、震動回饋 | 仍待實機功能驗收。 |

14-r26 自建映像已通過 A 槽冷開機、Console 與負載降頻測試。Xfce／LightDM 的圖形開機驗收使用 14-r25。[14-r26 實機驗收](BUILD-R26.md#2026-12-02-自建映像實機驗收) · [14-r26 安裝與驗收紀錄](../CONSOLE-R26.md)。

核心與板級修正見 [移植紀錄](PORTING.md)，版本資訊見 [發布與建置](RELEASE.md)。
