// Fuel Price Watch's logic that needs no Windows: reading CPC's list prices, prices.txt, when CPC
// announces the next week's prices and when to check, the notification's words, settings.txt and
// the JSON the page gets. tests/core_test.cpp checks it; keep anything testable here.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace core {

inline bool IsWs(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }

inline std::string_view Trim(std::string_view s) {
  while (!s.empty() && IsWs(s.front())) s.remove_prefix(1);
  while (!s.empty() && IsWs(s.back())) s.remove_suffix(1);
  return s;
}

inline std::vector<std::string_view> Lines(std::string_view s) {
  std::vector<std::string_view> v;
  while (!s.empty()) {
    const size_t nl = s.find('\n');
    v.push_back(s.substr(0, nl));
    if (nl == std::string_view::npos) break;
    s.remove_prefix(nl + 1);
  }
  return v;
}

inline std::vector<std::string_view> Split(std::string_view s, char sep) {
  std::vector<std::string_view> v;
  for (;;) {
    const size_t at = s.find(sep);
    v.push_back(s.substr(0, at));
    if (at == std::string_view::npos) return v;
    s.remove_prefix(at + 1);
  }
}

// Appends `s` as a JSON string. Bytes that aren't UTF-8 pass as they are; control characters
// are escaped.
inline void Json(std::string& o, std::string_view s) {
  static const char hex[] = "0123456789abcdef";
  o += '"';
  for (const char ch : s) {
    const unsigned char c = (unsigned char)ch;
    if (c == '"' || c == '\\') {
      o += '\\';
      o += ch;
    } else if (c == '\n') {
      o += "\\n";
    } else if (c == '\r') {
      o += "\\r";
    } else if (c == '\t') {
      o += "\\t";
    } else if (c < 0x20) {
      o += "\\u00";
      o += hex[c >> 4];
      o += hex[c & 15];
    } else {
      o += ch;
    }
  }
  o += '"';
}

// A whole number from `lo` to `hi` written in plain digits (no sign, at most 9 digits), or -1.
inline long long ParseNum(std::string_view v, long long lo, long long hi) {
  if (v.empty() || v.size() > 9) return -1;
  long long n = 0;
  for (const char c : v) {
    if (!IsDigit(c)) return -1;
    n = n * 10 + (c - '0');
  }
  return n >= lo && n <= hi ? n : -1;
}

// `pattern` with {1}, {2}... replaced by `args`.
inline std::string Fill(std::string_view pattern, std::initializer_list<std::string> args) {
  std::string s(pattern);
  int i = 0;
  for (const auto& a : args) {
    const std::string key = "{" + std::to_string(++i) + "}";
    for (size_t at = 0; (at = s.find(key, at)) != std::string::npos; at += a.size()) s.replace(at, key.size(), a);
  }
  return s;
}

// ---------- dates ----------
// Days since 1970-01-01 of a Gregorian date, and back (Howard Hinnant's civil-date algorithms).
inline long long DaysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (unsigned)(m + (m > 2 ? -3 : 9)) + 2) / 5 + (unsigned)d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long long)doe - 719468;
}
struct Date {
  int y, m, d;
};
inline Date CivilFromDays(long long z) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long long y = (long long)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  return {(int)(y + (m <= 2)), (int)m, (int)d};
}
inline int Weekday(long long day) { return (int)(((day % 7) + 11) % 7); }  // 0 Sunday ... 6 Saturday; day 0 was a Thursday

// "2026-12-14" (or "2026-12-14T00:00:00+08:00": the date part) as days since 1970, or -1.
inline long long ParseDay(std::string_view s) {
  if (s.size() < 10 || s[4] != '-' || s[7] != '-') return -1;
  const long long y = ParseNum(s.substr(0, 4), 1990, 2200), m = ParseNum(s.substr(5, 2), 1, 12), d = ParseNum(s.substr(8, 2), 1, 31);
  if (y < 0 || m < 0 || d < 0) return -1;
  const long long day = DaysFromCivil((int)y, (int)m, (int)d);
  const Date back = CivilFromDays(day);
  return back.m == m && back.d == d ? day : -1;  // not 2026-02-30
}
inline std::string DayText(long long day) {
  const Date d = CivilFromDays(day);
  auto two = [](int n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); };
  return std::to_string(d.y) + '-' + two(d.m) + '-' + two(d.d);
}

constexpr long long kMinute = 60000, kHour = 60 * kMinute, kDay = 24 * kHour;
constexpr long long kTaiwan = 8 * kHour;  // Taiwan time is UTC+8 all year

// ---------- prices ----------
// The four fuels, in this order everywhere (prices.txt, the page): 92, 95, 98 unleaded and
// premium diesel. Prices are in hundredths of a NT dollar a litre (31.2 → 3120); 0: not known.
constexpr int kFuels = 4;
struct Row {
  long long day = 0;  // the day the prices take effect (from 00:00 Taiwan time)
  std::array<int, kFuels> c{};
  bool operator==(const Row&) const = default;
};

// "31.2000", "15", "29.95" → 3120, 1500, 2995; -1 if it isn't a price from NT$1 to NT$1000.
inline int ParsePrice(std::string_view s) {
  s = Trim(s);
  const size_t dot = s.find('.');
  const std::string_view whole = s.substr(0, dot), frac = dot == std::string_view::npos ? std::string_view() : s.substr(dot + 1);
  const long long w = ParseNum(whole, 0, 1000);
  if (w < 0 || (dot != std::string_view::npos && frac.empty())) return -1;
  int cents = (int)w * 100;
  for (size_t i = 0; i < frac.size(); i++) {
    if (!IsDigit(frac[i])) return -1;
    if (i < 2) cents += (frac[i] - '0') * (i == 0 ? 10 : 1);
    else if (frac[i] != '0') return -1;  // finer than a cent
  }
  return cents >= 100 && cents <= 100000 ? cents : -1;
}

// 3120 → "31.2", 3100 → "31.0", 3125 → "31.25".
inline std::string PriceText(int c) {
  std::string s = std::to_string(c / 100) + '.' + std::to_string(c % 100 / 10);
  if (c % 10) s += std::to_string(c % 10);
  return s;
}
// A change: "+0.3", "-0.2" (a real minus sign), "0".
inline std::string DeltaText(int d) {
  if (!d) return "0";
  const int a = d < 0 ? -d : d;
  std::string s = std::to_string(a / 100) + '.' + std::to_string(a % 100 / 10);
  if (a % 10) s += std::to_string(a % 10);
  return (d < 0 ? "\xE2\x88\x92" : "+") + s;
}

inline std::string_view Tag(std::string_view s, std::string_view name) {
  const std::string open = "<" + std::string(name) + ">", close = "</" + std::string(name) + ">";
  const size_t a = s.find(open);
  if (a == std::string_view::npos) return {};
  const size_t b = s.find(close, a + open.size());
  return b == std::string_view::npos ? std::string_view() : Trim(s.substr(a + open.size(), b - a - open.size()));
}

inline std::vector<std::string_view> Tables(std::string_view xml) {
  std::vector<std::string_view> v;
  for (size_t at = 0; (at = xml.find("<tbTable", at)) != std::string_view::npos;) {
    const size_t end = xml.find("</tbTable>", at);
    if (end == std::string_view::npos) break;
    v.push_back(xml.substr(at, end - at));
    at = end;
  }
  return v;
}

// The fuel a product name is, or -1. The list says "92無鉛汽油"... "超級柴油"; the history
// "無鉛汽油92"... "超級/高級柴油".
inline int FuelOf(std::string_view name) {
  name = Trim(name);
  if (name == "92無鉛汽油" || name == "無鉛汽油92") return 0;
  if (name == "95無鉛汽油" || name == "無鉛汽油95") return 1;
  if (name == "98無鉛汽油" || name == "無鉛汽油98") return 2;
  if (name == "超級柴油" || name == "超級/高級柴油" || name == "高級柴油") return 3;
  return -1;
}

// CPC's list prices (getCPCMainProdListPrice): the row of the four fuels at its stations, dated
// by the latest of their effective dates; day 0 if any is missing.
inline Row ParseList(std::string_view xml) {
  Row r;
  long long day = 0;
  bool seen[kFuels] = {};
  for (auto t : Tables(xml)) {
    const int f = FuelOf(Tag(t, "產品名稱"));
    const std::string_view where = Tag(t, "交貨地點");
    if (f < 0 || seen[f] || (where.find("漁船") != std::string_view::npos)) continue;
    const int c = ParsePrice(Tag(t, "參考牌價"));
    const long long d = ParseDay(Tag(t, "牌價生效時間"));
    if (c < 0 || d < 0) continue;
    r.c[f] = c;
    seen[f] = true;
    day = std::max(day, d);
  }
  for (bool s : seen)
    if (!s) return {};
  r.day = day;
  return r;
}

// One fuel's price history (getCPCMainProdListPrice_Historical): (day, price) by day.
struct Point {
  long long day;
  int c;
};
inline std::vector<Point> ParseHistory(std::string_view xml, int* fuel = nullptr) {
  std::vector<Point> v;
  int f = -1;
  for (auto t : Tables(xml)) {
    const int c = ParsePrice(Tag(t, "參考牌價"));
    const long long d = ParseDay(Tag(t, "牌價生效時間"));
    if (f < 0) f = FuelOf(Tag(t, "產品名"));
    if (c > 0 && d > 0) v.push_back({d, c});
  }
  std::stable_sort(v.begin(), v.end(), [](const Point& a, const Point& b) { return a.day < b.day; });
  v.erase(std::unique(v.begin(), v.end(), [](const Point& a, const Point& b) { return a.day == b.day; }), v.end());
  if (fuel) *fuel = f;
  return v;
}

// The four histories as rows, one for each day any fuel changed; a fuel with nothing that day
// keeps its last price (0 before its first).
inline std::vector<Row> MergeHistories(const std::array<std::vector<Point>, kFuels>& h) {
  std::vector<long long> days;
  for (const auto& s : h)
    for (const auto& p : s) days.push_back(p.day);
  std::sort(days.begin(), days.end());
  days.erase(std::unique(days.begin(), days.end()), days.end());
  std::vector<Row> v;
  std::array<size_t, kFuels> at{};
  std::array<int, kFuels> last{};
  for (long long d : days) {
    for (int f = 0; f < kFuels; f++)
      while (at[f] < h[f].size() && h[f][at[f]].day <= d) last[f] = h[f][at[f]++].c;
    v.push_back({d, last});
  }
  return v;
}

// ---------- prices.txt ----------
// One row a line, oldest first: "<YYYY-MM-DD> <92> <95> <98> <diesel>", prices in hundredths.
constexpr size_t kMaxRows = 3000;  // about 55 years of weeks

inline std::vector<Row> LoadRows(std::string_view text) {
  std::vector<Row> v;
  for (auto line : Lines(text)) {
    const auto f = Split(Trim(line), ' ');
    if (f.size() != 1 + kFuels) continue;
    Row r;
    r.day = ParseDay(f[0]);
    bool ok = r.day > 0 && f[0].size() == 10;
    for (int i = 0; i < kFuels && ok; i++) {
      const long long c = ParseNum(f[1 + i], 0, 100000);
      ok = c >= 0;
      r.c[i] = (int)c;
    }
    if (ok) v.push_back(r);
  }
  std::stable_sort(v.begin(), v.end(), [](const Row& a, const Row& b) { return a.day < b.day; });
  v.erase(std::unique(v.begin(), v.end(), [](const Row& a, const Row& b) { return a.day == b.day; }), v.end());
  if (v.size() > kMaxRows) v.erase(v.begin(), v.end() - kMaxRows);
  return v;
}

inline std::string SaveRows(const std::vector<Row>& v) {
  std::string s;
  for (const Row& r : v) {
    s += DayText(r.day);
    for (int c : r.c) s += ' ' + std::to_string(c);
    s += '\n';
  }
  return s;
}

// `known` with `fresh` added: a day in both takes fresh's prices, except that a 0 (not known)
// keeps the known price. Oldest first.
inline std::vector<Row> MergeRows(const std::vector<Row>& known, const std::vector<Row>& fresh) {
  std::vector<Row> v = known;
  for (const Row& r : fresh) {
    auto it = std::find_if(v.begin(), v.end(), [&](const Row& x) { return x.day == r.day; });
    if (it == v.end()) {
      v.push_back(r);
    } else {
      for (int i = 0; i < kFuels; i++)
        if (r.c[i]) it->c[i] = r.c[i];
    }
  }
  std::sort(v.begin(), v.end(), [](const Row& a, const Row& b) { return a.day < b.day; });
  if (v.size() > kMaxRows) v.erase(v.begin(), v.end() - kMaxRows);
  return v;
}

inline long long LatestDay(const std::vector<Row>& v) { return v.empty() ? 0 : v.back().day; }

inline std::string RowsJson(const std::vector<Row>& v) {
  std::string o = "[";
  for (size_t i = 0; i < v.size(); i++) {
    if (i) o += ',';
    o += '[' + std::to_string(v[i].day);
    for (int c : v[i].c) o += ',' + std::to_string(c);
    o += ']';
  }
  return o + "]";
}

// ---------- when CPC announces ----------
// CPC announces the next week's prices on Sunday at about noon (Taiwan time); they take effect on
// Monday at 00:00. Announcement days moved for holidays are found by the twice-daily check.
constexpr long long kAnnounceBefore = 12 * kHour;  // Sunday 12:00 is 12 hours before Monday 00:00

// When the prices that take effect on `monday` are announced (ms since 1970, UTC).
inline long long AnnounceMs(long long monday) { return monday * kDay - kAnnounceBefore - kTaiwan; }

// The latest Monday whose prices should be out at `nowMs` (days since 1970).
inline long long DueMonday(long long nowMs) {
  const long long tw = nowMs + kTaiwan;
  const long long today = tw >= 0 ? tw / kDay : (tw - kDay + 1) / kDay;
  const long long monday = today + (8 - Weekday(today)) % 7;  // today, or the next Monday
  return AnnounceMs(monday) <= nowMs ? monday : monday - 7;
}

// When to fetch the list next (ms since 1970). `last`: when the last fetch started (0: not yet),
// `ok`: whether it worked, `latest`: the newest effective day known. Prices that should be out but
// aren't are asked for every 15 minutes for two days, then every 3 hours; otherwise twice a day,
// and at the next announcement.
constexpr long long kEvery = 12 * kHour;
constexpr long long kRetry = 30 * kMinute;
constexpr long long kAwaitEvery = 15 * kMinute;
constexpr long long kLateEvery = 3 * kHour;
constexpr long long kLateAfter = 2 * kDay;
inline long long NextCheckAt(long long nowMs, long long last, bool ok, long long latest) {
  if (last <= 0) return nowMs;
  const long long due = DueMonday(nowMs);
  if (due > latest) return last + (nowMs - AnnounceMs(due) < kLateAfter ? kAwaitEvery : kLateEvery);
  return std::min(last + (ok ? kEvery : kRetry), AnnounceMs(due + 7));
}

// The histories are fetched (four requests, about 1 MB) when none were yet, or when the new list
// day leaves a gap of more than a week after the newest known (weeks the app missed).
inline bool NeedHistory(long long historySynced, long long latestKnown, long long listDay) {
  return historySynced <= 0 || (listDay > 0 && latestKnown > 0 && listDay - latestKnown > 8);
}

// ---------- the notification ----------
struct NoticeWords {
  const char *title, *body;               // {1} the date; body {1}...{4} the fuels' "price (change)"
  const char *up, *down, *same;           // {1} the amount
  const char *dateFmt;                    // {1} month {2} day
  const char* item;                       // {1} price {2} change
};

// What a new row says against the one before: the title ("From 12/21: petrol up 0.3, diesel
// down 0.2") and the four prices with their changes. Empty if `before` has no prices.
inline std::pair<std::string, std::string> Notice(const Row& before, const Row& now, const NoticeWords& w) {
  for (int i = 0; i < kFuels; i++)
    if (!before.c[i] || !now.c[i]) return {};
  auto change = [&](int d) {
    if (!d) return std::string(w.same);
    const int a = d < 0 ? -d : d;
    std::string amount = DeltaText(a).substr(1);
    return Fill(d > 0 ? w.up : w.down, {amount});
  };
  const Date d = CivilFromDays(now.day);
  const std::string date = Fill(w.dateFmt, {std::to_string(d.m), std::to_string(d.d)});
  const std::string title = Fill(w.title, {date, change(now.c[0] - before.c[0]), change(now.c[3] - before.c[3])});
  std::string items[kFuels];
  for (int i = 0; i < kFuels; i++) items[i] = Fill(w.item, {PriceText(now.c[i]), DeltaText(now.c[i] - before.c[i])});
  return {title, Fill(w.body, {items[0], items[1], items[2], items[3]})};
}

inline bool Unchanged(const Row& a, const Row& b) { return a.c == b.c; }

// ---------- settings.txt ----------
// The page's chart choice: "<range>:<fuels>", range one of 3m 1y 3y 10y all, fuels a bit mask.
inline bool IsView(std::string_view v) {
  const size_t colon = v.find(':');
  if (colon == std::string_view::npos) return false;
  const std::string_view r = v.substr(0, colon);
  return (r == "3m" || r == "1y" || r == "3y" || r == "10y" || r == "all") && ParseNum(v.substr(colon + 1), 1, 15) > 0;
}

// key=value lines. Unknown keys are ignored, so an older app reads a newer file.
// A new setting: add it to Settings, SetValue, SaveSettings and SettingsJson (and the page).
struct Settings {
  std::string lang = "auto";      // auto (follow Windows), en or zh-TW
  bool notify = true;             // tell the user of the new week's prices; closing the window keeps the app in the tray
  bool notifySame = false;        // ... also when nothing changes
  bool trayTip = false;           // the "still in the tray" notification was shown once
  std::string view = "1y:15";     // IsView
  long long historySynced = 0;    // when the histories were last fetched (ms since 1970)
};

inline bool SetValue(Settings& s, std::string_view k, std::string_view v) {
  k = Trim(k);
  v = Trim(v);
  if (k == "lang") {
    s.lang = v == "en" || v == "zh-TW" ? std::string(v) : "auto";
    return true;
  }
  if (k == "notify" || k == "notifySame" || k == "trayTip") {
    if (v != "0" && v != "1") return false;
    (k == "notify" ? s.notify : k == "notifySame" ? s.notifySame : s.trayTip) = v == "1";
    return true;
  }
  if (k == "view") {
    if (!IsView(v)) return false;
    s.view = std::string(v);
    return true;
  }
  if (k == "historySynced") {
    if (v.empty() || v.size() > 15 || !std::all_of(v.begin(), v.end(), IsDigit)) return false;
    long long ms = 0;
    for (char c : v) ms = ms * 10 + (c - '0');
    s.historySynced = ms;
    return true;
  }
  return false;
}

inline Settings LoadSettings(std::string_view text) {
  Settings s;
  for (auto line : Lines(text)) {
    const size_t eq = line.find('=');
    if (eq != std::string_view::npos) SetValue(s, line.substr(0, eq), line.substr(eq + 1));
  }
  return s;
}

inline std::string SaveSettings(const Settings& s) {
  return "lang=" + s.lang + "\nnotify=" + (s.notify ? "1" : "0") + "\nnotifySame=" + (s.notifySame ? "1" : "0") +
         "\ntrayTip=" + (s.trayTip ? "1" : "0") + "\nview=" + s.view + "\nhistorySynced=" + std::to_string(s.historySynced) + "\n";
}

inline std::string SettingsJson(const Settings& s) {
  std::string o = "{\"lang\":";
  Json(o, s.lang);
  o += std::string(",\"notify\":") + (s.notify ? "true" : "false") + ",\"notifySame\":" + (s.notifySame ? "true" : "false") +
       ",\"view\":";
  Json(o, s.view);
  return o + "}";
}

}  // namespace core
