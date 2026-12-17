# fuel-price-watch — plan

A Windows tray app for CPC's (台灣中油) pump prices: this week's and the announced next week's,
the history as a chart, and a notification when CPC announces the new prices. Fetching, the
schedule and notifications are in C++ (`src/main.cpp`, `src/core.h`); the window is a WebView2
page (`src/ui.html`) that exists only while it is open.

## v0.1 (2026-12-17)

### The prices
- Four fuels, in this order everywhere: 92, 95 and 98 unleaded, premium diesel (超級柴油).
  Prices are kept in hundredths of a dollar a litre (31.2 → 3120); 0 means not known (98 before
  mid-1999).
- Source: CPC's list-price web service, `https://vipmbr.cpc.com.tw/CPCSTN/ListPriceWebService.asmx/`:
  - `getCPCMainProdListPrice` (about 10 KB): today's list. `core::ParseList` takes the four fuels
    (`92無鉛汽油`, `95無鉛汽油`, `98無鉛汽油`, `超級柴油`) and dates the row by the latest
    `牌價生效時間` among them; a list missing any of them is unreadable (`parse`).
  - `getCPCMainProdListPrice_Historical?prodid=1..4` (about 280 KB each): every price of one
    fuel since 1999 (`無鉛汽油92`… `超級/高級柴油`). `core::MergeHistories` makes one row for each
    day any fuel changed, the others keeping their last price.
- `prices.txt` keeps every row, oldest first, up to 3000 (about 55 years of weeks): a fetched
  row replaces a kept one of the same day (a 0 doesn't replace a price). The app comes with
  the rows from 2022 on (`src/builtin.h`, written by `tools/update-builtin.mjs`); saved rows win
  over them.
- The histories are fetched when they never were (`historySynced` 0) and when the new list's day
  is more than 8 days after the newest row known (weeks the app missed); all four must come
  back whole to be used.

### When it fetches
- CPC announces the next week's prices on Sunday at about noon (Taiwan time, UTC+8); they take
  effect on Monday at 00:00. A week without a change still gets a new row.
- At start, then as `core::NextCheckAt` says, checked every 30 seconds:
  - nothing due: 12 hours after the last fetch (30 minutes if it failed), but no later than the
    next Sunday noon;
  - the Monday due (`core::DueMonday`) isn't known yet: every 15 minutes for two days after
    Sunday noon, then every 3 hours.
- **Check now** and the tray menu fetch at once, unless a fetch is running.

### Notifications and the tray
- The tray icon's tooltip gives the newest row's date and prices. Left click opens the window;
  right click: Open, Check for new prices, Quit.
- **Tell me when CPC announces next week's prices** (on by default): closing the window hides it
  to the tray and closes the WebView2; the first time, a notification says the app is still
  there. When a fetch brings a day newer than any known, the notification says
  "From 12/21: petrol up NT$0.3, diesel down NT$0.2" (petrol: 92's change) with the four new
  prices and changes against the row before it. None on the very first run (no `prices.txt`).
  Off: closing the window quits.
- **Also when nothing changes** (off by default): notify for weeks whose four prices are the
  same as the week before.
- **Start with Windows (in the tray)**: the Run key `FuelPriceWatch` starts the exe with
  `--tray`; it needs the notification on, and turning that off removes it.
- One copy runs at a time: starting it again shows the running one's window.

### The window
- The banner: next week's prices and their change once announced (after Sunday noon, before
  Monday); otherwise this week's date and when CPC announces next, or that the announcement is
  late.
- Four cards: this week's price, the change from the week before, and next week's price when
  announced. Rising prices are red, falling green.
- The chart: step lines of the chosen fuels over 3 months, 1, 3 or 10 years or all, ending today
  (or the announced Monday); the legend gives each fuel's high and low in the range. Hovering
  shows the prices in effect on that day. The choice is kept (`view`).
- Recent weeks: the last 8 rows with each fuel's change; an announced row is highlighted.
- **CPC prices** opens CPC's price history page in the browser.

### Settings and files
- `%LOCALAPPDATA%\FuelPriceWatch`: `settings.txt` (`lang`, `notify`, `notifySame`, `trayTip`,
  `view`, `historySynced`), `prices.txt`, `window.bin`, `EBWebView\`.
- Language: Same as Windows (the top of the preferred-languages list: Traditional Chinese for
  zh-TW, zh-HK, zh-MO, zh-Hant; English otherwise), English, or 繁體中文.

### For tests
- `--data <folder>` keeps everything there and runs alongside a normal copy; notifications are
  also written to `notified.txt`, links to `opened.txt` instead of the browser, and starting with
  Windows is `autostart.txt` instead of the Run key.
- `--api <url>` (with `--data`): the web service's base address, ending in `/`.
- `--tray` starts hidden in the tray; with notifications off it shows the window anyway.

### Messages between the page and main.cpp
Page → C++ (strings):
- `ready` — C++ answers `boot` and `prices`.
- `lang:<auto|en|zh-TW>`
- `set:view=<3m|1y|3y|10y|all>:<mask>` (fuels: 92 = 1, 95 = 2, 98 = 4, diesel = 8), `set:notifySame=<0|1>`
- `notify:<0|1>`, `autostart:<0|1>` — C++ answers `boot`.
- `check` — fetch now.
- `open` — CPC's price page.
- `quit`

C++ → page (JSON):
- `{t:'boot', ui, version, settings:{lang, notify, notifySame, view}, autostart, test}`
- `{t:'prices', rows:[[day, 92, 95, 98, diesel], ...], fetching, lastStart, lastEnd, ok, error, due, next}`
  — `day`: days since 1970; times in ms since 1970; `error` a code (`timeout`, `dns`, `connect`,
  `tls`, `http:<n>`, `net:<n>`, `parse`, `badurl`) the page words as `e_<code>`; `due` the Monday
  that should be known by now.
- `{t:'toast', key}` — a word key to show as an error (`autostartFail`).
