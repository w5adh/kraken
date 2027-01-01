/* node sim/atlas_make.js OUT.bin [REPEATERS.json]: an atlas for the tests, with the real counties. */
"use strict";
const sat = require("../site/orbit.js").satRecords(require("fs").readFileSync(__dirname + "/../site/sample-orbits.txt", "utf8")).map(s => s.data);
const fs = require("fs"), a = require("../site/atlas.js");
const mk = (call, town, lat, lon, rx, tx, tone, rtone) => a.repeater({ call, town, lat, lon, rx: rx * 1e6, tx: tx * 1e6, tone, rtone });
const own = [mk("W5AAA", "Norman", 35.2226, -97.4395, 146.88, 146.28, "141.3"), mk("K5BBB", "Chickasha", 35.0526, -97.9364, 145.23, 144.63, "", ""), mk("N5CCC", "Lawton", 34.6036, -98.3959, 444.5, 449.5, "D023N", "D023N"),
  mk("W5DDD", "Tulsa", 36.154, -95.9928, 146.88, 146.28, "88.5"), mk("W1EEE", "Boston", 42.36, -71.06, 146.82, 146.22, "127.3"), mk("K5FFF", "Blanchard", 35.15, -97.66, 147.0, 147.6, "100.0")];
const extra = process.argv[3] ? a.fromHearham(JSON.parse(fs.readFileSync(process.argv[3]))) : [];
const r = a.packAtlas({ counties: fs.readFileSync(__dirname + "/../site/data/counties.bin"), reps: own.concat(extra), sats: sat, now: Date.UTC(2026, 11, 31) });
fs.writeFileSync(process.argv[2], r.data);
console.log(r.kept, "repeaters kept of", r.all, "-", r.data.length, "bytes");
