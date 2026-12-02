# ASUS ZenFone 5Z (ZS620KL / Z01R) · Linux 7.4 and Nura

## 試開前先看

- **Fastboot 臨時開機**。`fastboot boot boot.img` 只對當次有效。正常重開後，手機會依內部 A／B 槽的狀態載入已安裝的系統。若內部留著舊環境，重開後可能看到舊版套件、不同的 Wi-Fi 設定或 `nmtui` 授權。這些差異是 Fastboot 試開的正常結果。
- **預製 Nura Console 安裝映像首次登入**。帳號 `user`，初始密碼 `00000000`。登入後請用 `passwd` 更改密碼。

## Nura Console 安裝與驗收

此分支維護 ZenFone 5Z 的 **p61-r5** 核心（Linux `7.4.0-rc1-next-20261102`）。標準安裝映像 **14-r26** 已建置與校驗。**14-r25** 已在實機通過 A 槽乾淨安裝、Console 與 Xfce 圖形開機。14-r26 的 75／78°C 降頻規則已在實機驗證，整包的實機冷開機待驗。

公開文件統一在此 GitHub 儲存庫發布。[發布首頁](https://github.com/kingofeyesblue/z01r-linux) · [14-r26 標準安裝、變更與驗收](https://github.com/kingofeyesblue/z01r-linux/blob/main/CONSOLE-R26.md)

## 程式碼

- [Z01R 核心原始碼](https://github.com/kingofeyesblue/z01r-linux/tree/z01r/integration) · [發布標籤](https://github.com/kingofeyesblue/z01r-linux/tags)
- [14-r26 裝置套件來源](packages/device-asus-z01r/) · [CPU 降頻規則](packages/device-asus-z01r/90-z01r-cpu-thermal.rules)

## 說明文件

- [硬體支援、限制與待完成功能](docs/HARDWARE.md)
- [14-r26 安裝、開機、Xfce、關機與溫控](CONSOLE-R26.md) · [14-r22 USB 串列與關機紀錄](docs/CONSOLE-R22.md)
- [核心發布與建置](docs/RELEASE.md) · [移植過程](docs/PORTING.md) · [補丁來源](docs/PATCHES.md)
- [維護交接](docs/AI-HANDOFF.md) · [驗收證據索引](docs/evidence/README.md)
