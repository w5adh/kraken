/* Everything the radio can look up by itself, packed for the free part of its memory chip (0x14C000 to 0x1FE000).
 *
 *   0  "KRAKATL1"   8 day made, since 2000 (2)   10 counties (2)   12 where they are (4)   16 repeaters (2)   18 satellites (2)
 *  20  where the repeaters are (4)   24 where the satellites are (4)   32 length (4)        places count from the start; low byte first
 *  28  where the places are (4)   36 how many (1), 32 bytes each: name (12), latitude, longitude (4 each); only on a radio without GPS
 *  64  counties: 16 bytes each, by number: number (4), least x, y and most x, y (2 each), where its name and outline are (4)
 *      then the names and outlines; an outline is a number of points, the first point, and steps of a byte each (80 00 = two bytes each)
 *  satellites: 96 bytes each (orbit.js)   repeaters: 32 bytes each, from south to north */
"use strict";
const ATLAS_AT = 0x14C000, ATLAS_MAX = 0x1FE000 - 0x14C000;      /* the 4 KB after it hold the radio's callsign, group and broadcast stations */
const PLACE_ROOM = 8, ATLAS_SHORT = 0x1EE000 - 0x14C000;
const SAT_ROOM = 8;                       /* places always kept for satellites, so that new orbits can go in without moving anything */
const since2000 = d => Math.floor((d - Date.UTC(2000, 0, 1)) / 86400000);
const bands = f => f >= 144e6 && f < 148e6 || f >= 222e6 && f < 225e6 || f >= 420e6 && f < 450e6 || f >= 462e6 && f < 468e6;
const plainText = s => String(s || "").normalize("NFKD").replace(/[^ -~]/g, "").trim();
const miles = (a, b) => { const r = Math.PI / 180, c = Math.cos((a.lat + b.lat) / 2 * r), y = b.lat - a.lat, x = (b.lon - a.lon) * c; return Math.hypot(x, y) * 69.09; };

function toneNumber(s) {                  /* "100.0" or "D023N"; 0 = none or not one the radio has */
  const t = String(s || "").trim().toUpperCase().replace(/^(DCS|DPL|CTCSS|PL)\s*/, m => m[0] === "D" ? "D" : "").replace(/^D(\d{1,2})$/, (_, d) => "D" + d.padStart(3, "0")).replace(/(\.\d)0+$/, "$1").replace(/\.$/, ""), n = typeof toneOf === "function" ? toneOf(t) : require("./codeplug.js").toneOf(t);
  return n && !Number.isNaN(n) && n <= 2600 ? n : 0;
}

/* One clean entry, or null when it can't be used: {call, town, lat, lon, rx, tx (Hz), tone, rtone} */
function repeater(r) {
  const call = plainText(r.call).toUpperCase().split(/[ /(-]/)[0].slice(0, 6), town = plainText(r.town).split(",")[0].trim();
  if (!call || !Number.isFinite(r.lat) || !Number.isFinite(r.lon) || Math.abs(r.lat) > 90 || Math.abs(r.lon) > 180 || !(r.lat || r.lon) || !bands(r.rx)) return null;
  let step = Math.round((r.tx - r.rx) / 2500);
  if (!Number.isFinite(step) || Math.abs(step) > 32000 || !bands(r.rx + step * 2500)) step = 0;
  const short = town.length > 10 && town[10] !== " " && town.lastIndexOf(" ", 10) > 6 ? town.slice(0, town.lastIndexOf(" ", 10)) : town.slice(0, 10).trim();
  return { call, town: short, lat: r.lat, lon: r.lon, rx: Math.round(r.rx / 10), step, tone: toneNumber(r.tone), rtone: toneNumber(r.rtone) };
}

function fromHearham(list) {
  return list.map(r => {
    if (!+r.operational || (r.mode && !/(^|[^4])FM/i.test(String(r.mode).replace(/C4FM/ig, "")))) return null;
    return repeater({ call: r.callsign, town: r.city, lat: +r.latitude, lon: +r.longitude, rx: +r.frequency, tx: +r.frequency + (+r.offset || 0), tone: r.encode, rtone: r.decode });
  }).filter(Boolean);
}

function csvRows(s) {
  const rows = [[]];
  let f = "", q = false;
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    if (q) { if (c === '"') { if (s[i + 1] === '"') { f += c; i++; } else q = false; } else f += c; }
    else if (c === '"') q = true;
    else if (c === "," || c === "\n") { rows[rows.length - 1].push(f.trim()); f = ""; if (c === "\n") rows.push([]); }
    else if (c !== "\r") f += c;
  }
  rows[rows.length - 1].push(f.trim());
  return rows.filter(r => r.some(Boolean));
}

/* A list of your own. It needs columns for the callsign or name, the frequency in MHz, and latitude and longitude. */
function fromCsv(s) {
  const rows = csvRows(s.replace(/^\uFEFF/, "")), head = (rows.shift() || []).map(h => h.toLowerCase().replace(/[^a-z]/g, ""));
  const col = (...names) => { for (const n of names) { const i = head.findIndex(h => h === n); if (i >= 0) return i; } return -1; };
  const at = { call: col("callsign", "call", "name"), town: col("town", "city", "nearestcity", "location", "comment"), lat: col("lat", "latitude"), lon: col("lon", "long", "lng", "longitude"),
    rx: col("frequency", "outputfreq", "output", "outputfrequency", "rx", "downlink"), tx: col("inputfreq", "input", "inputfrequency", "tx", "uplink"), off: col("offset"), dup: col("duplex"),
    tone: col("uplinktone", "tone", "encode", "pl", "ctcss", "rtonefreq"), rtone: col("downlinktone", "decode") };
  const miss = ["call", "rx", "lat", "lon"].filter(k => at[k] < 0);
  if (miss.length) throw new Error("That list has no column for " + miss.map(k => ({ call: "the callsign", rx: "the frequency", lat: "latitude", lon: "longitude" })[k]).join(", ") + ".");
  return rows.map(r => {
    const g = k => at[k] < 0 ? "" : r[at[k]] || "", rx = Math.round(parseFloat(g("rx")) * 1e6), off = Math.round((parseFloat(g("off")) || 0) * 1e6);
    const tx = parseFloat(g("tx")) ? Math.round(parseFloat(g("tx")) * 1e6) : rx + (g("dup") === "-" ? -Math.abs(off) : off);
    return repeater({ call: g("call"), town: g("town"), lat: parseFloat(g("lat")), lon: parseFloat(g("lon")), rx, tx, tone: g("tone"), rtone: g("rtone") });
  }).filter(Boolean);
}

/* The same machine listed twice: same call and frequency, close together. */
function tidy(list) {
  const seen = new Set();
  return list.filter(r => { const k = [r.call, r.rx, Math.round(r.lat * 5), Math.round(r.lon * 5)].join(); return seen.has(k) ? false : seen.add(k); });
}

/* here = {lat, lon} or null. With a place, the closest ones are kept when not all fit. */
/* A radio without GPS also takes places: [{name, lat, lon}], up to 8, kept between the satellites and the repeaters. Its list ends sooner. */
function packAtlas({ counties, reps = [], sats = [], now = Date.now(), here = null, places = null }) {
  const at = 64 + counties.length, satAt = Math.ceil(at / 16) * 16, placeAt = satAt + SAT_ROOM * 96, repAt = placeAt + (places ? PLACE_ROOM * 32 : 0), room = Math.min(65535, Math.floor(((places ? ATLAS_SHORT : ATLAS_MAX) - repAt) / 32));
  let list = tidy(reps);
  const all = list.length;
  if (list.length > room) {
    const from = here || { lat: 39, lon: -98 };
    list = list.map(r => [miles(from, r), r]).sort((a, b) => a[0] - b[0]).slice(0, room).map(v => v[1]);
  }
  list.sort((a, b) => a.lat - b.lat);
  const d = new Uint8Array(repAt + list.length * 32), v = new DataView(d.buffer);
  const put = (o, s, n) => { for (let i = 0; i < n && i < s.length; i++) d[o + i] = s.charCodeAt(i); };
  const three = (o, x) => { d[o] = x; d[o + 1] = x >> 8; d[o + 2] = x >> 16; };
  put(0, "KRAKATL1", 8);
  v.setUint16(8, since2000(now), true); v.setUint16(10, new DataView(counties.buffer, counties.byteOffset).getUint32(12, true) / 16 - 4, true); v.setUint32(12, 64, true);
  v.setUint16(16, list.length, true); v.setUint16(18, Math.min(sats.length, SAT_ROOM), true); v.setUint32(20, repAt, true); v.setUint32(24, satAt, true); v.setUint32(32, d.length, true);
  if (places) {
    v.setUint32(28, placeAt, true); d[36] = Math.min(places.length, PLACE_ROOM);
    places.slice(0, PLACE_ROOM).forEach((p, i) => { const o = placeAt + i * 32; put(o, plainText(p.name), 12); v.setInt32(o + 12, Math.round(p.lat * 1e4), true); v.setInt32(o + 16, Math.round(p.lon * 1e4), true); });
  }
  d.set(counties, 64);
  sats.slice(0, SAT_ROOM).forEach((s, i) => d.set(s, satAt + i * 96));
  list.forEach((r, i) => {
    const o = repAt + i * 32;
    three(o, Math.round(r.lat * 10000)); three(o + 3, Math.round(r.lon * 10000));
    v.setUint32(o + 6, r.rx, true); v.setInt16(o + 10, r.step, true); v.setUint16(o + 12, r.tone, true); v.setUint16(o + 14, r.rtone, true);
    put(o + 16, r.call, 6); put(o + 22, r.town, 10);
  });
  return { data: d, kept: list.length, all, satAt, placeAt, repAt };
}

/* New orbits or places for a radio that already has the map: its first block, changed, and where the satellites and places are. Null = it must all
 * be sent. Without sats its own stay; places is for a radio without GPS. */
function freshOrbits(head, counties, sats, places = null) {
  const v = new DataView(head.buffer, head.byteOffset, 64), satAt = Math.ceil((64 + counties.length) / 16) * 16, placeAt = satAt + SAT_ROOM * 96, end = placeAt + (places ? PLACE_ROOM * 32 : 0);
  if (String.fromCharCode(...head.subarray(0, 8)) !== "KRAKATL1" || v.getUint32(24, true) !== satAt || v.getUint32(20, true) !== end) return null;
  const h = head.slice(0, 64), w = new DataView(h.buffer);
  if (sats) w.setUint16(18, Math.min(sats.length, SAT_ROOM), true);
  if (places) { w.setUint32(28, placeAt, true); h[36] = Math.min(places.length, PLACE_ROOM); }
  return { head: h, satAt, placeAt, end };
}

const gridOk = s => /^[A-R]{2}\d{2}([A-X]{2})?$/i.test(s);
/* "35.05, -97.94" or a grid square, EM15 or EM15aa; null = neither */
function placeOf(text) {
  const s = String(text || "").trim(), m = s.match(/^(-?\d{1,2}(?:\.\d+)?)\s*[, ]\s*(-?\d{1,3}(?:\.\d+)?)$/);
  if (m) { const lat = +m[1], lon = +m[2]; return Math.abs(lat) <= 90 && Math.abs(lon) <= 180 ? { lat, lon } : null; }
  if (!gridOk(s)) return null;
  const c = s.toUpperCase(), n = i => c.charCodeAt(i) - 65, six = c.length > 4;
  return { lat: n(1) * 10 + +c[3] + (six ? (n(5) + .5) / 24 : .5) - 90, lon: n(0) * 20 + c[2] * 2 + (six ? (n(4) + .5) / 12 : 1) - 180 };
}

if (typeof module !== "undefined") module.exports = { packAtlas, freshOrbits, placeOf, SAT_ROOM, PLACE_ROOM, fromHearham, fromCsv, repeater, tidy, miles, ATLAS_AT, ATLAS_MAX, since2000 };
