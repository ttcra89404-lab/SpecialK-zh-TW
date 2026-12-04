# Special K 繁體中文化（SK_26_10_10）

將 [Special K](https://github.com/SpecialKO/SpecialK) 的 overlay 控制面板（Ctrl+Shift+Backspace）翻譯為繁體中文。

- 對應上游版本：tag **`SK_26_10_10`**（其他版本的原始碼不同，請勿直接覆蓋）
- 內容：27 個修改後的原始碼檔案（含 4 個新增檔），以及同內容的 `.patch`
- 本專案只提供原始碼，需自行編譯

## 翻譯範圍

- 控制面板各區塊：幀率限制、Frame Pacing、D3D11/D3D12、平台（Steam / Epic / GOG）、OSD、通知、視窗、音訊、外掛、相容性、游標邊界、輸入裝置
- 快捷鍵名稱、成就彈出通知與成就清單、通知系統、啟動橫幅
- 成就解鎖時間改為 `YYYY/MM/DD HH:MM:SS`
- 字型改為微軟正黑體（`msjh.ttc`），只載入譯文實際用到的字（字集表 `include/SpecialK/zh_tw_glyphs.h`）

刻意保留英文的部分：主控台指令、INI 設定名稱、檔名/路徑、靜音按鈕（直排按鈕逐位元組繪製，中文會亂碼）等。

## 套用方式（擇一）

**A. 覆蓋檔案**

1. 下載上游原始碼 tag `SK_26_10_10`
2. 將本專案的 `include/`、`src/`、`tools/` 複製到原始碼根目錄並覆蓋

**B. 套用 patch**

```
git clone https://github.com/SpecialKO/SpecialK.git
cd SpecialK
git checkout SK_26_10_10
git apply SpecialK-zh-TW-SK_26_10_10.patch
```

## 編譯

需求：Visual Studio 2022（「使用 C++ 的桌面開發」工作負載，並勾選 **ATL** 元件），toolset v143。

在「x64 Native Tools Command Prompt for VS 2022」執行：

```
cd /d <原始碼路徑>
set CL=/source-charset:.1252
msbuild SpecialK.sln -p:Configuration=Release -p:Platform=x64 -m
```

- 輸出：`%USERPROFILE%\Documents\My Mods\SpecialK\SpecialK64.dll`
- 本機注入：改名為 `dxgi.dll`（或遊戲使用的其他 API 對應名稱）放到遊戲執行檔目錄
- 出現 C2855（預先編譯標頭不一致）時，改用 `-t:Rebuild`
- `set CL=/source-charset:.1252` 是在系統字碼頁 950（繁中 Windows）環境下實測需要的設定；含中文的檔案都有 UTF-8 BOM，仍會以 UTF-8 正確讀取

## 修改翻譯後

若修改或新增中文字，需重新產生字集表，否則新字會顯示為「?」：

```
python tools/zh_tw/gen_glyphs.py
```

所有含中文的檔案必須保持 **UTF-8 with BOM**。

## 已知事項

- 啟動橫幅的版本資訊來自 `<遊戲目錄>\Version\repository.ini`；檔案不存在時顯示「尚未取得版本資訊」
- 僅在 Forza Horizon 6（D3D12、本機注入）實際測試過

## 授權

Special K 以 GPL-3.0 授權，本翻譯修改沿用相同授權（見 `LICENSE`）。原作者：Kaldaien 與 Special K 貢獻者。
