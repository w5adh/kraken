/* node site/counties.js OUTLINES.json  ->  site/data/counties.bin
 * The outlines are US Census Bureau ones as TopoJSON, from github.com/growella/us-counties-10m-topojson (ISC licence),
 * itself made from us-atlas. Already in the radio's own layout: see atlas.js. */
"use strict";
const fs = require("fs"), t = JSON.parse(fs.readFileSync(process.argv[2])), AT = 64;
const plain = s => s.normalize("NFKD").replace(/[^ -~]/g, "");
const list = Object.values(t.objects)[0].geometries.map(g => {
  const polys = g.type === "Polygon" ? [g.arcs] : g.type === "MultiPolygon" ? g.arcs : [];
  const rings = polys.flat().map(r => {
    const out = [];
    for (const k of r) {
      let x = 0, y = 0;
      const a = t.arcs[k < 0 ? ~k : k].map(([dx, dy]) => [x += dx, y += dy]);
      if (k < 0) a.reverse();
      out.push(...(out.length ? a.slice(1) : a));
    }
    return out;
  }).filter(r => r.length > 3);
  return { id: +g.id, name: plain(g.properties.name), rings };
});
["Fairfield", "Hartford", "Litchfield", "Middlesex", "New Haven", "New London", "Tolland", "Windham"]      /* NOAA still uses Connecticut's old ones */
  .forEach((name, i) => list.push({ id: 9001 + i * 2, name, rings: [] }));
list.sort((a, b) => a.id - b.id);
const blob = [], table = Buffer.alloc(list.length * 16);
list.forEach((c, i) => {
  const p = c.rings.flat(), o = i * 16, xs = p.map(v => v[0]), ys = p.map(v => v[1]);
  table.writeUInt32LE(c.id, o);
  [Math.min(...xs), Math.min(...ys), Math.max(...xs), Math.max(...ys)].forEach((v, k) => table.writeUInt16LE(p.length ? v : k < 2 ? 65535 : 0, o + 4 + k * 2));
  table.writeUInt32LE(AT + table.length + blob.length, o + 12);
  blob.push(c.name.length, ...Buffer.from(c.name));
  for (const r of c.rings) {
    blob.push(r.length & 255, r.length >> 8, r[0][0] & 255, r[0][0] >> 8, r[0][1] & 255, r[0][1] >> 8);
    for (let k = 1; k < r.length; k++) {
      const dx = r[k][0] - r[k - 1][0], dy = r[k][1] - r[k - 1][1];
      if (Math.abs(dx) < 128 && Math.abs(dy) < 128) blob.push(dx & 255, dy & 255);
      else blob.push(0x80, 0, dx & 255, dx >> 8 & 255, dy & 255, dy >> 8 & 255);
    }
  }
  blob.push(0, 0);
});
const out = Buffer.concat([table, Buffer.from(blob)]);
fs.writeFileSync(__dirname + "/data/counties.bin", out);
console.log(list.length, "counties,", out.length, "bytes");
