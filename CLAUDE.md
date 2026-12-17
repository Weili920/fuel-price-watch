# 油價通知（fuel-price-watch）

中油 92／95／98 無鉛汽油和超級柴油的牌價：本週和已公布的下週油價、1999 年起的走勢圖，中油週日公布下週油價時從系統匣通知。功能與規則見 [docs/PLAN.md](docs/PLAN.md)。共用規則在上層的 `CLAUDE.md`，並行開發規則在 `../.automation/README.md`；這裡只寫本專案的結構和例外。

## 結構
- `src/core.h`：純邏輯，`tests/core_test.cpp` 測
  - 價格一律用「百分之一元」整數（31.2 → 3120），0 = 未知；油品順序 92、95、98、柴油
  - `ParseList`（今日牌價）、`ParseHistory` + `MergeHistories`（四份歷史合成一列一天，缺的沿用上一筆）、`prices.txt`（`LoadRows`／`SaveRows`／`MergeRows`）
  - 排程：`DueMonday`（週日 12:00 台灣時間後就該有下週一的牌價）、`NextCheckAt`、`NeedHistory`（從沒抓過或新牌價和已知最新差超過 8 天才抓歷史）
  - 通知文字 `Notice`（`NoticeWords` 在 main.cpp 的 `Words` 裡）
- `src/builtin.h`：內建 2022 年起的牌價，`node tools/update-builtin.mjs` 產生（不帶參數會向中油抓；給資料夾就讀裡面的 `hist1.xml`～`hist4.xml`）。發新版前更新，`core_test` 會檢查它的最後一列等於 `tests/mainlist.xml`，兩者要一起更新
- `src/main.cpp`：從 invoice-lottery 改來（視窗、系統匣、WinHTTP 背景抓取、通知、開機啟動）；`FetchAll` 在背景執行緒先抓今日牌價，需要時再抓四份歷史
- `src/ui.html`：純函式區 `// ---------- core (pure: no DOM) ----------` 到 `// ---------- page ----------`，`tests/core.test.js` 測（別改這兩行）。走勢圖是 SVG（`renderChart`），刻度 `niceTicks`／`monthTicks`
  - 頁面的 `dayOf`、`priceText`、`deltaText`、`dueMonday` 要和 core.h 的一致，測試有對照
- 資料在 `%LOCALAPPDATA%\FuelPriceWatch`：`settings.txt`、`prices.txt`、`window.bin`、`EBWebView\`

## 牌價來源
- 中油 ListPriceWebService：`getCPCMainProdListPrice`（約 10 KB，含燃料油等，只取四種）、`getCPCMainProdListPrice_Historical?prodid=1..4`（92、95、98、柴油，各約 280 KB）。用 GET 就行
- 中油官網首頁的今日油價來自 `https://www-siteapi.cpc.com.tw/1/CommonOilPriceAPI?handler=TodayOilPriceString`（JSON，有「本週汽油價格不調整」的 HTML），日期沒有年份，沒用
- 不調整的週也會有新的一列（生效日每週一）
- 還沒實際確認：週日公布後，`getCPCMainProdListPrice` 是週日就換成下週一生效的牌價，還是週一 00:00 才換。程式兩種都能處理（週日 12:00 起每 15 分鐘查，到週二中午），只差通知早晚

## 建置與驗證
- 建置 → `out\fuel-price-watch.exe`（約 330 KB）；視窗類別 `Weili920.FuelPriceWatch`
- 測試：`build.ps1 -Test`、`node tests/core.test.js`；整套 `tools/verify.ps1 -Name fuel-price-watch`
- 開著通知時 `WM_CLOSE` 只縮到系統匣：用系統匣的「結束」、遠端除錯 `send('quit')` 或結束行程
- 實際 exe 測試：`--data <暫存資料夾>`（`notified.txt`、`opened.txt`、`autostart.txt`）、`--api http://127.0.0.1:<port>/api/`（本機假的 Web Service：改 `tests/mainlist.xml` 的生效日和價格造新的一週）、遠端除錯。頁面狀態在 `P`（牌價、抓取狀態）、`B`（設定）、`V`（圖表選擇）
- headless 截圖：先注入假的 `window.chrome.webview`，再 `receive({t:'boot'…})`、`receive({t:'prices', rows:[…]})`；圖表的滑鼠提示用 `mousemove` 事件

## 慣例
- 介面語言：英文和繁體中文（預設跟隨 Windows 慣用語言清單第一個，可切換）。頁面的字放 `WORDS`（兩種語言鍵要一致），main.cpp 的放 `Words`
- 漲用紅色（`--up`）、跌用綠色（`--down`）
- 介面和 README 要保留「中油直營站牌價，實際以加油站公告為準」
