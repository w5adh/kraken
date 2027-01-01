// Places, repeaters and satellites for the emulated UV-K5 Plus: node sim/k5_make.js OUT
const fs = require("fs"), S = __dirname + "/../site/", { packAtlas } = require(S + "atlas.js"), { satRecords } = require(S + "orbit.js");
const reps = [];
for (let i = 0; i < 300; i++) reps.push({ call: "T" + i % 10 + "AB" + String.fromCharCode(65 + i % 26), town: ["Norman", "Moore", "Chickasha", "Purcell"][i % 4], lat: 34.2 + i * 7919 % 2000 / 1000, lon: -98.6 + i * 104729 % 2000 / 1000, rx: 14511000 + i * 2000 % 240000, step: -240, tone: 1000 + i % 3 * 413 % 500, rtone: 0 });
const a = packAtlas({ counties: fs.readFileSync(S + "data/counties.bin"), reps, sats: satRecords(fs.readFileSync(S + "sample-orbits.txt", "utf8")).map(x => x.data), now: Date.UTC(2027, 0, 1),
  places: [{ name: "Home", lat: 35.0526, lon: -97.9364 }, { name: "Lake", lat: 34.132, lon: -97.098 }, { name: "Chicago", lat: 41.8781, lon: -87.6298 }] });
fs.writeFileSync(process.argv[2], a.data);
console.log(a.kept, "repeaters,", a.data.length, "bytes");
