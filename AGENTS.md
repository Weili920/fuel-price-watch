# AGENTS.md

Project notes for coding agents. The full notes (in Traditional Chinese) are in [CLAUDE.md](CLAUDE.md);
the shared rules for every project here are in the parent folder's `CLAUDE.md`, and the rules for
parallel Codex/Claude work in `../.automation/README.md`.

- A C++ Win32 + WebView2 tray app: `build.ps1` -> `out\fuel-price-watch.exe`; `build.ps1 -Test` runs `tests/core_test.cpp`.
- `src/core.h` (no Windows API): prices in hundredths of a dollar, fuels in the order 92, 95, 98,
  diesel; CPC's list and history parsers, `prices.txt`, the Sunday-noon schedule (`DueMonday`,
  `NextCheckAt`, `NeedHistory`) and the notification's words (`Notice`).
- `src/builtin.h` holds the prices from 2022 on; regenerate it with `node tools/update-builtin.mjs`
  before a release, together with `tests/mainlist.xml` (the tests compare them).
- `src/main.cpp`: window, tray, WinHTTP fetch on a thread, notifications, start with Windows. The
  WebView2 exists only while the window is open, so scheduling and notifying stay in C++.
- `src/ui.html` is the whole window; its pure section (`situation`, `steps`, `niceTicks`,
  `monthTicks`, `dueMonday`...) is tested by `node tests/core.test.js`.
- Every word is in `WORDS.en` and `WORDS['zh-TW']` (page) and `kEnglish` / `kChinese` (main.cpp);
  error codes sent to the page need an `e_<code>` word.
- UI language: English and Traditional Chinese, following Windows, switchable.
- Real-exe tests: `--data <folder>` (notifications also logged to notified.txt, links to opened.txt
  instead of the browser, autostart.txt instead of the Run key), `--api <base url>`, remote
  debugging. With notifications on, WM_CLOSE only hides to the tray: quit from the tray or `send('quit')`.
