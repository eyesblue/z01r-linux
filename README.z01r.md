# ASUS ZenFone 5Z (ZS620KL / Z01R) · Linux 7.4 and Nura

此分支維護 Snapdragon 845 ASUS ZenFone 5Z 的 Linux 7.4 移植。新版核心是 **p61-r5**，以 **Nura Console systemd 14-r20** 在測試 SD 冷開並在同一裝置的內部 A 槽乾淨安裝與驗證。核心仍是 `7.4.0-rc1-next-20261102` 的 SDM845 開發快照。

- [新版發布說明與建置資料](Documentation/z01r/RELEASE.md)
- [從 !150 首次黑屏到 7.4：問題、成因、修正與證據](Documentation/z01r/PORTING.md)
- [引用補丁、採用狀態與本地修改](Documentation/z01r/PATCHES.md)
- **[給 AI 與新維護者的交接：從零復原，包括 UTM 已刪除的情境](Documentation/z01r/AI-HANDOFF.md)**
- [完整提交索引與實驗／回退順序](Documentation/z01r/canonical-commits.tsv) · [test1 公開歷史對照](Documentation/z01r/test1-commit-map.tsv)
- [Linux 上游 README](README)

保留兩條已知 WCD934x TX11 警告。此發布的實機測試範圍是 Console、顯示、內建喇叭／麥克風、Wi-Fi、USB ECM／ACM 與正常關機。SIM、通話、行動數據與通用桌面安裝沒有納入驗收。手機專屬原廠韌體、使用者設定、備份、映像和私鑰留在維護者的私有復原資料。
