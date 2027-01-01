/* Channels: the radio's memory, Baofeng CPS .dat files and CHIRP .csv files. Frequencies are whole tens of hertz. */
"use strict";
const ZONES = 10, SLOTS = 100, NAME = 12;
const DCS = "023 025 026 031 032 036 043 047 051 053 054 065 071 072 073 074 114 115 116 122 125 131 132 134 143 145 152 155 156 162 165 172 174 205 212 223 225 226 243 244 245 246 251 252 255 261 263 265 266 271 274 306 311 315 325 331 332 343 346 351 356 364 365 371 411 412 413 423 431 432 445 446 452 454 455 462 464 465 466 503 506 516 523 526 532 546 565 606 612 624 627 631 632 645 654 662 664 703 712 723 731 732 734 743 754".split(" ");
const CTCSS = [670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273, 1318, 1365, 1413, 1462, 1514, 1567, 1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995, 2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541];
const POWERS = ["High", "Low", "Mid"];

const freqText = f => !f ? "" : (Math.floor(f / 1e5) + "." + String(f % 1e5).padStart(5, "0")).replace(/0{1,2}$/, "");
function freqOf(s) {                      /* 0 = empty, NaN = not a frequency */
  s = String(s).trim();
  if (!s) return 0;
  if (!/^\d{1,4}(\.\d{0,6})?$/.test(s)) return NaN;
  return Math.round(parseFloat(s) * 1e5);
}
const canHear = f => (f >= 6500000 && f < 10800000) || (f >= 10800000 && f <= 17400000) || (f >= 20000000 && f <= 26000000) || (f >= 35000000 && f <= 52000000);
const canSend = f => (f >= 13600000 && f < 17400000) || (f >= 22000000 && f < 26000000) || (f >= 40000000 && f < 48000000);
const alwaysListen = f => (f >= 16239000 && f <= 16256000) || (f >= 24290000 && f <= 24310000);

const toneText = t => !t ? "" : t >= 600 ? (t / 10).toFixed(1) : t <= 210 ? "D" + DCS[(t - 1) % 105] + (t > 105 ? "I" : "N") : "";
function toneOf(s) {                      /* 0 = none, NaN = not a tone */
  s = String(s).trim().toUpperCase();
  if (!s || s === "OFF" || s === "NONE") return 0;
  const m = s.match(/^D?(\d{3})([NIR]?)$/);
  if (m && (s[0] === "D" || m[2])) { const i = DCS.indexOf(m[1]); return i < 0 ? NaN : i + 1 + (m[2] === "I" || m[2] === "R" ? 105 : 0); }
  const v = Math.round(parseFloat(s) * 10);
  return /^\d{2,3}(\.\d)?$/.test(s) && v >= 600 && v <= 2600 ? v : NaN;
}
const cleanName = s => String(s || "").toUpperCase().replace(/[^\x20-\x7E]/g, "?").slice(0, NAME).trimEnd();

function unbcd(b, o) {
  let v = 0;
  for (let i = 3; i >= 0; i--) { const h = b[o + i] >> 4, l = b[o + i] & 15; if (h > 9 || l > 9) return 0; v = v * 100 + h * 10 + l; }
  return v;
}
function bcd(f, b, o) { for (let i = 0; i < 4; i++) { b[o + i] = (Math.floor(f / 10) % 10) << 4 | f % 10; f = Math.floor(f / 100); } }

const newChannel = (o = {}) => ({ name: "", rx: 0, tx: 0, rt: 0, tt: 0, power: 0, narrow: false, scan: true, busy: false, ...o });

function fromBytes(b) {
  const rx = b[0] === 255 ? 0 : unbcd(b, 0), word = o => { const v = b[o] | b[o + 1] << 8; return v >= 600 && v <= 2600 || v >= 1 && v <= 210 ? v : 0; };
  if (rx < 1800000 || rx > 66000000) return null;
  let name = "";
  for (let i = 20; i < 32 && b[i] && b[i] !== 255; i++) name += String.fromCharCode(b[i]);
  return newChannel({ name: name.trimEnd(), rx, tx: b[4] === 255 ? 0 : unbcd(b, 4), rt: word(8), tt: word(10), power: Math.min(b[14] & 3, 2), narrow: !!(b[15] & 0x40), scan: !!(b[15] & 4), busy: !!(b[15] & 8) });
}
const sameChannel = (a, b) => !a && !b || !!a && !!b && Object.keys(a).every(k => a[k] === b[k]);

function toBytes(c, old) {                /* anything this editor doesn't show keeps the value it had in the radio */
  if (!c) return fromBytes(old) ? new Uint8Array(32).fill(255) : old.slice();
  const was = fromBytes(old);
  if (was && sameChannel(was, c)) return old.slice();
  const b = was ? old.slice() : new Uint8Array(32);
  bcd(c.rx, b, 0);
  if (c.tx) bcd(c.tx, b, 4); else b.fill(255, 4, 8);
  b[8] = c.rt & 255; b[9] = c.rt >> 8; b[10] = c.tt & 255; b[11] = c.tt >> 8;
  b[14] = b[14] & 0xFC | c.power;
  b[15] = b[15] & ~0x4C | (c.narrow ? 0x40 : 0) | (c.scan ? 4 : 0) | (c.busy ? 8 : 0);
  b.fill(0, 20);
  for (let i = 0; i < c.name.length && i < NAME; i++) b[20 + i] = c.name.charCodeAt(i);
  return b;
}

const emptyPlug = () => Array.from({ length: ZONES }, (_, i) => ({ name: "ZONE " + (i + 1), ch: new Array(SLOTS).fill(null) }));
const rangeAt = (ranges, a) => ranges.find(r => a >= r.start && a < r.start + r.data.length);

function plugFrom(ranges) {
  const m = rangeAt(ranges, 0).data, z = rangeAt(ranges, 0xA200);
  return Array.from({ length: ZONES }, (_, i) => {
    let name = "";
    for (let o = 0xA200 - z.start + i * 16, k = 0; k < NAME && z.data[o + k] && z.data[o + k] !== 255; k++) name += String.fromCharCode(z.data[o + k]);
    return { name: name.trimEnd() || "ZONE " + (i + 1), ch: Array.from({ length: SLOTS }, (_, k) => fromBytes(m.subarray((i * SLOTS + k) * 32, (i * SLOTS + k) * 32 + 32))) };
  });
}

function plugInto(plug, ranges) {         /* a copy of the radio's memory with these channels in it */
  const out = ranges.map(r => ({ start: r.start, data: r.data.slice() })), m = rangeAt(out, 0).data, z = rangeAt(out, 0xA200), had = plugFrom(ranges);
  plug.forEach((zone, i) => {
    zone.ch.forEach((c, k) => { const o = (i * SLOTS + k) * 32; m.set(toBytes(c, m.slice(o, o + 32)), o); });
    if (zone.name === had[i].name) return;
    const o = 0xA200 - z.start + i * 16;
    z.data.fill(0, o, o + 16);
    for (let k = 0; k < zone.name.length && k < NAME; k++) z.data[o + k] = zone.name.charCodeAt(k);
  });
  return out;
}

/* What would stop a channel from working, or null. */
function problem(c) {
  if (Number.isNaN(c.rx) || !c.rx) return "Enter a receive frequency";
  if (!canHear(c.rx)) return "The radio can't receive on " + freqText(c.rx);
  if (Number.isNaN(c.tx)) return "The transmit frequency isn't a number";
  if (Number.isNaN(c.rt) || Number.isNaN(c.tt)) return "That isn't a tone the radio has";
  return null;
}
const listenOnly = c => !c.tx || !canSend(c.tx) || alwaysListen(c.tx) || (c.rx >= 10800000 && c.rx < 13600000);

/* ---- Baofeng's CPS .dat: Microsoft's BinaryFormatter, read as plain data ---- */

function readDat(d) {
  const v = new DataView(d.buffer, d.byteOffset, d.length), cls = {}, obj = {}, utf = new TextDecoder();
  let p = 0, root;
  const u8 = () => { if (p >= d.length) throw new Error("cut short"); return d[p++]; };
  const i32 = () => { const x = v.getInt32(p, true); p += 4; return x; };
  const str = () => { let n = 0, s = 0, b; do { b = u8(); n |= (b & 127) << s; s += 7; } while (b > 127); if (n < 0 || p + n > d.length) throw new Error("cut short"); const t = utf.decode(d.subarray(p, p + n)); p += n; return t; };
  const size = { 1: 1, 2: 1, 6: 8, 7: 2, 8: 4, 9: 8, 10: 1, 11: 4, 12: 8, 13: 8, 14: 2, 15: 4, 16: 8 };
  const prim = t => {
    if (t === 5 || t === 18) return str();
    if (t === 3) { const b = d[p], n = b < 128 ? 1 : b < 224 ? 2 : 3, s = utf.decode(d.subarray(p, p + n)); p += n; return s; }
    if (!size[t]) throw new Error("unknown value");
    const x = t === 1 ? !!d[p] : t === 2 ? d[p] : t === 8 ? v.getInt32(p, true) : t === 7 ? v.getInt16(p, true) : t === 14 ? v.getUint16(p, true) : t === 15 ? v.getUint32(p, true) : t === 6 ? v.getFloat64(p, true) : t === 10 ? v.getInt8(p) : t === 11 ? v.getFloat32(p, true) : 0;
    p += size[t];
    return x;
  };
  const extra = x => x === 0 || x === 7 ? u8() : x === 3 ? str() : x === 4 ? (str(), i32()) : null;
  const fill = (c, o) => { c.m.forEach((m, i) => { o[m] = c.t[i][0] === 0 ? prim(c.t[i][1]) : rec(); }); return o; };
  const arr = (n, b, e, a) => {
    if (n < 0 || n > 1e6) throw new Error("too long");
    while (a.length < n) { if (b === 0) { a.push(prim(e)); continue; } const x = rec(); if (x && x.nulls) for (let i = 0; i < x.nulls; i++) a.push(null); else a.push(x); }
    return a;
  };
  function rec() {
    const t = u8();
    if (t === 0) { root = i32(); p += 12; return { head: 1 }; }
    if (t === 12) { i32(); str(); return rec(); }
    if (t === 4 || t === 5) {
      const i = i32(), n = str(), m = Array.from({ length: i32() }, str), k = m.map(u8), c = { n, m, t: k.map(x => [x, extra(x)]) };
      if (t === 5) i32();
      cls[i] = c;
      return fill(c, obj[i] = Object.create(null));
    }
    if (t === 1) { const i = i32(), c = cls[i32()]; if (!c) throw new Error("unknown kind"); cls[i] = c; return fill(c, obj[i] = Object.create(null)); }
    if (t === 6) { const i = i32(); return obj[i] = str(); }
    if (t === 8) return prim(u8());
    if (t === 9) return { ref: i32() };
    if (t === 10) return null;
    if (t === 13) return { nulls: u8() };
    if (t === 14) return { nulls: i32() };
    if (t === 11) return { end: 1 };
    if (t === 7) {
      const i = i32(), k = u8(), r = i32(), L = Array.from({ length: r }, i32);
      if (k > 2) for (let j = 0; j < r; j++) i32();
      const b = u8(), e = extra(b);
      return arr(L.reduce((x, y) => x * y, 1), b, e, obj[i] = []);
    }
    if (t === 15 || t === 16 || t === 17) { const i = i32(), n = i32(); return arr(n, t === 15 ? 0 : 2, t === 15 ? u8() : null, obj[i] = []); }
    throw new Error("unknown record");
  }
  while (p < d.length) { const x = rec(); if (x && x.end) break; }
  const at = x => { while (x && typeof x === "object" && "ref" in x) x = obj[x.ref]; return x; };
  const data = at({ ref: root }), lists = at(data && data.channelList), names = at(data && data.areaName);
  if (!Array.isArray(lists)) throw new Error("no channel list");
  const plug = emptyPlug();
  lists.slice(0, ZONES).forEach((l, z) => {
    if (Array.isArray(names) && at(names[z])) plug[z].name = cleanName(at(names[z]));
    (at(l) || []).slice(0, SLOTS).forEach((x, i) => {
      const c = at(x), g = k => at(c[k]);
      if (!c || !g("rxFreq")) return;
      const rx = freqOf(g("rxFreq"));
      if (!rx) return;
      plug[z].ch[i] = newChannel({ name: cleanName(g("name")), rx, tx: freqOf(g("txFreq") || "") || 0, rt: toneOf(g("strRxCtsDcs") || "") || 0, tt: toneOf(g("strTxCtsDcs") || "") || 0,
        power: Math.min(g("txPower") || 0, 2), narrow: !!g("bandwide"), scan: !!g("scanAdd"), busy: !!g("busyLock") });
    });
  });
  return plug;
}

/* ---- CHIRP .csv ---- */

const COLS = ["Location", "Name", "Frequency", "Duplex", "Offset", "Tone", "rToneFreq", "cToneFreq", "DtcsCode", "DtcsPolarity", "RxDtcsCode", "CrossMode", "Mode", "TStep", "Skip", "Power", "Comment"];
const kind = t => !t ? "" : t >= 600 ? "Tone" : "DTCS";
const dcsCode = t => t && t < 600 ? DCS[(t - 1) % 105] : "023";

function toCsv(plug) {
  const rows = [COLS.join(",")], q = s => /[",]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
  plug.forEach((z, zi) => z.ch.forEach((c, i) => {
    if (!c) return;
    const d = c.tx - c.rx, dup = !c.tx ? "off" : !d ? "" : Math.abs(d) <= 7000000 && canSend(c.rx) ? d > 0 ? "+" : "-" : "split";
    const mode = !c.rt && !c.tt ? "" : c.tt >= 600 && !c.rt ? "Tone" : c.tt >= 600 && c.rt === c.tt ? "TSQL" : c.tt && c.tt < 600 && c.rt === c.tt ? "DTCS" : "Cross";
    const pol = t => t > 105 && t < 600 ? "R" : "N";
    rows.push([zi * SLOTS + i, q(c.name), (c.rx / 1e5).toFixed(6), dup, ((dup === "split" ? c.tx : Math.abs(c.tx && d)) / 1e5).toFixed(6), mode, (c.tt >= 600 ? c.tt / 10 : 88.5).toFixed(1), (c.rt >= 600 ? c.rt / 10 : 88.5).toFixed(1),
      dcsCode(c.tt), pol(c.tt) + pol(c.rt), dcsCode(c.rt), mode === "Cross" ? kind(c.tt) + "->" + kind(c.rt) : "Tone->Tone", c.rx >= 10800000 && c.rx < 13600000 ? "AM" : c.narrow ? "NFM" : "FM", "5.00", c.scan ? "" : "S", POWERS[c.power], q(z.name)].join(","));
  }));
  return rows.join("\r\n") + "\r\n";
}

function csvRows(s) {
  const out = [[]];
  let f = "", quoted = false;
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    if (quoted) { if (c === '"' && s[i + 1] === '"') { f += c; i++; } else if (c === '"') quoted = false; else f += c; }
    else if (c === '"') quoted = true;
    else if (c === ",") { out[out.length - 1].push(f); f = ""; }
    else if (c === "\n") { out[out.length - 1].push(f); f = ""; out.push([]); }
    else if (c !== "\r") f += c;
  }
  out[out.length - 1].push(f);
  return out.filter(r => r.length > 1);
}

function readCsv(s) {
  const [head, ...rows] = csvRows(s.replace(/^\uFEFF/, "")), at = {};
  (head || []).forEach((h, i) => { at[h.trim().toLowerCase()] = i; });
  if (!("frequency" in at) || !("name" in at)) throw new Error("That isn't a CHIRP CSV file: it has no Name and Frequency columns.");
  const plug = emptyPlug();
  let n = 0, skipped = 0;
  for (const r of rows) {
    const g = k => (r[at[k]] || "").trim(), rx = freqOf(g("frequency")), loc = "location" in at && /^\d+$/.test(g("location")) ? +g("location") : n;
    n = loc + 1;
    if (!rx || loc >= ZONES * SLOTS) { skipped++; continue; }
    const off = freqOf(g("offset")) || 0, dup = g("duplex"), dc = (k, p) => toneOf("D" + (g(k) || "023").padStart(3, "0") + (g("dtcspolarity")[p] === "R" ? "I" : "N")) || 0, rt = toneOf(g("rtonefreq")) || 0, ct = toneOf(g("ctonefreq")) || 0;
    const m = g("tone"), x = m === "Cross" ? (g("crossmode") || "Tone->Tone").split("->") : { Tone: ["Tone", ""], TSQL: ["TSQL", "Tone"], DTCS: ["DTCS", "DTCS"], "DTCS-R": ["", "DTCS"], "TSQL-R": ["", "Tone"] }[m] || ["", ""];
    const p = g("power").toLowerCase(), z = Math.floor(loc / SLOTS);
    plug[z].ch[loc % SLOTS] = newChannel({ name: cleanName(g("name")), rx, tx: dup === "off" ? 0 : dup === "split" ? off : dup === "+" ? rx + off : dup === "-" ? rx - off : rx,
      tt: x[0] === "TSQL" ? ct : x[0] === "Tone" ? rt : x[0] === "DTCS" ? dc("dtcscode", 0) : 0,
      rt: x[1] === "Tone" ? ct : x[1] === "DTCS" ? (m === "DTCS" ? dc("dtcscode", 1) : dc("rxdtcscode", 1)) : 0,
      power: p[0] === "l" || parseFloat(p) <= 1 ? 1 : p[0] === "m" ? 2 : 0, narrow: g("mode").toUpperCase() === "NFM", scan: g("skip") !== "S" });
  }
  return { plug, skipped };
}


/* ---- this site's own file ---- */

const pack = (p, ranges, id) => ({ format: "kraken-channels-1", model: id, zones: p.map(z => ({ name: z.name, channels: z.ch.map((c, i) => c && { slot: i, ...c, rt: toneText(c.rt), tt: toneText(c.tt) }).filter(Boolean) })), memory: ranges ? ranges.map(r => ({ start: r.start, data: btoa(Array.from(r.data, b => String.fromCharCode(b)).join("")) })) : undefined });
function unpack(o) {
  if (o.format !== "kraken-channels-1" || !Array.isArray(o.zones)) throw new Error("That file isn't from this page.");
  const p = emptyPlug();
  o.zones.slice(0, 10).forEach((z, i) => {
    p[i].name = cleanName(z.name) || p[i].name;
    for (const c of z.channels || []) if (c.slot >= 0 && c.slot < 100) p[i].ch[c.slot] = newChannel({ name: cleanName(c.name), rx: +c.rx || 0, tx: +c.tx || 0, rt: toneOf(c.rt) || 0, tt: toneOf(c.tt) || 0, power: [0, 1, 2].includes(c.power) ? c.power : 0, narrow: !!c.narrow, scan: !!c.scan, busy: !!c.busy });
  });
  return p;
}

if (typeof module !== "undefined") module.exports = { fromBytes, toBytes, plugFrom, plugInto, readDat, toCsv, readCsv, freqOf, freqText, toneOf, toneText, emptyPlug, newChannel, listenOnly, problem, sameChannel, pack, unpack, DCS };
