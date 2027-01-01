/* node sim/orbit_make.js: records from the sample orbits, and where full SGP4 puts each one over fifteen days, for sim/orbit.c */
"use strict";
const fs = require("fs"), o = require("../site/orbit.js"), text = fs.readFileSync(__dirname + "/../site/sample-orbits.txt", "utf8"), t = o.readTle(text), day0 = Date.UTC(2000, 0, 1), rows = [];
const recs = o.satRecords(text);
fs.writeFileSync("build/sim/sats.bin", Buffer.concat(recs.map(r => Buffer.from(r.data))));
recs.forEach((r, i) => {
  const e = t[o.BIRDS.find(b => b.name === r.name).id];
  for (let h = 0; h < 360; h += 0.37) {
    const s = Math.round((e.epoch - day0) / 1000 + h * 3600), p = o.sgp4(e, (s * 1000 + day0 - e.epoch) / 60000), d = s / 86400 - .5, g = (280.46061837 + 360.98564736629 * d) % 360 * Math.PI / 180;
    rows.push([i, s, p[0] * Math.cos(g) + p[1] * Math.sin(g), p[1] * Math.cos(g) - p[0] * Math.sin(g), p[2]].join(" "));
  }
});
fs.writeFileSync("build/sim/sats.txt", rows.join("\n") + "\n");
console.log(recs.length, "satellites,", rows.length, "positions");
