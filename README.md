# fuel-price-watch

A small Windows app that keeps an eye on CPC's pump prices in Taiwan (92, 95 and 98 unleaded and
premium diesel), shows how they've moved, and tells you from the tray when CPC announces next
week's prices. The interface is in English or Traditional Chinese (油價通知), following Windows.

- **One exe, nothing installed.** About 330 KB, using the WebView2 that ships with Windows 11.
  Prices since 2022 are built in, so it shows something offline too.
- **This week and next.** Each fuel's price and its change from the week before; once CPC has
  announced next week's prices (Sunday around noon), what they'll be and by how much they go up or
  down.
- **A price chart.** Every week since 1999 from CPC's own records, over 3 months, 1, 3 or 10
  years or all of it, with the high and the low; point at the chart to read a week's prices.
- **Told on Sunday.** Closing the window keeps it in the tray; from Sunday noon it checks every
  15 minutes until CPC publishes the new prices, then shows a notification such as "From 12/21:
  petrol up NT$0.3, diesel down NT$0.2". Weeks without a change can be left quiet. It can start
  with Windows.

## Use

1. Download `fuel-price-watch.exe` from [Releases](../../releases) and run it.
2. The window shows this week's prices, the chart and the last few weeks. The first time, it
   fetches the whole history from CPC (about 1 MB).
3. Close the window to keep it in the tray; you'll be told when next week's prices are out.
   Right-click the tray icon to quit.

The prices are CPC's list prices at its own stations; other stations may differ.

Windows SmartScreen may warn about an unknown publisher the first time, because the exe isn't
signed. Click "More info", then "Run anyway".

The prices and the settings are kept in `%LOCALAPPDATA%\FuelPriceWatch`. To uninstall, turn off
"Start with Windows" (or quit the app from its tray icon), then delete the exe and that folder.

**Requirements:** Windows 10 or 11 (x64) with the
[Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/).
Windows 11 already has it.

## How it works

The app reads CPC's list-price web service (`vipmbr.cpc.com.tw/CPCSTN/ListPriceWebService.asmx`):
today's list twice a day and every 15 minutes from Sunday noon until the next week's prices are
there, and each fuel's history the first time and after weeks it missed. Nothing else is sent
anywhere. See [docs/PLAN.md](docs/PLAN.md) for the schedule and the details.

## Build

You need Visual Studio 2022 or later, or just the Build Tools, with the
**Desktop development with C++** workload. Then run:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1        # out\fuel-price-watch.exe
powershell -ExecutionPolicy Bypass -File build.ps1 -Test  # tests of src\core.h
node tests/core.test.js                                   # tests of the page's logic
node tools/update-builtin.mjs                             # refresh the built-in prices (src\builtin.h)
```

The script downloads the WebView2 SDK from nuget.org into `third_party\` the first time. The icon
is drawn by `tools\make-icon.ps1`.

## Disclaimer

This is an unofficial tool, not made or endorsed by CPC Corporation, Taiwan. The prices come from
CPC's public web service; what the pump charges is what counts.
