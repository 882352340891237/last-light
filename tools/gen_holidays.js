// Makes holidays/holidays.json: the public holidays of every country, and of regions where they differ, for four years,
// with names short enough for the watch. Phones download it from the repository, so its place and format can't change.
//
//   npm install date-holidays          anywhere on NODE_PATH; the data is CC BY-SA 4.0
//   node tools/gen_holidays.js [first year]
//
// {v: 1, y0, y1: the first and last year, made: the date, c: {country: {n: days, r: {region: {add: days, del: dates}}}}}
// A day is "yyyymmdd NAME", with a name of at most 8 capitals. A region has only what's different from the country's. A
// part of a region with days of its own is "region-part", as in src/pkjs/holplaces.js.
'use strict';
const fs = require('fs');
const path = require('path');
const Holidays = require('date-holidays');

const FIRST_YEAR = Number(process.argv[2]) || new Date().getUTCFullYear(), LAST_YEAR = FIRST_YEAR + 3;
const LEFT_OUT = ['FK'];
const DAYS_OFF = ['public', 'bank'];   // the kinds of holiday to list
const NAME_LENGTH = 8;
const HOUR_MS = 3600 * 1000, DAY_MS = 24 * HOUR_MS;

const SHORT_NAMES = [   // the first that fits; anything else is shortened by rule
  [/^new year.?s day$/i, 'NEW YR'], [/^new year.?s eve$/i, 'NYE'], [/^christmas day$/i, 'XMAS'], [/^christmas eve$/i, 'XMAS EVE'],
  [/^boxing day$/i, 'BOXING'], [/^good friday$/i, 'GOOD FRI'], [/^easter sunday$|^easter$/i, 'EASTER'],
  [/^easter monday$/i, 'EASTR MO'], [/^easter saturday$/i, 'EASTR SA'], [/^maundy thursday$/i, 'MAUNDY'],
  [/^ascension day$/i, 'ASCENSN'], [/^whit monday$|^pentecost monday$/i, 'WHIT MON'], [/^pentecost$|^whitsunday$/i, 'PENTCOST'],
  [/^labou?r day$/i, 'LABOUR'], [/^independence day$/i, 'INDEPEND'], [/^national day$/i, 'NATIONAL'],
  [/^all saints.? day$/i, 'ALL SNTS'], [/^assumption/i, 'ASSUMPTN'], [/^corpus christi$/i, 'CORPUS'],
  [/^immaculate conception$/i, 'IMMACULT'], [/^st\.? andrew.?s day$/i, 'ST ANDRW'], [/^st\.? patrick.?s day$/i, 'ST PATRK'],
  [/^epiphany$/i, 'EPIPHANY'], [/^thanksgiving/i, 'THANKS'], [/^memorial day$/i, 'MEMORIAL'],
  [/^king.?s birthday$|^queen.?s birthday$/i, 'KINGS BD'], [/^anzac day$/i, 'ANZAC'], [/^waitangi day$/i, 'WAITANGI'],
  [/^australia day$/i, 'AUS DAY'], [/^canada day$/i, 'CANADA'], [/^early may bank holiday$/i, 'MAY BANK'],
  [/^spring bank holiday$/i, 'SPR BANK'], [/^summer bank holiday$/i, 'SUM BANK'], [/^matariki$/i, 'MATARIKI'],
  [/^provincial anniversary/i, 'ANNIVERS'], [/^thanksgiving 2/i, 'THANKS 2'], [/^day after new year/i, 'NEW YR 2'],
  [/^january 2nd$/i, 'NEW YR 2'], [/^day of the dead$/i, 'DEAD'], [/^eid al.?fitr|end of ramadan/i, 'EID FITR'],
  [/^eid al.?adha|feast of the sacrifice/i, 'EID ADHA'], [/^diwali|deepavali/i, 'DIWALI'],
  [/^chinese new year|lunar new year|spring festival/i, 'LUNAR NY']
];
const SMALL_WORDS = /\b(day|of|the|holiday|national|feast|festival|and|de|del|la|el)\b|['’.,]/gi;

function toCapitals(text) {   // without accents or signs
  return text.toUpperCase().normalize('NFD').replace(/[^A-Z0-9 ]/g, '');
}

function shorten(fullName) {
  const name = fullName.replace(/['’]s\b/g, '').replace(/^day after thanksgiving/i, 'Thanksgiving 2')
    .replace(/\s*\((substitute|observed|in lieu)[^)]*\)/i, '').replace(/\s*\(.*?\)/g, '').trim();
  const known = SHORT_NAMES.find(([pattern]) => pattern.test(name));
  if (known) return known[1];
  const words = name.replace(SMALL_WORDS, ' ').trim().split(/\s+/).filter(Boolean);
  let short = toCapitals(words.join(' ') || name);
  if (short.length > NAME_LENGTH) {   // two words if the first is very short, otherwise one
    short = words.length > 1 && words[0].length <= 4 ? toCapitals(words[0] + ' ' + words[1]) : short.split(' ')[0];
  }
  return short.slice(0, NAME_LENGTH).trim() || 'HOLIDAY';
}

// {yyyymmdd: name} for a country, region or part. The first holiday of a day counts.
function listDays(calendar) {
  const days = new Map();
  for (let year = FIRST_YEAR - 1; year <= LAST_YEAR; year++) {   // one that starts in December can run into January
    for (const holiday of calendar.getHolidays(year, 'en') || []) {
      if (!DAYS_OFF.includes(holiday.type)) continue;
      // Some last several days. Take off a few hours first, for the change to summer time and for holidays that start at
      // noon.
      const length = Math.max(1, Math.round((holiday.end - holiday.start - 6 * HOUR_MS) / DAY_MS));
      const [startYear, month, day] = holiday.date.slice(0, 10).split('-').map(Number);
      for (let i = 0; i < length; i++) {
        const date = new Date(Date.UTC(startYear, month - 1, day + i));
        const key = date.toISOString().slice(0, 10).replace(/-/g, '');
        const isWanted = date.getUTCFullYear() >= FIRST_YEAR && date.getUTCFullYear() <= LAST_YEAR;
        if (isWanted && !days.has(key)) days.set(key, shorten(holiday.name));
      }
    }
  }
  return days;
}

function toTexts(days) { return [...days].sort().map(([date, name]) => date + ' ' + name); }

function difference(country, region) {   // null for none. A day that's in both keeps the country's name for it
  const added = toTexts([...region].filter(([date]) => !country.has(date)));
  const removed = [...country.keys()].filter((date) => !region.has(date)).sort();
  if (!added.length && !removed.length) return null;
  return removed.length ? { add: added, del: removed } : { add: added };
}

function makeCountry(world, code) {
  const country = listDays(new Holidays(code)), regions = {};
  for (const state of Object.keys(world.getStates(code, 'en') || {})) {
    const region = listDays(new Holidays(code, state));
    const changes = difference(country, region);
    if (changes) regions[state] = changes;
    for (const part of Object.keys(world.getRegions(code, state, 'en') || {})) {
      const days = listDays(new Holidays(code, state, part));
      const partChanges = toTexts(days).join() === toTexts(region).join() ? null : difference(country, days);
      if (partChanges) regions[state + '-' + part] = partChanges;
    }
  }
  return Object.keys(regions).length ? { n: toTexts(country), r: regions } : { n: toTexts(country) };
}

function main() {
  const world = new Holidays(), countries = {};
  for (const code of Object.keys(world.getCountries('en')).sort()) {
    if (!LEFT_OUT.includes(code)) countries[code] = makeCountry(world, code);
  }
  const file = path.join(__dirname, '..', 'holidays', 'holidays.json');
  const made = new Date().toISOString().slice(0, 10);
  fs.writeFileSync(file, JSON.stringify({ v: 1, y0: FIRST_YEAR, y1: LAST_YEAR, made, c: countries }));
  console.log(Object.keys(countries).length + ' countries, ' + fs.statSync(file).size + ' bytes');
}

main();
