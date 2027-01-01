/* Satellite orbits: reads two-line elements and works out the constants the radio needs to follow one by itself.
 * The equations are SGP4's, from Spacetrack Report No. 3 and "Revisiting Spacetrack Report #3" (Vallado and others, 2006). */
"use strict";
const TAU = 2 * Math.PI, RAD = Math.PI / 180;
const WGS72 = { re: 6378.135, ke: 0.0743669161331734, j2: 0.001082616, j3: -0.00000253881, j4: -0.00000165597 };
/* FM birds a handheld can work, with the frequencies AMSAT lists. "arm" is a tone that wakes SO-50's timer. */
const BIRDS = [
  { id: 27607, name: "SO-50", rx: 436795000, tx: 145850000, tone: 670, arm: 744 }, { id: 25544, name: "ISS", rx: 437800000, tx: 145990000, tone: 670 },
  { id: 61781, name: "AO-123", rx: 435400000, tx: 145850000, tone: 670 }, { id: 43678, name: "PO-101", rx: 145900000, tx: 437500000, tone: 1413 }];

function readTle(text) {                  /* {id: {epoch (ms), i, node, e, argp, m, n, bstar}} */
  const out = {}, lines = text.split(/\r?\n/).map(s => s.trimEnd());
  const good = l => { let s = 0; for (const c of l.slice(0, 68)) s += c >= "0" && c <= "9" ? +c : c === "-" ? 1 : 0; return s % 10 === +l[68]; };
  for (let k = 0; k + 1 < lines.length; k++) {
    const a = lines[k], b = lines[k + 1];
    if (a[0] !== "1" || b[0] !== "2" || a.length < 69 || b.length < 69 || a.slice(2, 7) !== b.slice(2, 7) || !good(a) || !good(b)) continue;
    const y = +a.slice(18, 20), d = +a.slice(20, 32), exp = s => +(s[0] === "-" ? "-" : "") * 0 || (s[0] === "-" ? -1 : 1) * +("0." + s.slice(1, 6).trim()) * 10 ** +s.slice(6, 8);
    out[+a.slice(2, 7)] = { epoch: Date.UTC(y < 57 ? 2000 + y : 1900 + y, 0, 1) + (d - 1) * 86400000, bstar: exp(a.slice(53, 61)), i: +b.slice(8, 16) * RAD, node: +b.slice(17, 25) * RAD,
      e: +("0." + b.slice(26, 33)), argp: +b.slice(34, 42) * RAD, m: +b.slice(43, 51) * RAD, n: +b.slice(52, 63) * TAU / 1440 };
  }
  return out;
}

function constants(t, g = WGS72) {
  const { ke, j2, j3, j4, re } = g, e = t.e, c = Math.cos(t.i), s = Math.sin(t.i), c2 = c * c, b2 = 1 - e * e, b = Math.sqrt(b2), k6 = 3 * c2 - 1;
  const a1 = (ke / t.n) ** (2 / 3), p0 = .75 * j2 * k6 / b2 ** 1.5, d1 = p0 / a1 ** 2, a2 = a1 * (1 - d1 * d1 - d1 * (1 / 3 + 134 * d1 * d1 / 81)), n = t.n / (1 + p0 / a2 ** 2), a = (ke / n) ** (2 / 3);
  const hp = (a * (1 - e) - 1) * re, q = hp < 98 ? 20 : hp < 156 ? hp - 78 : 78, ss = q / re + 1, q4 = ((120 - q) / re) ** 4, xi = 1 / (a - ss), eta = a * e * xi, y2 = eta * eta, psi = Math.abs(1 - y2);
  const k = q4 * xi ** 4 / psi ** 3.5, x = 1 / (a * b2) ** 2, p11 = 1.5 * j2 * x * n, p12 = .5 * p11 * j2 * x, p13 = -.46875 * j4 * x * x * n;
  const c1 = t.bstar * k * n * (a * (1 + 1.5 * y2 + e * eta * (4 + y2)) + .375 * j2 * xi / psi * k6 * (8 + 3 * y2 * (8 + y2)));
  const o = { n, a, b, k6, c1, eta, xi, ss, high: hp >= 220 };
  o.node = -p11 * c + (.5 * p12 * (4 - 19 * c2) + 2 * p13 * (3 - 7 * c2)) * c;
  o.argp = -.5 * p11 * (1 - 5 * c2) + .0625 * p12 * (7 - 114 * c2 + 395 * c2 * c2) + p13 * (3 - 36 * c2 + 49 * c2 * c2);
  o.m = n + .5 * p11 * b * k6 + .0625 * p12 * b * (13 - 78 * c2 + 137 * c2 * c2);
  o.c4 = t.bstar * 2 * n * k * a * b2 * (eta * (2 + .5 * y2) + e * (.5 + 2 * y2) - j2 * xi / (a * psi) * (-3 * k6 * (1 - 2 * e * eta + y2 * (1.5 - .5 * e * eta)) + .75 * (1 - c2) * (2 * y2 - e * eta * (1 + y2)) * Math.cos(2 * t.argp)));
  o.k0 = -3.5 * b2 * p11 * c * c1;
  o.ay = -.5 * j3 / j2 * s; o.xl = -.25 * j3 / j2 * s * (3 + 5 * c) / Math.max(1 + c, 1.5e-12);
  o.d2 = 4 * a * xi * c1 * c1; const p = o.d2 * xi * c1 / 3; o.d3 = (17 * a + ss) * p; o.d4 = .5 * p * a * xi * (221 * a + 31 * ss) * c1;
  o.c5 = 2 * t.bstar * k * psi ** 3.5 / psi ** 3.5 * a * b2 * (1 + 2.75 * (y2 + eta * e) + eta * e * y2);
  o.t3 = o.d2 + 2 * c1 * c1; o.t4 = .25 * (3 * o.d3 + c1 * (12 * o.d2 + 10 * c1 * c1)); o.t5 = .2 * (3 * o.d4 + 12 * c1 * o.d3 + 6 * o.d2 ** 2 + 15 * c1 * c1 * (2 * o.d2 + c1 * c1));
  o.om = e > 1e-4 ? t.bstar * -2 * q4 * xi ** 5 * (j3 / j2) * n * s / e * Math.cos(t.argp) : 0;
  o.xm = e > 1e-4 ? -2 / 3 * q4 * xi ** 4 * t.bstar / (e * eta) : 0;
  return o;
}

/* Position in km, for checking the radio's own sums. t = minutes since the elements. */
function sgp4(el, t, g = WGS72) {
  const o = constants(el, g), { ke, j2, re } = g;
  let w = el.argp + o.argp * t, m = el.m + o.m * t, a, e, tl;
  const node = el.node + o.node * t + o.k0 * t * t;
  if (o.high) {
    const d = o.xm * ((1 + o.eta * Math.cos(m)) ** 3 - (1 + o.eta * Math.cos(el.m)) ** 3) + o.om * t;
    m += d; w -= d;
    a = o.a * (1 - o.c1 * t - o.d2 * t ** 2 - o.d3 * t ** 3 - o.d4 * t ** 4) ** 2; e = el.e - o.c4 * t - o.c5 * (Math.sin(m) - Math.sin(el.m)) ; tl = 1.5 * o.c1 * t * t + o.t3 * t ** 3 + o.t4 * t ** 4 + o.t5 * t ** 5;
  } else { a = o.a * (1 - o.c1 * t) ** 2; e = el.e - o.c4 * t; tl = 1.5 * o.c1 * t * t; }
  e = Math.max(e, 1e-6);
  const p = a * (1 - e * e), axn = e * Math.cos(w), ayn = e * Math.sin(w) + o.ay / p, u = (m + o.n * tl + w + o.xl / p * axn) % TAU;
  let E = u;
  for (let i = 0; i < 20; i++) E += (u - ayn * Math.cos(E) + axn * Math.sin(E) - E) / (1 - axn * Math.cos(E) - ayn * Math.sin(E));
  const sE = Math.sin(E), cE = Math.cos(E), l2 = axn * axn + ayn * ayn, pl = a * (1 - l2), es = axn * sE - ayn * cE, r = a * (1 - axn * cE - ayn * sE), b = Math.sqrt(1 - l2);
  const su = a / r * (sE - ayn - axn * es / (1 + b)), cu = a / r * (cE - axn + ayn * es / (1 + b)), U = Math.atan2(su, cu), s2 = 2 * su * cu, c2u = 1 - 2 * su * su;
  const c = Math.cos(el.i), s = Math.sin(el.i), h = .5 * j2 / pl, h2 = h / pl, rk = r * (1 - 1.5 * h2 * b * (3 * c * c - 1)) + .5 * h * s * s * c2u, uk = U - .25 * h2 * (7 * c * c - 1) * s2;
  const nk = node + 1.5 * h2 * c * s2, ik = el.i + 1.5 * h2 * c * s * c2u, x = Math.cos(uk), y = Math.sin(uk);
  return [rk * (x * Math.cos(nk) - y * Math.cos(ik) * Math.sin(nk)) * re, rk * (x * Math.sin(nk) + y * Math.cos(ik) * Math.cos(nk)) * re, rk * y * Math.sin(ik) * re];
}

/* 96 bytes for the radio: see src/orbit.h. Returns null for an orbit it can't follow (too high or too stretched). */
function satRecord(bird, t, g = WGS72) {
  const o = constants(t, g), c = Math.cos(t.i), s = Math.sin(t.i), p = o.a * (1 - t.e * t.e), h = .5 * g.j2 / p, h2 = h / p;
  if (o.a > 1.6 || t.e > .05 || (o.a * (1 - t.e) - 1) * g.re < 150) return null;
  const d = new Uint8Array(96), v = new DataView(d.buffer), T = 2 ** 32 / TAU, turn = x => Number(BigInt.asUintN(32, BigInt(Math.round((x % TAU) * T)))), per = T / 60;      /* radians to turns; a minute to seconds */
  const sec = Math.round((t.epoch - Date.UTC(2000, 0, 1)) / 1000), dt = (sec * 1000 + Date.UTC(2000, 0, 1) - t.epoch) / 60000;
  for (let i = 0; i < 8 && i < bird.name.length; i++) d[i] = bird.name.charCodeAt(i);
  v.setUint32(8, bird.rx / 10, true); v.setUint32(12, bird.tx / 10, true); v.setUint16(16, bird.tone || 0, true); v.setUint16(18, bird.arm || 0, true); v.setUint32(20, sec, true);
  v.setUint32(24, turn(t.m + o.m * dt), true); v.setUint32(28, Math.round(o.m * per * 4096), true); v.setInt32(32, Math.round(1.5 * o.c1 * o.n * T / 3600 * 2 ** 20 * 4096), true);
  v.setUint32(36, turn(t.argp + o.argp * dt), true); v.setInt32(40, Math.round(o.argp * per * 2 ** 19), true); v.setUint32(44, turn(t.node + o.node * dt), true); v.setInt32(48, Math.round(o.node * per * 2 ** 19), true);
  v.setUint32(52, turn(t.i), true); v.setInt32(56, Math.round(t.e * 2 ** 30), true); v.setInt32(60, Math.round(o.a * 2 ** 28), true);
  v.setInt32(64, Math.round(o.ay / p * 2 ** 30), true); v.setInt32(68, Math.round(o.xl / p * T), true);
  v.setInt32(72, Math.round(1.5 * h2 * (3 * c * c - 1) * 2 ** 30), true); v.setInt32(76, Math.round(.5 * h * s * s * 2 ** 28), true);
  v.setInt32(80, Math.round(.25 * h2 * (7 * c * c - 1) * T), true); v.setInt32(84, Math.round(1.5 * h2 * c * s * T), true); v.setInt32(88, Math.round(1.5 * h2 * c * T), true);
  return d;
}

function satRecords(text) {
  const t = readTle(text), out = [];
  for (const b of BIRDS) if (t[b.id]) { const r = satRecord(b, t[b.id]); if (r) out.push({ name: b.name, epoch: t[b.id].epoch, data: r }); }
  return out;
}

/* The sample orbits, as if they were measured an hour ago: for the emulator and the pictures. */
function sampleSats(now, text = KRAKEN.sampleOrbits) {
  const t = readTle(text);
  return BIRDS.filter(b => t[b.id]).map(b => satRecord(b, { ...t[b.id], epoch: now - 36e5 }));
}

if (typeof module !== "undefined") module.exports = { sampleSats, BIRDS, readTle, constants, sgp4, satRecord, satRecords };
