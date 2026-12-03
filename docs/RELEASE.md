# p61-r5 核心來源發布

本頁記錄 2026-11-28 發布的核心原始碼。要下載可直接刷寫的系統映像，請看[下載與刷機](INSTALL.md)。目標 ZS620KL/Z01R。新標籤 `z01r-v0.1.0-test2` 對應經驗收的 p61-r5 核心程式與建置設定。標籤的 Linux 程式樹依照原有公開 `z01r/integration` 歷史更新。公開變更可從 `z01r-v0.1.0-test1` 起比對。

| 層級 | 精確版本 |
| --- | --- |
| 最初 SDM845 基底 | `5f71fe8ec51e7592c0c90858416eadf855e7c835` |
| 原 !150 原始 head | `697a6cf0ff6ada775f3b15bf86d01de46aa5e6eb` |
| p61-r3 本地來源 / 公開 test1 | `32a562aea251b6baf5dd8935fce26064f221e62b` / `2294bde65d23961aa08950eb7a6563b3576ee378`，tree 同為 `1e923648b94b475791eaf23439747c67972551a6` |
| p61-r4、r5 本地核心來源 | `a2aa00a384b9ffa714c0c851d62efba1bff4129b`，tree `f199a4c8bf05bdd55d6a820e3f98c60e8760dca8` |
| p61-r5 APK | `linux-asus-z01r-7.4_rc1_git20261102_p61-r5` |
| uname -r | `7.4.0-rc1-next-20261102-z01r-codeberg-port2-audit-btf+` |
| 14-r20 裝置配方 patch | `81741c93a42ed9174ccada7798d647d0092f3ac8`，父提交 `0428e0e0e45ea8af655e1dd350d066f38e3e7d99`；[提交補丁](https://github.com/eyesblue/z01r-linux/blob/z01r-v0.1.0-test2/Documentation/z01r/release/console-r20.patch) |

p61-r4 以作者 GLINK v2 1/2 替換較早的 RX 喚醒實作。p61-r5 延用同一核心程式與 DTB，開啟 vmlinux 和 module BTF。發布分支的文件、配方及驗證資料會使 Git tree ID 與純核心快照不同。比較實際程式時排除 `README.z01r.md` 和 `Documentation/z01r/`。

## 建置

準備 ARM64 Linux、LLVM 18（歷史編譯器 18.1.3）、pahole 1.25、make、bc、bison、flex、Perl、Python 3、OpenSSL／libelf 開發檔和 zstd。預留至少 15 GiB，目標 30 GiB。使用獨立輸出目錄。以下從已整合的 Git 程式樹建置，歷史 APK 採用的分段封裝方式另見交接文件。

```sh
git clone --branch z01r-v0.1.0-test2 https://github.com/eyesblue/z01r-linux.git z01r-linux
cd z01r-linux
out="$PWD/../z01r-p61-r5-out"
mkdir -p "$out"
cp Documentation/z01r/release/config-asus-z01r.aarch64 "$out/.config"
export KBUILD_BUILD_VERSION=61-usb-wifi-audit-r5-btf
make O="$out" ARCH=arm64 LLVM=-18 LOCALVERSION=-audit-btf+ olddefconfig
make -j"$(nproc)" O="$out" ARCH=arm64 LLVM=-18 LOCALVERSION=-audit-btf+ Image.gz modules qcom/sdm845-asus-zs620kl.dtb
make O="$out" ARCH=arm64 LLVM=-18 LOCALVERSION=-audit-btf+ INSTALL_MOD_PATH="$out/stage" INSTALL_MOD_STRIP=1 modules_install
cat "$out/include/config/kernel.release"
```

請使用同一套核心與簽章模組產生 initramfs。簽章金鑰、pahole 版本與建置資訊會影響 SHA-256。核對 release、BTF、模組 vermagic、簽章及安裝路徑。不要把新核心與舊版本模組混用。

## 驗收證據

p61 源於已驗證的 Z01R 板級 OTG 與溫控整合。#35、#43、#48 與後續 Nura 的結果依對應版本保留。[分項硬體驗收](porting/USB-POWER.zh-TW.md)

- p61-r5 產出 1,175 個有 BTF 的模組。實機 vmlinux BTF 為 6,522,914 bytes，SHA-256 為 `74544d670cdbaf5f1851f028994768f1d83da987cfefa0dcf73aa48406cf39a0`。systemd 的 `RestrictFileSystems=~tmpfs` 測試允許 ext4，拒絕 tmpfs。
- 冷開 SD 的 14-r20 顯示 tty1 一個 login 提示和完整鍵盤，Plymouth 正常離開，無 failed unit。一般帳號 tty1 可透過 nmtui 重連。內建喇叭的 523／784 Hz 播放均被同步錄到。關閉播放 PCM 後錄得 40 秒、1,920,000 個非固定樣本。關機持久日誌證明電源鍵服務啟動 poweroff 並同步檔案系統。
- VM 升級採獨立掛載的 /boot，scripts 與 hooks 啟用，從 14-r16／p61-r4 共更新三個包，套件總數維持 448。kernel+DTB 在 legacy boot header 的載入範圍與 ramdisk 相距 34,309 bytes。四個 ZAP 輸入與 initramfs 內檔案相符。
- 內部乾淨重裝先以已核對的基準重寫 userdata，再從 SD 升到 14-r20 及配對 boot_a。實機重啟讀回 A 槽、userdata 的兩個 loop 分割區、14-r20／p61-r5、boot_a 前綴雜湊、initramfs/BTF、Plymouth 與服務。boot_b 雜湊及 A/B 成功標記保留。
- 裝置實測範圍及仍待核對的子系統見 [移植紀錄](PORTING.md)。[p61-r5 核心重建與驗證](KERNEL-VERIFICATION.md) 列出公開建置輸入及檢查項目。
