// Checks the pure functions of src/ui.html: the code between its "core" and "page" marker lines.
// Run: node tests/core.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert/strict');

const root = path.join(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'src', 'ui.html'), 'utf8').replace(/\r\n/g, '\n');  // CRLF on a Windows checkout
const from = html.indexOf('// ---------- core (pure: no DOM) ----------');
const to = html.indexOf('// ---------- page ----------');
assert.ok(from > 0 && to > from, 'marker lines not found in src/ui.html');
const ctx = vm.createContext({});
vm.runInContext(html.slice(from, to), ctx);
const get = name => vm.runInContext(name, ctx);

let failed = 0, passed = 0;
function test(name, fn) {
  try {
    fn();
    passed++;
  } catch (e) {
    failed++;
    console.log(`FAIL ${name}\n  ${e.message.split('\n').join('\n  ')}`);
  }
}
const plain = v => JSON.parse(JSON.stringify(v));

const WORDS = get('WORDS'), setLanguage = get('setLanguage'), tr = get('tr');
const priceText = get('priceText'), deltaText = get('deltaText'), deltaClass = get('deltaClass'), changeWords = get('changeWords');
const dayOf = get('dayOf'), ymdOf = get('ymdOf'), taiwanDay = get('taiwanDay'), dayText = get('dayText'), weekdayText = get('weekdayText');
const normalizeRows = get('normalizeRows'), situation = get('situation'), deltas = get('deltas'), summary = get('summary');
const dueMonday = get('dueMonday'), announceMs = get('announceMs'), rangeFrom = get('rangeFrom'), steps = get('steps'), highLow = get('highLow');
const niceTicks = get('niceTicks'), monthTicks = get('monthTicks'), recentRows = get('recentRows'), parseView = get('parseView'), viewString = get('viewString');
const errorText = get('errorText');

// The built-in rows, read from src/builtin.h as main.cpp would send them.
const builtin = fs.readFileSync(path.join(root, 'src', 'builtin.h'), 'utf8').match(/"(\d{4}-\d{2}-\d{2}(?: \d+){4})\\n"/g)
  .map(s => s.slice(1, -3).split(' ')).map(([d, ...c]) => [dayOf(+d.slice(0, 4), +d.slice(5, 7), +d.slice(8, 10)), ...c.map(Number)]);
const tw = (y, m, d, h = 0, mi = 0) => Date.UTC(y, m - 1, d, h, mi) - 8 * 3600000;

test('both languages have the same words', () => {
  assert.deepEqual(Object.keys(WORDS['zh-TW']).sort(), Object.keys(WORDS.en).sort());
});

test('every word the page uses exists', () => {
  const page = html.slice(to);
  const used = new Set([...page.matchAll(/\btr\('([A-Za-z_0-9]+)'\s*[,)]/g)].map(m => m[1]));
  for (const m of html.matchAll(/data-t="([A-Za-z_0-9]+)"/g)) used.add(m[1]);
  for (const k of used) assert.ok(WORDS.en[k] !== undefined, k);
  for (let f = 0; f < 4; f++) assert.ok(WORDS.en['f' + f] && WORDS.en['s' + f]);
  for (const r of ['3m', '1y', '3y', '10y', 'all']) assert.ok(WORDS.en['r' + r], r);
});

test('every error code main.cpp sends has words', () => {
  const cpp = fs.readFileSync(path.join(root, 'src', 'main.cpp'), 'utf8');
  const codes = new Set();
  for (const m of cpp.matchAll(/return "([a-z]+)[:"]/g)) codes.add(m[1]);
  for (const m of cpp.matchAll(/(?:r|f)\.error = "([a-z]+)"/g)) codes.add(m[1]);
  assert.ok(codes.has('timeout') && codes.has('http') && codes.has('net') && codes.has('parse') && codes.has('badurl'), [...codes].join());
  for (const c of codes) assert.ok(WORDS.en['e_' + c] !== undefined, c);
  setLanguage('zh-TW');
  assert.equal(errorText('http:500'), '伺服器回應 500');
  assert.equal(errorText('strange'), '網路錯誤 strange');
  setLanguage('en');
});

test('prices and changes', () => {
  assert.equal(priceText(3120), '31.2');
  assert.equal(priceText(3100), '31.0');
  assert.equal(priceText(3125), '31.25');
  assert.equal(priceText(1505), '15.05');
  assert.equal(deltaText(30), '+0.3');
  assert.equal(deltaText(-20), '−0.2');
  assert.equal(deltaText(0), '0');
  assert.equal(deltaText(-150), '−1.5');
  assert.deepEqual([deltaClass(1), deltaClass(-1), deltaClass(0)], ['up', 'down', 'same']);
  setLanguage('zh-TW');
  assert.equal(changeWords(30), '漲 0.3 元');
  assert.equal(changeWords(-20), '降 0.2 元');
  assert.equal(changeWords(0), '不調整');
  assert.equal(summary([30, 30, 30, -20]), '汽油漲 0.3 元、柴油降 0.2 元');
  setLanguage('en');
  assert.equal(summary([0, 0, 0, 10]), 'petrol unchanged, diesel up NT$0.1');
});

test('the same price words as main.cpp', () => {
  // core.h's PriceText and DeltaText, on every price of the built-in rows.
  const cppPrice = c => String(Math.floor(c / 100)) + '.' + String(Math.floor(c % 100 / 10)) + (c % 10 ? String(c % 10) : '');
  for (const r of builtin) for (let f = 1; f <= 4; f++) assert.equal(priceText(r[f]), cppPrice(r[f]));
});

test('days', () => {
  assert.equal(dayOf(1970, 1, 1), 0);
  assert.equal(dayOf(2026, 12, 14), 20801);  // as core::DaysFromCivil
  assert.deepEqual(plain(ymdOf(20801)), { y: 2026, m: 12, d: 14, wd: 1 });
  assert.equal(taiwanDay(tw(2026, 12, 14, 0, 0)), 20801);
  assert.equal(taiwanDay(tw(2026, 12, 13, 23, 59)), 20800);
  setLanguage('zh-TW');
  assert.equal(dayText(20801), '12/14');
  assert.equal(dayText(20801, true), '2026/12/14');
  assert.equal(weekdayText(20807), '12/20（日）');
  setLanguage('en');
  assert.equal(dayText(20801), 'Dec 14');
  assert.equal(dayText(20801, true), 'Dec 14, 2026');
  assert.equal(weekdayText(20807), 'Dec 20 (Sun)');
});

test('when CPC announces (as core.h)', () => {
  const mon = d => dayOf(2026, 12, d);
  assert.equal(announceMs(mon(21)), tw(2026, 12, 20, 12, 0));
  assert.equal(dueMonday(tw(2026, 12, 17, 9)), mon(14));
  assert.equal(dueMonday(tw(2026, 12, 20, 11, 59)), mon(14));
  assert.equal(dueMonday(tw(2026, 12, 20, 12, 0)), mon(21));
  assert.equal(dueMonday(tw(2026, 12, 21, 0, 0)), mon(21));
  assert.equal(dueMonday(tw(2026, 12, 26, 23, 0)), mon(21));
  for (let t = tw(2026, 1, 1); t < tw(2030, 1, 1); t += 5 * 3600000 + 7 * 60000) {
    const m = dueMonday(t);
    assert.equal(ymdOf(m).wd, 1);
    assert.ok(announceMs(m) <= t && announceMs(m + 7) > t);
  }
});

test('the rows from main.cpp', () => {
  const rows = normalizeRows([[10, 3000, 3100, 3200, 2900], [9, 1, 1, 1, 1], [17, 3010, 3110, 3210, 2900], [24, 1, 2, 3], [31, 1.5, 2, 3, 4], 'x', [38, 3000, 3100, 3200, 2950]]);
  assert.deepEqual(plain(rows.map(r => r[0])), [10, 17, 38]);
  assert.deepEqual(plain(normalizeRows(null)), []);
  assert.ok(builtin.length > 250);
  assert.equal(normalizeRows(builtin).length, builtin.length);
});

test('this week, the one before and the next', () => {
  const rows = [[10, 3000, 3100, 3200, 2900], [17, 3030, 3130, 3230, 2880], [24, 3030, 3130, 3230, 2880]];
  let s = situation(rows, 20);
  assert.deepEqual(plain([s.prev[0], s.now[0], s.next[0]]), [10, 17, 24]);
  assert.deepEqual(plain(deltas(s.prev, s.now)), [30, 30, 30, -20]);
  assert.deepEqual(plain(deltas(s.now, s.next)), [0, 0, 0, 0]);
  s = situation(rows, 24);
  assert.deepEqual(plain([s.prev[0], s.now[0], s.next]), [17, 24, null]);
  s = situation(rows, 5);
  assert.deepEqual(plain([s.prev, s.now, s.next[0]]), [null, null, 24]);
  s = situation([], 5);
  assert.deepEqual(plain(s), { now: null, prev: null, next: null });
  assert.deepEqual(plain(deltas(null, rows[0])), [0, 0, 0, 0]);
  assert.deepEqual(plain(deltas([1, 0, 3100, 3200, 2900], rows[0])), [0, 0, 0, 0]);
});

test('the chart', () => {
  assert.equal(rangeFrom('1y', 0, 1000), 635);
  assert.equal(rangeFrom('all', 50, 1000), 50);
  assert.equal(rangeFrom('10y', 900, 1000), 900);
  assert.equal(rangeFrom('bogus', 0, 1000), 635);
  const rows = [[10, 3000, 0, 0, 0], [17, 3000, 0, 0, 0], [24, 3050, 0, 0, 0], [31, 3020, 0, 0, 0], [38, 3020, 0, 0, 0]];
  assert.deepEqual(plain(steps(rows, 0, 20, 40)), [[20, 3000], [24, 3050], [31, 3020]]);
  assert.deepEqual(plain(steps(rows, 0, 0, 40)), [[10, 3000], [24, 3050], [31, 3020]]);
  assert.deepEqual(plain(steps(rows, 0, 40, 50)), [[40, 3020]]);
  assert.deepEqual(plain(steps(rows, 1, 0, 50)), []);
  assert.deepEqual(plain(highLow(steps(rows, 0, 0, 40))), { hi: 3050, hiDay: 24, lo: 3000, loDay: 10 });
  assert.equal(highLow([]), null);
  assert.deepEqual(plain(niceTicks(2980, 3470, 6)), [2900, 3000, 3100, 3200, 3300, 3400, 3500]);
  assert.deepEqual(plain(niceTicks(2480, 3590, 6)), [2400, 2600, 2800, 3000, 3200, 3400, 3600]);
  assert.deepEqual(plain(niceTicks(2480, 3590, 3)), [2000, 3000, 4000]);
  assert.deepEqual(plain(niceTicks(3120, 3120, 5)), [3000, 3050, 3100, 3150, 3200, 3250]);
  const t = niceTicks(1100, 3500, 5);
  assert.ok(t[0] <= 1100 && t[t.length - 1] >= 3500 && t.length <= 8, t.join());
  setLanguage('en');
  const m = monthTicks(dayOf(2026, 9, 14), dayOf(2026, 12, 14), 8);
  assert.deepEqual(plain(m.map(x => x[1])), ['Oct', 'Nov', 'Dec']);
  assert.equal(m[0][0], dayOf(2026, 10, 1));
  const y = monthTicks(dayOf(2016, 12, 14), dayOf(2026, 12, 14), 8);
  assert.deepEqual(plain(y.map(x => x[1])), ['2018', '2020', '2022', '2024', '2026']);
  const half = monthTicks(dayOf(2023, 12, 14), dayOf(2026, 12, 14), 8);
  assert.deepEqual(plain(half.map(x => x[1])), ['2024', 'Jul', '2025', 'Jul', '2026', 'Jul']);
  setLanguage('zh-TW');
  assert.deepEqual(plain(monthTicks(dayOf(2026, 11, 2), dayOf(2027, 2, 1), 8).map(x => x[1])), ['12月', '2027', '2月']);
  setLanguage('en');
});

test('recent weeks', () => {
  const rows = [[10, 3000, 3100, 3200, 2900], [17, 3030, 3130, 3230, 2880], [24, 3030, 3130, 3230, 2880]];
  const r = recentRows(rows, 2);
  assert.equal(r.length, 2);
  assert.equal(r[0].row[0], 24);
  assert.deepEqual(plain(r[1].d), [30, 30, 30, -20]);
  assert.deepEqual(plain(recentRows(rows, 9)[2].d), [0, 0, 0, 0]);
});

test('the chart choice', () => {
  assert.deepEqual(plain(parseView('3y:9')), { range: '3y', mask: 9 });
  assert.deepEqual(plain(parseView('')), { range: '1y', mask: 15 });
  assert.deepEqual(plain(parseView('5y:3')), { range: '1y', mask: 15 });
  assert.deepEqual(plain(parseView('all:0')), { range: 'all', mask: 15 });
  assert.equal(viewString({ range: '10y', mask: 6 }), '10y:6');
});

console.log(`${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
