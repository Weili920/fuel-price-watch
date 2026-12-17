// Rewrites src/builtin.h: the prices the app comes with (CPC's histories from 2022 on), so the
// chart has something to show before the app first gets online. Run before a release:
//   node tools/update-builtin.mjs              fetch the four histories from CPC
//   node tools/update-builtin.mjs <folder>     read hist1.xml ... hist4.xml from a folder instead
import fs from 'fs';
import path from 'path';
import { fileURLToPath } from 'url';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const API = 'https://vipmbr.cpc.com.tw/CPCSTN/ListPriceWebService.asmx/getCPCMainProdListPrice_Historical?prodid=';
const FROM = '2022-01-01';

async function history(id) {
  if (process.argv[2]) return fs.readFileSync(path.join(process.argv[2], `hist${id}.xml`), 'utf8');
  const r = await fetch(API + id, { headers: { 'User-Agent': 'fuel-price-watch tools' } });
  if (!r.ok) throw new Error(`prodid ${id}: HTTP ${r.status}`);
  return r.text();
}
// The same reading as core::ParseHistory / core::ParsePrice.
function points(xml) {
  const out = new Map();
  for (const m of xml.matchAll(/<牌價生效時間>(\d{4}-\d{2}-\d{2})[^<]*<\/牌價生效時間>[\s\S]*?<參考牌價>([\d.]+)<\/參考牌價>/g)) {
    const c = Math.round(Number(m[2]) * 100);
    if (c >= 100 && c <= 100000 && !out.has(m[1])) out.set(m[1], c);
  }
  return [...out].sort((a, b) => (a[0] < b[0] ? -1 : 1));
}

const series = [];
for (const id of [1, 2, 3, 4]) series.push(points(await history(id)));  // 92, 95, 98, diesel
const days = [...new Set(series.flatMap(s => s.map(p => p[0])))].sort();
const last = [0, 0, 0, 0], at = [0, 0, 0, 0], rows = [];
for (const d of days) {
  series.forEach((s, f) => { while (at[f] < s.length && s[at[f]][0] <= d) last[f] = s[at[f]++][1]; });
  if (d >= FROM) rows.push(d + ' ' + last.join(' '));
}
if (rows.length < 100) throw new Error('too few rows: ' + rows.length);
const out = `// The prices the app comes with: CPC's histories from ${FROM} to ${days[days.length - 1]}, in prices.txt's
// format. Written by tools/update-builtin.mjs; don't edit by hand.
#pragma once
namespace core {
constexpr char kBuiltinRows[] =
${rows.map(r => `    "${r}\\n"`).join('\n')};
}  // namespace core
`;
fs.writeFileSync(path.join(root, 'src', 'builtin.h'), out);
console.log(`src/builtin.h: ${rows.length} rows, ${rows[0].slice(0, 10)} to ${rows[rows.length - 1].slice(0, 10)}`);
