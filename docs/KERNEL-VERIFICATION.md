# p61-r5 核心重建與驗證

本頁說明 ASUS ZenFone 5Z（ZS620KL／Z01R）核心 p61-r5 的公開來源、建置輸入與驗證項目。14-r20 的測試結果可用於比對相同版本的核心。最新版 Nura Console 的建置與安裝另有專用文件。[核心建置](RELEASE.md) · [Nura Console 建置](BUILD-R27.md) · [安裝指南](INSTALL.md)

## 公開來源

- 核心程式碼與設定使用 `z01r-v0.1.0-test2` 標籤，裝置樹為 `qcom/sdm845-asus-zs620kl.dtb`。[核心來源](https://github.com/eyesblue/z01r-linux/tree/z01r-v0.1.0-test2) · [核心設定](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/release/config-asus-z01r.aarch64)
- 建置歷史 14-r20 套件時，請依配方確認每項輸入的版本與雜湊。14-r20 的 systemd 子套件有專用的開機參數。歷史 Nura edge 套件可能已從一般鏡像下架，完整重建需要對應版本的套件來源。[核心 APK 配方](https://github.com/eyesblue/z01r-linux/tree/z01r-v0.1.0-test2/Documentation/z01r/release/kernel-aports) · [裝置套件配方](https://github.com/eyesblue/z01r-linux/tree/z01r-v0.1.0-test2/Documentation/z01r/release/pmaports-overlay)
- 加入 Adreno 630 的 ZAP 韌體時，請依建置指南取得和該裝置相符的原廠檔案。Wi-Fi MAC 和校正資料也需使用該裝置本身的資料。[韌體輸入](BUILD-R27.md#建置與匯出)

## 驗證流程

回歸時對照同一實機組合的角色、USB I/O、電池充電狀態和熱區。p61 的板級與套件改動需連同生效的裝置樹及 udev 設定閱讀。[OTG 與溫控](porting/USB-POWER.zh-TW.md)

1. **核心與模組**。核對 `kernel.release`、核心映像、裝置樹、模組簽章、`vermagic` 與 BTF。p61-r5 的歷史建置包含 1,175 個有 BTF 的模組。[核心驗證摘要](RELEASE.md#驗收證據)
2. **開機映像**。確認 boot header 為 4 KiB page、核心映像附有 Z01R DTB，以及核心與 ramdisk 的載入範圍互不重疊。比對 initramfs 內的模組版本與韌體清單。
3. **儲存與開機槽**。確認 `pmos_boot_uuid` 與 `pmos_root_uuid` 對應實際的 `/boot` 和根檔案系統。內部安裝使用 `userdata` 上的 4 KiB 扇區 GPT，microSD 使用獨立的 GPT 和 UUID。內部 A 槽安裝完成後，核對實體 `boot_a` 的雜湊、A 槽成功旗標及關機後再次開機的結果。[A 槽檢查](INSTALL.md#3-完成-a-槽安裝)
4. **使用者功能**。驗證主控台登入、螢幕鍵盤、USB 網路、USB 串列、Wi-Fi 及錄放音。針對桌面、休眠及其他裝置功能，記錄個別測試的核心與套件版本。[硬體支援](HARDWARE.md)

模組簽章金鑰、編譯工具與建置資訊都可能影響二進位雜湊。公開測試資料列出歷史版本的檔案與雜湊，供比對使用。[驗證資料](evidence/README.md)
