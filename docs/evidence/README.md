# p61-r5／14-r20 測試結果

本頁整理 ASUS ZenFone 5Z 在 Linux p61-r5 與 Nura Console 14-r20 的公開驗證結果。最新版映像有獨立的版本與測試範圍。[核心發布紀錄](../RELEASE.md) · [映像驗證範圍](../INSTALL.md#版本與驗證範圍)

| 項目 | 驗證結果 |
| --- | --- |
| 核心與 BTF | p61-r5 建置產生 1,175 個有 BTF 的模組。以 systemd 的檔案系統限制測試確認允許 ext4、拒絕 tmpfs。 |
| microSD 開機 | 14-r20 從 microSD 冷開至文字主控台，登入提示、螢幕鍵盤及 Wi-Fi 重連通過測試。 |
| 內部 A 槽 | 實機重新啟動後確認由 A 槽開機，`/boot` 與根檔案系統來自 `userdata` 內的配對分割區。 |
| 音訊與關機 | 內建喇叭播放與麥克風錄音通過測試。關機日誌記錄電源鍵服務啟動關機並同步檔案系統。 |

## 跨版本硬體證據

- [USB 2.0 OTG、接頭保護、電池 JEITA、CPU/GPU 降頻](../porting/USB-POWER.zh-TW.md) 詳列基準、已安裝版及故障測試類型。
- [影音、硬體解碼、感測和儲存](../porting/KERNEL-IO.zh-TW.md) 包含實機 H.264、音訊與資料讀回。

## 公開校驗資料

- [14-r20 套件清單](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/evidence/vm-r20-packages.txt)
- [14-r20 APK 雜湊](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/evidence/r20-apk-sha256.txt)
- [p61-r5 核心 APK 雜湊](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/evidence/p61-r5-apk-sha256.txt)

p61-r5 歷史核心映像的 SHA-256 為 `541e2762115297730c4ff81ba569c640f2f94e65d32b37845741a31dce36942e`，裝置樹為 `be8478220d08a90bbea4aaf50708f0073822c6f2e401940249df271db0ba19b1`。各驅動的問題與修正依據見[移植紀錄](../PORTING.md)及[補丁來源](../PATCHES.md)。
