// Builds holidays/holidays.json: public holidays for every country (and region, where they differ) that the
// date-holidays package knows, for this year and the next three, with short names for the watch.
// Run: npm install date-holidays (anywhere on NODE_PATH), then node tools/gen_holidays.js [first year]
// Data: date-holidays (code ISC, holiday data CC BY-SA 4.0, https://github.com/commenthol/date-holidays).
// Format: {v, y0, y1, made, c: {CC: {n: [days], r: {REG: {add: [days], del: ["yyyymmdd"]}}}}}
// where a day is "yyyymmdd NAME" and NAME is at most 8 capitals. The Falklands are left out on purpose.
'use strict';
const Holidays = require('date-holidays');
const fs = require('fs');
const path = require('path');
const y0 = +(process.argv[2] || new Date().getUTCFullYear()), y1 = y0 + 3;
const SKIP = { FK: 1 };
const KEEP_TYPES = { public: 1, bank: 1 };

const SHORT = [   // common names first; anything else is shortened by rule
  [/^new year.?s day$/i, 'NEW YR'], [/^new year.?s eve$/i, 'NYE'], [/^christmas day$/i, 'XMAS'],
  [/^christmas eve$/i, 'XMAS EVE'], [/^boxing day$/i, 'BOXING'], [/^good friday$/i, 'GOOD FRI'],
  [/^easter sunday$|^easter$/i, 'EASTER'], [/^easter monday$/i, 'EASTR MO'], [/^easter saturday$/i, 'EASTR SA'],
  [/^maundy thursday$/i, 'MAUNDY'], [/^ascension day$/i, 'ASCENSN'], [/^whit monday$|^pentecost monday$/i, 'WHIT MON'],
  [/^pentecost$|^whitsunday$/i, 'PENTCOST'], [/^labou?r day$/i, 'LABOUR'], [/^independence day$/i, 'INDEPEND'],
  [/^national day$/i, 'NATIONAL'], [/^all saints.? day$/i, 'ALL SNTS'], [/^assumption/i, 'ASSUMPTN'],
  [/^corpus christi$/i, 'CORPUS'], [/^immaculate conception$/i, 'IMMACULT'], [/^st\.? andrew.?s day$/i, 'ST ANDRW'],
  [/^st\.? patrick.?s day$/i, 'ST PATRK'], [/^epiphany$/i, 'EPIPHANY'], [/^thanksgiving/i, 'THANKS'],
  [/^memorial day$/i, 'MEMORIAL'], [/^king.?s birthday$|^queen.?s birthday$/i, 'KINGS BD'], [/^anzac day$/i, 'ANZAC'],
  [/^waitangi day$/i, 'WAITANGI'], [/^australia day$/i, 'AUS DAY'], [/^canada day$/i, 'CANADA'],
  [/^early may bank holiday$/i, 'MAY BANK'], [/^spring bank holiday$/i, 'SPR BANK'], [/^summer bank holiday$/i, 'SUM BANK'],
  [/^matariki$/i, 'MATARIKI'], [/^provincial anniversary/i, 'ANNIVERS'], [/^thanksgiving 2/i, 'THANKS 2'], [/^day after new year/i, 'NEW YR 2'], [/^january 2nd$/i, 'NEW YR 2'], [/^day of the dead$/i, 'DEAD'], [/^eid al.?fitr|end of ramadan/i, 'EID FITR'],
  [/^eid al.?adha|feast of the sacrifice/i, 'EID ADHA'], [/^diwali|deepavali/i, 'DIWALI'], [/^chinese new year|lunar new year|spring festival/i, 'LUNAR NY'],
];
const DROP = /\b(day|of|the|holiday|national|feast|festival|and|de|del|la|el)\b|['’.,]/gi;
function short(name) {
  name = name.replace(/['’]s\b/g, '').replace(/^day after thanksgiving/i, 'Thanksgiving 2').replace(/\s*\((substitute|observed|in lieu)[^)]*\)/i, '').replace(/\s*\(.*?\)/g, '').trim();
  for (const [re, s] of SHORT) if (re.test(name)) return s;
  const words = name.replace(DROP, ' ').trim().split(/\s+/).filter(Boolean);
  let s = (words.join(' ') || name).toUpperCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^A-Z0-9 ]/g, '');
  if (s.length > 8) s = words.length > 1 && words[0].length <= 4 ? (words[0] + ' ' + words[1]).toUpperCase().normalize('NFD').replace(/[^A-Z0-9 ]/g, '').slice(0, 8) : s.split(' ')[0].slice(0, 8);
  return s.trim() || 'HOLIDAY';
}
function days(hd) {
  const out = new Map();   // yyyymmdd -> name; the first holiday of a day wins
  for (let y = y0 - 1; y <= y1; y++) {   // a year early too: a holiday can start in December and run into January
    for (const h of hd.getHolidays(y, 'en') || []) {
      if (!KEEP_TYPES[h.type]) continue;
      // Eid, Lunar New Year and others last several days: list each one. Ignore the odd hour from daylight
      // saving and the part day before a holiday that starts at midday.
      const len = Math.max(1, Math.round((h.end - h.start - 6 * 3600000) / 86400000));
      const [yy, mm, dd] = h.date.slice(0, 10).split('-').map(Number);
      for (let i = 0; i < len; i++) {
        const d = new Date(Date.UTC(yy, mm - 1, dd + i));
        if (d.getUTCFullYear() < y0 || d.getUTCFullYear() > y1) continue;
        const k = d.toISOString().slice(0, 10).replace(/-/g, '');
        if (!out.has(k)) out.set(k, short(h.name));
      }
    }
  }
  return out;
}
// Some regions have parts that keep a different day from the rest of the region. date-holidays lists
// them under the region (getRegions); the place grid (holplaces.js) names a part as country-region-part.
// Only parts whose days differ from their region's are stored.
const all = new Holidays();
const countries = all.getCountries('en');
const res = { v: 1, y0, y1, made: new Date().toISOString().slice(0, 10), c: {} };
for (const cc of Object.keys(countries).sort()) {
  if (SKIP[cc]) continue;
  const nat = days(new Holidays(cc));
  const entry = { n: [...nat].sort().map(([k, s]) => k + ' ' + s) };
  const states = all.getStates(cc, 'en') || {};
  const r = {};
  function addRegion(key, reg) {
    const add = [...reg].filter(([k]) => !nat.has(k)).sort().map(([k, s]) => k + ' ' + s);
    const del = [...nat.keys()].filter(k => !reg.has(k)).sort();
    if (add.length || del.length) r[key] = del.length ? { add, del } : { add };
  }
  for (const st of Object.keys(states)) {
    const region = days(new Holidays(cc, st));
    addRegion(st, region);
    for (const part of Object.keys(all.getRegions(cc, st, 'en') || {})) {
      const partDays = days(new Holidays(cc, st, part));
      const same = partDays.size === region.size && [...partDays].every(([k, n]) => region.get(k) === n);
      if (!same) addRegion(st + '-' + part, partDays);
    }
  }
  if (Object.keys(r).length) entry.r = r;
  res.c[cc] = entry;
}
const file = path.join(__dirname, '..', 'holidays', 'holidays.json');
fs.writeFileSync(file, JSON.stringify(res));
console.log(file, fs.statSync(file).size, 'bytes,', Object.keys(res.c).length, 'countries');
