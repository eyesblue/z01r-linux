# ASUS ZenFone 5Z 的 Linux 7.4 核心

這是 ASUS ZenFone 5Z（ZS620KL／Z01R）的實驗性 Linux 7.4 核心原始碼。p61-r5 當時用 Nura Console 14-r20 在 microSD 與內部 A 槽驗收。[目前的預製映像下載與刷機](https://github.com/eyesblue/z01r-linux/blob/main/docs/INSTALL.md)

- [p61-r5 建置及發布紀錄](Documentation/z01r/RELEASE.md)
- [從 !150 首次黑屏到 7.4：問題、成因、修正與證據](Documentation/z01r/PORTING.md)
- [引用補丁、採用狀態與本地修改](Documentation/z01r/PATCHES.md)
- **[p61-r5／14-r20 維護與重建紀錄](Documentation/z01r/AI-HANDOFF.md)**
- [完整提交索引與實驗／回退順序](Documentation/z01r/canonical-commits.tsv) · [test1 公開歷史對照](Documentation/z01r/test1-commit-map.tsv)
- [Linux 上游 README](README)

保留兩條已知 WCD934x TX11 警告。這次 14-r20 的實機測試範圍是 Console、顯示、內建喇叭／麥克風、Wi-Fi、USB ECM／ACM 與正常關機。SIM、通話、行動數據與通用桌面安裝沒有納入驗收。手機專屬原廠韌體、使用者設定、備份、映像和私鑰留在維護者的私有復原資料。
