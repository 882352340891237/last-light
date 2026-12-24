// The time zone of each point it's asked for. gen_tzmap.py runs it, because the best table of borders is an npm
// package: npm install @photostructure/tz-lookup. Reads and writes JSON: [[latitude, longitude], ...] -> [name, ...].
'use strict';
const fs = require('fs');
const lookUp = require('@photostructure/tz-lookup');

const points = JSON.parse(fs.readFileSync(0, 'utf8'));
process.stdout.write(JSON.stringify(points.map(([latitude, longitude]) => lookUp(latitude, longitude))));
