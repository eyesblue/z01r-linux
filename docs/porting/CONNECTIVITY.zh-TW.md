# 韌體、網路、藍牙與多媒體服務

[English](CONNECTIVITY.md) · [使用者空間套件清單](PACKAGES.zh-TW.md) · [核心 I/O 與通訊](KERNEL-IO.zh-TW.md)

## 韌體與 Wi-Fi

1. **原廠板資料及 GPU 早期韌體**。原韌體包依賴私人 OEM 封存。後來使用 `linux-firmware-ath10k`／`linux-firmware-qcom`、既有 loader 與板級腳本。ASUS JSON 選 SNOC 的機型變體；腳本核對 19,152-byte 原廠 `bdwlan.bin`，在 `/run` 產生 `board-2.bin`，原廠分割區唯讀。另以實機拆解結果確認產出的校正 payload 與原檔一致。套件內 60-byte `firmware-5.bin` 是功能／版本 metadata，只有 `wlanmdsp.mbn` 的 SHA-256 符合已驗證的韌體版本才部署。早期 GPU 在 initramfs probe 時先缺 SQE／GMU，再暴露板級 ZAP 未就緒。mkinitfs 分別加入公開通用韌體和建置時提供的裝置 ZAP，將原廠 `.mdt` 映為目標 `.mbn`，搭配 `.b00`～`.b02`。FD630 離屏繪圖實測讀回 `[64, 128, 191, 255]`。公開配方包含整合檔與 metadata，驗收 boot payload 則含 ZAP，需分別核對。[韌體配方][firmware] · [mkinitfs 清單][gpu-list]
2. **工廠 Wi-Fi MAC 與連線設定**。讓原廠讀址在 NetworkManager 接手前完成。透過裝置階層識別內建網卡，避免 USB WLAN 或其他 `wlan*` 被誤匹配。udev、Wi-Fi wait、NM `preserve` 設定協作，失敗可恢復原有 link 狀態。乾淨映像不帶操作者的網路 profile。[裝置整合][device]
3. **法規域**。r8 實機在關聯前回報 WMI `0x0`，共用 ath 查表使用 US fallback。Beacon 的 AP Country IE 也回報 US。透過標準介面提示所在地國碼能改全域設定，驅動 per-phy 限制仍保留，當次第 12、13 頻道維持 disabled。保留 Nura 簽章 `wireless-regdb` 與 cfg80211 正常法規流程，未發布板級強制國碼。[Linux ath 法規程式][ath-reg] · [Linux 無線文件][iw]
4. **root 可用、一般登入無權限**。14-r11 有 `polkit-noelogind-libs` 卻缺 `polkitd`；補用標準的 OpenRC Polkit/elogind 套件，使 D-Bus 授權服務可用。本機 PAM 登入 `seat0` 後，非 root 掃描及 `nmtui` 連線通過。USB ACM `ttyGS0` 沒有本機 seat；`nmcli --ask` 可提供代理，`nmtui` 互動則依賴工作階段的代理。後續 systemd Console 也實測本機 `nmtui`。14-r48 上經 SSH 以一般帳號執行 `nmtui` 仍會失敗，NetworkManager 日誌顯示 `Not authorized to control networking.`，因為 SSH 沒有座位、nmtui 也沒有 polkit 代理；14-r49 起，裝置套件的 polkit 規則讓 `netdev` 群組從任何登入都能管理 NetworkManager。[已知問題與解法](../INSTALL.md#已知問題與解法)先查套件和 session 權限，再判斷 Wi-Fi 驅動。[NetworkManager 授權][nm-settings] · [nmcli 認證代理][nm-cli]
5. **網路芳鄰用核心 CIFS，不用 gvfs-smb**。核心已有 `CONFIG_CIFS=m` 與 `CONFIG_NLS_UTF8=m`，掛載時自動載入，裝上 Alpine 官方 `cifs-utils` 即可掛載。2026-12-12 在 5 GHz Wi-Fi（650 Mbit/s）下從同一台 NAS 讀大檔：gvfs-smb（`smb://`）約 19～21 MB/s，核心 CIFS 約 38 MB/s，已接近該連線上限；gvfs-smb 大檔讀取偏慢是上游未解決的問題。另曾懷疑 `iocharset=utf8` 找不到 `nls_utf8`，那是紅米 8 的情況，ZenFone 5Z 實測會自動載入、中文檔名正常。[掛載步驟](../INSTALL.md#掛載網路芳鄰cifs) · [GNOME gvfs issue 292](https://gitlab.gnome.org/GNOME/gvfs/-/issues/292)

## USB 網路與 SSH

ECM／ACM 是 Device／Sink 路徑。7.4 #48 已在已安裝 A 槽實測 Host／Source 轉回 Device／Sink，確認 USB SSH 及充電恢復。[OTG 與 Hub 實測](USB-POWER.zh-TW.md#usb-otg-實機驗收)

早期 initramfs 缺 `usb_f_ecm`，無法建立 ECM 時退到 RNDIS，macOS 沒出現預期介面。裝置 initramfs 加入 ECM，並在成品核對 `u_ether`。另一次手機已正常枚舉，Mac 卻因鎖定而忽略新介面，解鎖後原映像即可用。USB 枚舉、電腦上建立介面、IP、SSH 是不同階段。

手機位址為 `172.16.42.1`。歷史設定同時出現 /16 和 /24，統一裝置配置後不再重複。執行期以 configfs 提供網路與 ACM：裝置 14-r69 起用 NCM，之前用 ECM（仍可用 `z01r_usb_network=ecm` 改回，見[硬體文件](../HARDWARE.md#14-r69-起-usb-網路預設用-ncm)）。透過實際 gadget driver 比對，以免政策套到一般網卡。systemd 的 DHCP instance 用 `PartOf` 隨 gadget 重啟，OpenRC 使用對應 DHCP 與 USB hooks。systemd gadget 在本機從裝置身分推導穩定的 USB MAC，並原子建立持久檔，避免第一次產生中斷留下不完整檔案。正常重開、重插與部分休眠情境重新驗證連線。

同一套系統正常重開會保留 SSH 主機金鑰，乾淨安裝則可生成新的身分。公開 14-r27 成品核對未預放主機私鑰，首開透過原 OpenSSH 服務產生。從手機讀回指紋後再用電腦接受。Wi-Fi profile、硬體 MAC、主機金鑰與使用者密碼分別管理。[裝置 USB 配方][device] · [SSH 登入步驟](../INSTALL.md#usb-網路登入)

## 藍牙身分、輸入與 A2DP

- **控制器身分反轉**。早期 DTS 使用寫死的裝置位址且使用顯示順序，binding 要求低位元組在先。反序值形成兩個 BlueZ 控制器身分和不同配對目錄。移除固定值；控制器尚未配置時由板級 helper 讀本機工廠資料。14-r27 的 BlueZ drop-in 將準備程序放在 startup 路徑。 [14-r27 藍牙修改][bt] · [核心 Bluetooth binding][bt-dt]
- **連線恢復但沒有游標**。分別確認 pair、bond、trust、持續連線、GATT、evdev、應用程式 fd。控制器正常重連時，BuffyBoard 仍可能沒有接到新裝置，後由輸入監聽修正。滑鼠驗證使用普通電源重開，與重新配對分開。 [主控台與 BuffyBoard](BOOT-SERVICES.zh-TW.md#tty1-與-buffyboard)
- **耳機已連、無人登入時未能出聲**。早期 A2DP 測試需暫時初始化位址及補 `pipewire-spa-bluez`。14-r27 systemd 套件加入既有 SPA plugin、讓 BlueZ 啟動時準備工廠位址，並在 Console 路徑調整 WirePlumber seat monitoring。具時限的 systemd timer 只在一個已信任、已 bonding 且有 A2DP sink 的情況嘗試連線；既有連線或多候選保留給使用者。14-r27 標準映像用 QCY AilyPods 聽測，無登入重開與短 s2idle 恢復後均能聽到播放。首用需配對，耳麥收音、PAN 資料面與其他周邊是另外的測試。 [14-r27 實作][bt] · [硬體測試範圍](../HARDWARE.md)

## 音訊、SSC 與數據機服務

- **ALSA 與 PipeWire 路由**。ASUS profile 提供 `HiFi.conf` 和卡名連結，既有 WCD934x 部分由通用 UCM 提供。初期 Console 有 ALSA 裝置，但未選入 systemd user preset 預期的 Pulse 相容伺服器，明確加入 `pipewire-pulse`。VM 虛擬 ALSA 驗證交易和協定，實機喇叭／麥克風用 ASUS 路由另行驗證。 [板級 profile][profile] · [PipeWire 相容協定][pulse]
- **SSC 感測**。韌體、工廠設定權限、首筆可信樣本各有前置條件。準備服務沿用發行版 SDSP unit 的 `fastrpc` 身分，沿有界探測等樣本後才啟用 IIO 消費端。OpenRC 的 BusyBox `timeout` 曾有樣本卻輸出 `Terminated`；將 stderr 重導移到包住命令替換的區塊，保留逾時、重試及失敗診斷。光學 raw 讀值與照度校準分開。 [感測套件][sensors] · [SSC 身分修正][ssc]
- **systemd 與共用數據機元件**。當時 NetworkManager generator 使用 `/bin/bash` 卻沒拉入 Bash，Z01R systemd 子包補直接相依，網路策略仍用 NetworkManager。不重做 Qualcomm 共用服務，保留 rmtfs/tqftpserv，板級啟動由 `z01r-modem` 協調。remoteproc、QRTR 枚舉和 WLAN 恢復不能代替 SIM、通話、IMS、GNSS、行動數據驗證。 [systemd 相依][deps] · [共用套件比較](PACKAGES.zh-TW.md#曾比對的-nuraqualcomm-共用套件)
[firmware]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/firmware-asus-z01r
[gpu-list]: https://github.com/eyesblue/z01r-linux/blob/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/firmware-asus-z01r/30-asus-z01r-gpu.files
[device]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r
[ath-reg]: https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/drivers/net/wireless/ath/regd.c
[iw]: https://wireless.docs.kernel.org/en/latest/en/users/documentation/iw.html
[nm-settings]: https://networkmanager.dev/docs/api/latest/NetworkManager.conf.html
[nm-cli]: https://networkmanager.dev/docs/api/latest/nmcli.html
[bt]: https://github.com/eyesblue/z01r-linux/commit/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b
[bt-dt]: https://github.com/torvalds/linux/blob/master/Documentation/devicetree/bindings/net/bluetooth/bluetooth-controller.yaml
[profile]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-board-profile
[pulse]: https://docs.pipewire.org/page_man_pipewire-pulse_1.html
[sensors]: https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b/device/testing/device-asus-z01r-sensors
[ssc]: https://github.com/eyesblue/z01r-linux/commit/e57c72604d3a
[deps]: https://github.com/eyesblue/z01r-linux/commit/2328d1e0d153
