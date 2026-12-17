// Tests of src/core.h. Run from the repo root: powershell -ExecutionPolicy Bypass -File build.ps1 -Test
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>

#include "builtin.h"
#include "core.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(...)                                                      \
  do {                                                                  \
    if (__VA_ARGS__) {                                                  \
      g_pass++;                                                         \
    } else {                                                            \
      g_fail++;                                                         \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
    }                                                                   \
  } while (0)

using namespace core;

static std::string J(std::string_view s) {
  std::string o;
  Json(o, s);
  return o;
}

static std::string ReadFile(const char* path) {
  std::string s;
  if (FILE* f = std::fopen(path, "rb")) {
    char buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) s.append(buf, n);
    std::fclose(f);
  }
  return s;
}

static long long Day(int y, int m, int d) { return DaysFromCivil(y, m, d); }
// ms since 1970 of a Taiwan time.
static long long Tw(int y, int mo, int d, int h = 0, int mi = 0) { return Day(y, mo, d) * kDay + h * kHour + mi * kMinute - kTaiwan; }
static Row R(long long day, int a, int b, int c, int d) { return Row{day, {a, b, c, d}}; }

int main() {
  // helpers
  CHECK(J("a\"b\\c\n\x01") == "\"a\\\"b\\\\c\\n\\u0001\"");
  CHECK(Trim("  x \r\n") == "x" && Lines("a\nb").size() == 2 && Split("a,,b", ',').size() == 3);
  CHECK(ParseNum("0", 0, 60) == 0 && ParseNum("09", 0, 60) == 9 && ParseNum("61", 0, 60) == -1 && ParseNum("", 0, 9) == -1 &&
        ParseNum("1234567890", 0, 9999999999LL) == -1);
  CHECK(Fill("{1} and {2}, {1}", {"a", "b"}) == "a and b, a" && Fill("{1}", {"{1}{1}"}) == "{1}{1}");

  // dates
  CHECK(DaysFromCivil(1970, 1, 1) == 0 && DaysFromCivil(2000, 3, 1) == 11017 && DaysFromCivil(2026, 12, 14) == 20801);  // as the page's dayOf
  CHECK(Weekday(0) == 4 && Weekday(Day(2026, 12, 14)) == 1 && Weekday(Day(2026, 12, 20)) == 0 && Weekday(-1) == 3 && Weekday(-8) == 3);
  CHECK(ParseDay("2026-12-14") == Day(2026, 12, 14) && ParseDay("2026-12-14T00:00:00+08:00") == Day(2026, 12, 14));
  CHECK(ParseDay("2026-02-30") == -1 && ParseDay("2026/12/14") == -1 && ParseDay("26-12-14") == -1 && ParseDay("") == -1 &&
        ParseDay("2026-13-01") == -1);
  CHECK(DayText(Day(2026, 1, 5)) == "2026-01-05" && ParseDay(DayText(Day(2028, 2, 29))) == Day(2028, 2, 29));

  // prices
  CHECK(ParsePrice("31.2000") == 3120 && ParsePrice("15") == 1500 && ParsePrice("29.95") == 2995 && ParsePrice(" 32.7 ") == 3270);
  CHECK(ParsePrice("29.955") == -1 && ParsePrice("abc") == -1 && ParsePrice("0.5") == -1 && ParsePrice("31.") == -1 &&
        ParsePrice("") == -1 && ParsePrice("1001") == -1 && ParsePrice("-3") == -1 && ParsePrice("29900.0000") == -1);
  CHECK(PriceText(3120) == "31.2" && PriceText(3100) == "31.0" && PriceText(3125) == "31.25" && PriceText(1505) == "15.05");
  CHECK(DeltaText(30) == "+0.3" && DeltaText(-20) == "\xE2\x88\x92" "0.2" && DeltaText(0) == "0" && DeltaText(5) == "+0.05" &&
        DeltaText(-150) == "\xE2\x88\x92" "1.5");
  CHECK(FuelOf("92無鉛汽油") == 0 && FuelOf("無鉛汽油95") == 1 && FuelOf(" 98無鉛汽油 ") == 2 && FuelOf("超級柴油") == 3 &&
        FuelOf("超級/高級柴油") == 3 && FuelOf("酒精汽油") == -1 && FuelOf("海運輕柴油") == -1);

  // CPC's list
  const std::string list = ReadFile("tests/mainlist.xml");
  CHECK(!list.empty());
  const Row now = ParseList(list);
  CHECK(now == R(Day(2026, 12, 14), 3120, 3270, 3470, 2990));
  {
    std::string noDiesel = list;
    const size_t at = noDiesel.find("超級柴油");
    noDiesel.replace(at, std::string("超級柴油").size(), "某種柴油");
    CHECK(ParseList(noDiesel).day == 0);
    CHECK(ParseList("").day == 0 && ParseList("<html>busy</html>").day == 0);
    std::string later = list;  // a fuel with a later date: the row takes the latest
    const size_t d = later.find("2026-12-14T00:00:00", later.find("超級柴油"));
    later.replace(d, 10, "2026-12-15");
    CHECK(ParseList(later).day == Day(2026, 12, 15));
  }

  // a history
  {
    int fuel = -1;
    const auto h = ParseHistory(ReadFile("tests/history-diesel.xml"), &fuel);
    CHECK(fuel == 3 && h.size() == 12 && h.back().day == Day(2026, 12, 14) && h.back().c == 2990 && h.front().day == Day(2026, 9, 28));
    const auto u = ParseHistory(
        "<tbTable><牌價生效時間>2026-01-12T00:00:00+08:00</牌價生效時間><產品名>無鉛汽油92</產品名><參考牌價>28.1</參考牌價></tbTable>"
        "<tbTable><牌價生效時間>2026-01-05T00:00:00+08:00</牌價生效時間><產品名>無鉛汽油92</產品名><參考牌價>28</參考牌價></tbTable>"
        "<tbTable><牌價生效時間>2026-01-05T00:00:00+08:00</牌價生效時間><產品名>無鉛汽油92</產品名><參考牌價>99</參考牌價></tbTable>"
        "<tbTable><牌價生效時間>bad</牌價生效時間><產品名>無鉛汽油92</產品名><參考牌價>28</參考牌價></tbTable>",
        &fuel);
    CHECK(fuel == 0 && u.size() == 2 && u[0].day == Day(2026, 1, 5) && u[0].c == 2800 && u[1].c == 2810);
  }
  {
    std::array<std::vector<Point>, kFuels> h;
    h[0] = {{10, 2800}, {17, 2810}, {24, 2820}};
    h[1] = {{10, 2950}, {24, 2970}};
    h[2] = {{17, 3100}};
    h[3] = {{3, 2600}, {24, 2610}};
    const auto m = MergeHistories(h);
    CHECK(m.size() == 4);
    CHECK(m.size() == 4 && m[0] == R(3, 0, 0, 0, 2600) && m[1] == R(10, 2800, 2950, 0, 2600) && m[2] == R(17, 2810, 2950, 3100, 2600) &&
          m[3] == R(24, 2820, 2970, 3100, 2610));
  }

  // prices.txt
  {
    const std::vector<Row> v = {R(Day(2026, 12, 7), 3120, 3270, 3470, 2990), R(Day(2026, 12, 14), 3150, 3300, 3500, 2970)};
    CHECK(SaveRows(v) == "2026-12-07 3120 3270 3470 2990\n2026-12-14 3150 3300 3500 2970\n");
    CHECK(LoadRows(SaveRows(v)) == v);
    const auto w = LoadRows("2026-12-14 1 2 3 4\r\nbad\n2026-12-07 5 6 7 8\n2026-12-14 9 9 9 9\n2026-12-21 1 2 3\n2026-2-1 1 2 3 4\n");
    CHECK(w.size() == 2 && w[0].day == Day(2026, 12, 7) && w[1] == R(Day(2026, 12, 14), 1, 2, 3, 4));
    const auto m = MergeRows(v, {R(Day(2026, 12, 21), 3200, 3350, 3550, 3000), R(Day(2026, 12, 7), 3121, 0, 0, 2991)});
    CHECK(m.size() == 3 && m[0] == R(Day(2026, 12, 7), 3121, 3270, 3470, 2991) && m[2].day == Day(2026, 12, 21));
    CHECK(LatestDay(m) == Day(2026, 12, 21) && LatestDay({}) == 0);
    CHECK(RowsJson({}) == "[]" && RowsJson({R(5, 1, 2, 3, 4)}) == "[[5,1,2,3,4]]");
    std::vector<Row> many;
    for (int i = 0; i < (int)kMaxRows + 10; i++) many.push_back(R(1000 + i * 7, 3000, 3100, 3200, 2900));
    const auto capped = MergeRows({}, many);
    CHECK(capped.size() == kMaxRows && capped.back().day == many.back().day);
  }

  // the built-in prices: sorted, recent, and ending with the list in tests/mainlist.xml
  {
    const auto b = LoadRows(kBuiltinRows);
    CHECK(b.size() > 250 && b.front().day == Day(2022, 1, 3));
    CHECK(SaveRows(b) == kBuiltinRows);
    CHECK(!b.empty() && b.back() == now);
    bool full = true;
    for (const Row& r : b)
      for (int c : r.c) full = full && c >= 1000 && c <= 6000;
    CHECK(full);
  }

  // when CPC announces
  CHECK(AnnounceMs(Day(2026, 12, 21)) == Tw(2026, 12, 20, 12, 0));
  CHECK(DueMonday(Tw(2026, 12, 17, 9, 0)) == Day(2026, 12, 14));
  CHECK(DueMonday(Tw(2026, 12, 20, 11, 59)) == Day(2026, 12, 14));
  CHECK(DueMonday(Tw(2026, 12, 20, 12, 0)) == Day(2026, 12, 21));
  CHECK(DueMonday(Tw(2026, 12, 21, 0, 0)) == Day(2026, 12, 21));
  CHECK(DueMonday(Tw(2026, 12, 26, 23, 0)) == Day(2026, 12, 21));
  CHECK(DueMonday(Tw(2026, 12, 14, 0, 30)) == Day(2026, 12, 14));
  {
    bool ok = true;
    for (long long t = Tw(2026, 1, 1); t < Tw(2036, 1, 1) && ok; t += 5 * kHour + 7 * kMinute) {
      const long long m = DueMonday(t);
      ok = Weekday(m) == 1 && AnnounceMs(m) <= t && AnnounceMs(m + 7) > t;
    }
    CHECK(ok);
  }
  {
    const long long now0 = Tw(2026, 12, 17, 9, 0), last = now0 - kHour, known = Day(2026, 12, 14);
    CHECK(NextCheckAt(now0, 0, true, known) == now0);
    CHECK(NextCheckAt(now0, last, true, known) == last + 12 * kHour);
    CHECK(NextCheckAt(now0, last, false, known) == last + 30 * kMinute);
    const long long sat = Tw(2026, 12, 20, 6, 0);  // 12 hours from the last check would pass Sunday noon
    CHECK(NextCheckAt(sat, sat - kHour, true, known) == Tw(2026, 12, 20, 12, 0));
    const long long sun = Tw(2026, 12, 20, 12, 20);
    CHECK(NextCheckAt(sun, sun - 5 * kMinute, true, known) == sun + 10 * kMinute);
    CHECK(NextCheckAt(sun, sun - 5 * kMinute, true, Day(2026, 12, 21)) == sun - 5 * kMinute + 12 * kHour);
    const long long mon = Tw(2026, 12, 21, 13, 0);  // a day on: still every 15 minutes
    CHECK(NextCheckAt(mon, mon - kHour, true, known) == mon - 45 * kMinute);
    const long long wed = Tw(2026, 12, 22, 13, 0);  // still nothing two days on
    CHECK(NextCheckAt(wed, wed - kHour, true, known) == wed + 2 * kHour);
  }
  CHECK(NeedHistory(0, Day(2026, 12, 14), Day(2026, 12, 21)));
  CHECK(!NeedHistory(1, Day(2026, 12, 14), Day(2026, 12, 21)));
  CHECK(NeedHistory(1, Day(2026, 11, 30), Day(2026, 12, 21)));
  CHECK(!NeedHistory(1, Day(2026, 12, 14), 0));

  // the notification
  {
    const NoticeWords zh{"{1} 起汽油{2}、柴油{3}", "92 {1}・95 {2}・98 {3}・柴油 {4}", "漲 {1} 元", "降 {1} 元", "不調整", "{1}/{2}", "{1}（{2}）"};
    const NoticeWords en{"From {1}: petrol {2}, diesel {3}", "92 {1} · 95 {2} · 98 {3} · diesel {4}", "up NT${1}", "down NT${1}",
                         "unchanged", "{1}/{2}", "{1} ({2})"};
    const Row a = R(Day(2026, 12, 14), 3120, 3270, 3470, 2990), b = R(Day(2026, 12, 21), 3150, 3300, 3500, 2970);
    const auto n = Notice(a, b, zh);
    CHECK(n.first == "12/21 起汽油漲 0.3 元、柴油降 0.2 元");
    CHECK(n.second == "92 31.5（+0.3）・95 33.0（+0.3）・98 35.0（+0.3）・柴油 29.7（\xE2\x88\x92" "0.2）");
    const auto s = Notice(a, R(Day(2026, 12, 21), 3120, 3270, 3470, 2990), en);
    CHECK(s.first == "From 12/21: petrol unchanged, diesel unchanged" && s.second == "92 31.2 (0) · 95 32.7 (0) · 98 34.7 (0) · diesel 29.9 (0)");
    CHECK(Notice(R(1, 0, 3270, 3470, 2990), b, zh).first.empty());
    CHECK(Unchanged(a, R(99, 3120, 3270, 3470, 2990)) && !Unchanged(a, b));
  }

  // settings.txt
  CHECK(IsView("1y:15") && IsView("all:1") && IsView("3m:8") && !IsView("2y:15") && !IsView("1y:0") && !IsView("1y:16") && !IsView("1y"));
  {
    Settings s;
    CHECK(s.lang == "auto" && s.notify && !s.notifySame && !s.trayTip && s.view == "1y:15" && s.historySynced == 0);
    CHECK(SetValue(s, "lang", "zh-TW") && s.lang == "zh-TW" && SetValue(s, "lang", "fr") && s.lang == "auto");
    CHECK(SetValue(s, "notify", "0") && !s.notify && !SetValue(s, "notify", "yes"));
    CHECK(SetValue(s, "notifySame", "1") && s.notifySame && SetValue(s, " trayTip ", " 1 ") && s.trayTip);
    CHECK(SetValue(s, "view", "3y:9") && s.view == "3y:9" && !SetValue(s, "view", "x") && s.view == "3y:9");
    CHECK(SetValue(s, "historySynced", "1797465600000") && s.historySynced == 1797465600000LL && !SetValue(s, "historySynced", "-1") &&
          !SetValue(s, "historySynced", "1234567890123456"));
    CHECK(!SetValue(s, "other", "1"));
    const Settings t = LoadSettings(SaveSettings(s));
    CHECK(t.lang == s.lang && t.notify == s.notify && t.notifySame == s.notifySame && t.trayTip == s.trayTip && t.view == s.view &&
          t.historySynced == s.historySynced);
    CHECK(SaveSettings(s) == "lang=auto\nnotify=0\nnotifySame=1\ntrayTip=1\nview=3y:9\nhistorySynced=1797465600000\n");
    CHECK(SettingsJson(s) == "{\"lang\":\"auto\",\"notify\":false,\"notifySame\":true,\"view\":\"3y:9\"}");
  }

  std::printf("%d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
