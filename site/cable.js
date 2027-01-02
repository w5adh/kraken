/* Talks to the radio over the programming cable. No page code here, so it can be tested on its own. */
"use strict";
const PAGE = 1024, APP_MAX = 0x1E000, FLASH = 0x20000;
const sleep = ms => new Promise(r => setTimeout(r, ms));
const ascii = s => Uint8Array.from(s, c => c.charCodeAt(0));
const join = (...a) => { const o = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let i = 0; for (const x of a) { o.set(x, i); i += x.length; } return o; };
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const u32 = (d, o) => (d[o] | d[o + 1] << 8 | d[o + 2] << 16 | d[o + 3] << 24) >>> 0;
const show = d => Array.from(d, b => b > 31 && b < 127 ? String.fromCharCode(b) : ".").join("");
const hex = d => Array.from(d, b => b.toString(16).padStart(2, "0")).join(" ");

function crc16(d) {
  let c = 0;
  for (const b of d) { c ^= b << 8; for (let i = 0; i < 8; i++) c = (c & 0x8000 ? c << 1 ^ 0x1021 : c << 1) & 0xFFFF; }
  return c;
}

class Cable {
  constructor(port, log) { this.port = port; this.log = log || (() => {}); this.buf = []; this.wake = null; this.error = null; }
  async open() {
    await this.port.open({ baudRate: 115200, bufferSize: 65536 });
    try { await this.port.setSignals({ dataTerminalReady: true, requestToSend: true }); } catch (e) { /* some cables have none */ }
    this.on = true;
    this.loop = this.pump();
  }
  async pump() {
    while (this.on && this.port.readable) {
      this.reader = this.port.readable.getReader();
      try {
        for (;;) {
          const { value, done } = await this.reader.read();
          if (done) break;
          for (const b of value) this.buf.push(b);
          if (this.wake) this.wake();
        }
      } catch (e) {                       /* the radio switching off can break one reader, not the port */
        if (e.name === "NetworkError") { this.error = e; this.on = false; }
      } finally { this.reader.releaseLock(); }
    }
    if (this.wake) this.wake();
  }
  async close() {
    this.on = false;
    try { await this.reader.cancel(); } catch (e) { /* already gone */ }
    await this.loop;
    try { await this.port.close(); } catch (e) { /* unplugged */ }
  }
  async write(d) {
    if (this.error) throw new Error("The cable was unplugged.");
    const w = this.port.writable.getWriter();
    try { await w.write(d); } finally { w.releaseLock(); }
  }
  async more(ms) {                        /* wait for new bytes, at most ms */
    let t;
    await Promise.race([new Promise(r => { this.wake = r; }), new Promise(r => { t = setTimeout(r, ms); })]);
    clearTimeout(t);
    this.wake = null;
    if (this.error) throw new Error("The cable was unplugged.");
  }
  async read(n, ms, gap) {                /* up to n bytes; stops early after gap ms of silence */
    const end = performance.now() + ms;
    while (this.buf.length < n) {
      const left = end - performance.now(), had = this.buf.length;
      if (left <= 0) break;
      await this.more(gap && had ? Math.min(gap, left) : left);
      if (gap && had && this.buf.length === had) break;
    }
    return Uint8Array.from(this.buf.splice(0, n));
  }
  async quiet(ms) { await sleep(ms); this.buf.length = 0; }
}

/* ---- the radio's own loader ---- */

function frame(cmd, arg, data = new Uint8Array(0)) {
  const body = join([cmd, arg, data.length >> 8, data.length & 255], data), c = crc16(body);
  return join([0xAA], body, [c >> 8, c & 255, 0xEF]);
}

function scramble(page, key) {
  const k = ascii(key);
  return page.map((b, i) => { const x = k[i % 4]; return b === 0 || b === 255 || b === x || b === (x ^ 255) ? b : b ^ x; });
}

function checkImage(img, max = APP_MAX) {
  if (!img.length || img.length > max) throw new Error("That file is the wrong size for this radio.");
  const sp = u32(img, 0), go = u32(img, 4), size = Math.ceil(img.length / PAGE) * PAGE;
  if (sp <= 0x20000000 || sp > 0x20010000 || !(go & 1) || go < 0x08001000 || go >= 0x08001000 + size)
    throw new Error("That file is not a program for this radio.");
}

function packages(img, max) {
  checkImage(img, max);
  const n = Math.ceil(img.length / PAGE), full = new Uint8Array(n * PAGE).fill(255), count = Math.max(n, 2), out = [];
  full.set(img);
  for (let i = 0; i < n; i++) {
    const p = full.slice(i * PAGE, (i + 1) * PAGE);
    out.push(i >= 2 && i < count - 2 && i % 3 ? scramble(p, i % 3 === 1 ? "KDHT" : "RBGI") : p);
  }
  return { count, pages: out };
}

async function reply(cable, sent, ms) {   /* [cmd, code] or null; skips an echo of what we sent */
  const end = performance.now() + ms;
  for (;;) {
    const b = cable.buf, at = b.indexOf(0xAA);
    if (at < 0) b.length = 0; else b.splice(0, at);
    if (b.length >= 8) {
      const n = b[3] << 8 | b[4];
      if (n > PAGE) { b.shift(); continue; }
      if (b.length >= n + 8) {
        const f = Uint8Array.from(b.slice(0, n + 8));
        if (f[n + 7] !== 0xEF || crc16(f.subarray(1, n + 5)) !== (f[n + 5] << 8 | f[n + 6])) { b.shift(); continue; }
        b.splice(0, n + 8);
        if (!same(f, sent)) return [f[1], f[2]];
        continue;
      }
    }
    const left = end - performance.now();
    if (left <= 0) return null;
    await cable.more(left);
  }
}

const WHY = { 0xE1: "it refused the message", 0xE2: "it lost count of the pages", 0xE3: "it could not store a page", 0xE5: "it was not expecting that step" };

async function tell(cable, cmd, arg, data) {
  const f = frame(cmd, arg, data);
  let last = "it stopped answering", lost = false;
  for (let t = 0; t < 5; t++) {
    cable.buf.length = 0;
    await cable.write(f);
    const r = await reply(cable, f, 2000);
    if (!r) { lost = true; continue; }
    if (r[0] === cmd && r[1] === 6) return;
    const code = WHY[r[0]] ? r[0] : r[1];                        /* loaders differ in where they put it */
    if (cmd === 3 && code === 0xE2 && lost) return;              /* the page was stored; its answer was lost */
    lost = code === 0xE1;
    last = WHY[code] || "it answered with code " + r[1].toString(16);
    if (code === 0xE3) break;
  }
  throw new Error("The radio's loader did not accept a step: " + last + ".");
}

/* Ask for update mode until the radio is switched on (or our own program restarts itself). */
async function catchLoader(cable, seconds, stop) {
  const f = frame(0x42, 0), g = frame(1, 0, ascii("BOOTLOADER")), end = performance.now() + seconds * 1000;
  for (let n = 1; performance.now() < end && !(stop && stop()); n++) {
    const q = n % 20 ? f : g;             /* now and then a plain greeting, for a loader that is already waiting */
    await cable.write(q);
    const r = await reply(cable, q, 50);
    if (r && (r[0] === 0x42 || r[0] === 1) && r[1] === 6) { await cable.quiet(60); return true; }
  }
  return false;
}

async function load(cable, img, progress, max) {
  const { count, pages } = packages(img, max);
  for (let t = 0; ; t++) {
    try {
      await tell(cable, 1, 0, ascii("BOOTLOADER"));
      await tell(cable, 4, 0, Uint8Array.of(count));
      for (let i = 0; i < pages.length; i++) {
        await tell(cable, 3, i, pages[i]);
        if (progress) progress((i + 1) / pages.length);
      }
      break;
    } catch (e) {
      if (t >= 2 || cable.error) throw e;
      cable.log("Starting the load again: " + e.message);
      await cable.quiet(300);
    }
  }
  await cable.write(frame(0x45, 0));      /* the radio restarts; its answer may not make it out */
}

/* ---- the programming-cable language Baofeng's firmware speaks, and Kraken too ---- */

function unlock(d) {                      /* its cable scramble, "CO 7"; the same function both ways */
  const k = ascii("CO 7");
  return d.map((b, i) => { const x = k[i % 4]; return x === 32 || b === 0 || b === 255 || b === x || b === (x ^ 255) ? b : b ^ x; });
}

/* Kraken up to 0.13.0 on the UV-17 Pro GPS misses bytes while it draws its screen. So it gets the greeting a letter at a time, and then a moment to draw. */
async function greet(cable, wait = 50) {
  await cable.quiet(wait);
  for (const b of ascii("PROGRAMCOLORPROU")) { await cable.write(Uint8Array.of(b)); await sleep(30); }
  if ((await cable.read(1, 1500))[0] !== 6) return false;
  await sleep(400);
  return true;
}

/* Without a greeting of its own, the radio is taken to run Kraken. */
async function identify(cable, greeting) {
  if (!greeting) { let ok = false; for (let t = 0; t < 3 && !ok; t++) ok = await greet(cable, 100); if (!ok) return null; }
  else {
    await cable.quiet(100);
    await cable.write(ascii(greeting));
    if ((await cable.read(1, 1500))[0] !== 6) return null;
  }
  await cable.write(ascii("F"));
  const info = await cable.read(16, 1500, 300);
  await cable.write(ascii("M"));
  const model = await cable.read(15, 1500, 300);
  await cable.write(Uint8Array.of(0x53, 0x45, 0x4E, 0x44, 0x21, 5, 13, 1, 1, 1, 4, 17, 8, 5, 13, 13, 1, 17, 15, 9, 18, 9, 16, 4, 0));
  await cable.read(1, 1500);
  return { info, model: show(model).replace(/[.\s]+$/, "") };
}

const CHANNELS = [[0, 0x8040], [0x9000, 0x40], [0xA000, 0x2C0], [0xD000, 0x40]];
const SETTINGS = [...CHANNELS, [0xF000, 0x280]];     /* the last one is factory calibration: read, never written */

async function readBlock(cable, a) {
  const q = Uint8Array.of(0x52, a >> 8, a & 255, 64);
  for (let t = 0; t < 3; t++) {
    cable.buf.length = 0;
    await cable.write(q);
    const g = await cable.read(68, 1500);
    if (g.length === 68 && g[1] === q[1] && g[2] === q[2] && g[3] === 64) return a >= 0xF000 ? g.slice(4) : unlock(g.slice(4));
  }
  throw new Error("The radio stopped answering at address " + a.toString(16) + ".");
}

async function readSettings(cable, progress, ranges = SETTINGS) {
  const out = [], total = ranges.reduce((n, r) => n + r[1], 0);
  let done = 0;
  for (const [start, size] of ranges) {
    const part = new Uint8Array(size);
    for (let o = 0; o < size; o += 64) {
      part.set(await readBlock(cable, start + o), o);
      done += 64;
      if (progress) progress(done / total);
    }
    out.push({ start, data: part });
  }
  return out;
}

/* Writes only the blocks that changed, and only where channels and zone names live. */
async function writeChanges(cable, before, after, progress) {
  const jobs = [];
  after.forEach((r, i) => {
    if (r.start + r.data.length > 0xF000) return;
    for (let o = 0; o < r.data.length; o += 64) {
      const b = r.data.slice(o, o + 64);
      if (!same(b, before[i].data.subarray(o, o + 64))) jobs.push([r.start + o, b]);
    }
  });
  for (let i = 0; i < jobs.length; i++) {
    const [a, b] = jobs[i];
    cable.buf.length = 0;
    await cable.write(join([0x57, a >> 8, a & 255, 64], unlock(b)));
    const r = await cable.read(1, 3000);
    if (r[0] !== 6) throw new Error("The radio did not accept a block at address " + a.toString(16) + ". Read it again before you change anything else.");
    if (progress) progress((i + 1) / jobs.length);
  }
  return jobs.length;
}

/* ---- the backup tool ---- */

async function ask(cable, cmd, a, n) {
  const c = cmd.charCodeAt(0), h = [c, a & 255, a >> 8 & 255, a >> 16 & 255];
  const q = Uint8Array.of(0x4B, ...h, h[0] ^ h[1] ^ h[2] ^ h[3]);
  for (let t = 0; t < 5; t++) {
    cable.buf.length = 0;
    await cable.write(q);
    const end = performance.now() + 700;
    for (;;) {
      const b = cable.buf;
      let i = 0;
      while (i + 1 < b.length && !(b[i] === 0x4B && b[i + 1] === 0x44 && (b.length < i + 6 || h.every((v, j) => b[i + 2 + j] === v)))) i++;
      if (b.length >= i + n + 8) {
        const f = Uint8Array.from(b.slice(i + 2, i + n + 8));
        if (crc16(f.subarray(0, n + 4)) === (f[n + 4] << 8 | f[n + 5])) { b.splice(0, i + n + 8); return f.slice(4, n + 4); }
        break;
      }
      const left = end - performance.now();
      if (left <= 0) break;
      await cable.more(left);
    }
    await sleep(40);
  }
  return null;
}

async function hello(cable) {
  const d = await ask(cable, "i", 0, 24);
  if (!d || show(d.subarray(0, 15)) !== "KRAKEN BACKUP 1") return null;
  const cap = d[22], ok = cap >= 0x10 && cap <= 0x18 && d[20] !== 0 && d[20] !== 255;
  return { cpu: u32(d, 16), chip: hex(d.subarray(20, 23)), chipOk: ok, size: ok ? 1 << cap : 0x200000 };
}

async function readAll(cable, who, progress, flash = FLASH) {
  const out = { mcu: new Uint8Array(flash), nor: new Uint8Array(who.size) }, total = flash + who.size;
  let done = 0;
  for (const [cmd, to] of [["f", out.mcu], ["s", out.nor]])
    for (let a = 0; a < to.length; a += 256) {
      const d = await ask(cable, cmd, a, 256);
      if (!d) throw new Error("The backup tool stopped answering. Nothing is lost: read it again.");
      to.set(d, a);
      done += 256;
      if (progress) progress(done / total);
    }
  return out;
}

/* Does the memory chip hold what the original firmware said it held? */
function settingsMatch(settings, nor) {
  /* the original keeps its menu settings (0x8000, 0x9000) as running logs, so only the rest can be compared directly */
  return settings.every(r => r.start === 0x9000 || same(r.data.subarray(0, r.start ? r.data.length : 0x8000), nor.subarray(r.start, r.start + (r.start ? r.data.length : 0x8000))));
}

async function askKraken(cable) {
  await cable.quiet(50);
  await cable.write(ascii("?"));
  const r = show(await cable.read(256, 1500, 250)), at = r.indexOf("KRAKEN 0");
  return at < 0 ? null : r.slice(at).replace(/[.\s]+$/, "");
}

/* ---- Kraken's maps and lists: blocks of 64 bytes at three-byte addresses, in the free part of the memory chip ---- */

/* Blocks at these addresses, or null. Then it waits for the radio to leave the session, which takes it two and a half silent seconds. */
async function readAtlas(cable, list) {
  const out = [];
  if (!await greet(cable)) return null;
  for (const at of list) {
    const q = Uint8Array.of(0x59, at >> 16, at >> 8 & 255, at & 255);
    await cable.write(q);
    const r = await cable.read(68, 1500);
    if (r.length !== 68 || !same(r.slice(0, 4), q)) return null;
    out.push(r.slice(4));
  }
  await sleep(2900);
  return out;
}

async function sendAtlas(cable, at, data, progress, from = 64) {
  const pad = new Uint8Array(Math.ceil(data.length / 64) * 64).fill(255), jobs = [[0, new Uint8Array(64)]];       /* the first block last: until then there is no map */
  pad.set(data);
  for (let o = from; o < pad.length; o += 64) jobs.push([o, pad.subarray(o, o + 64)]);
  jobs.push([0, pad.subarray(0, 64)]);
  let on = false, lost = 0;
  for (let i = 0; i < jobs.length;) {
    if (!on) on = await greet(cable);
    const a = at + jobs[i][0];
    if (on) {
      await cable.write(join([0x58, a >> 16, a >> 8 & 255, a & 255], jobs[i][1]));
      if ((await cable.read(1, 1500))[0] === 6) { i++; lost = 0; if (progress && !(i & 15)) progress(i / jobs.length); continue; }
    }
    if (++lost > 4) throw new Error("The radio stopped answering. Your channels are fine. Check the plug, then send it again.");
    on = false;                           /* a lost byte: the radio drops out by itself after a silence, and may restart */
    cable.log("sending again from " + a.toString(16));
    await sleep(6500);
  }
  if (progress) progress(1);
}

/* A radio without GPS gets the time from the computer: days since 2000, seconds, and its row in Kraken's list of time zones. It lasts until it is switched off. */
function zoneRow(now = new Date()) {
  const y = now.getFullYear(), at = m => -new Date(y, m, 1).getTimezoneOffset() / 60, jan = at(0), jul = at(6), cur = -now.getTimezoneOffset() / 60;
  if (jan >= -9 && jan <= -5 && jul === jan + 1) return -5 - jan;
  if (jan === jul && jan === -7) return 5;
  if (jan === jul && jan === -10) return 6;
  return Number.isInteger(cur) && cur >= -12 && cur <= 12 ? cur + 19 : 19;
}
async function setClock(cable) {
  for (let t = 0; t < 3; t++) {
    if (await greet(cable)) {
      const s = Math.floor(Date.now() / 1000) - 946684800, d = Math.floor(s / 86400), r = s % 86400;
      await cable.write(Uint8Array.of(0x54, d, d >> 8, r, r >> 8, r >> 16, zoneRow()));
      const ok = (await cable.read(1, 1500))[0] === 6;
      await sleep(2900);                  /* until the radio leaves the session */
      if (ok) return true;
    } else await sleep(1500);
  }
  return false;
}

/* Capsule+ on a UV-K5 Plus: it answers its own greeting, and a closing message sets it free again. */
async function askCapsule(cable) {
  await cable.quiet(100);
  await cable.write(ascii("PROGRAMBF-5RH"));
  if ((await cable.read(1, 1200))[0] !== 6) return false;
  const body = Uint8Array.of(0x45, 0, 0, 0, 0), c = crc16(body);
  await cable.write(join([0xA6], body, [c >> 8, c & 255]));
  await cable.quiet(300);
  return true;
}

/* ---- the backup file: a plain ZIP ---- */

const CRC32 = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ n >>> 1 : n >>> 1; return n >>> 0; });
const crc32 = d => { let c = 0xFFFFFFFF; for (const b of d) c = CRC32[(c ^ b) & 255] ^ c >>> 8; return (c ^ 0xFFFFFFFF) >>> 0; };
const le = (v, n) => Uint8Array.from({ length: n }, (_, i) => Math.floor(v / 2 ** (8 * i)) & 255);

function zip(files) {
  const parts = [], dir = [];
  let at = 0;
  for (const [name, data] of files) {
    const nm = ascii(name), h = join(le(20, 2), le(0, 2), le(0, 2), le(0, 2), le(33, 2), le(crc32(data), 4), le(data.length, 4), le(data.length, 4), le(nm.length, 2), le(0, 2));
    parts.push(join(le(0x04034B50, 4), h, nm, data));
    dir.push(join(le(0x02014B50, 4), le(20, 2), h, le(0, 2), le(0, 2), le(0, 2), le(0, 4), le(at, 4), nm));
    at += parts[parts.length - 1].length;
  }
  const d = join(...dir);
  return join(...parts, d, le(0x06054B50, 4), le(0, 4), le(files.length, 2), le(files.length, 2), le(d.length, 4), le(at, 4), le(0, 2));
}

function unzip(d) {                       /* our own backup files only: stored, not compressed */
  const out = {};
  for (let o = 0; o + 30 <= d.length && u32(d, o) === 0x04034B50;) {
    const n = u32(d, o + 18), k = d[o + 26] | d[o + 27] << 8, x = d[o + 28] | d[o + 29] << 8, at = o + 30 + k + x;
    const body = d.subarray(at, at + n);
    if (d[o + 8] || crc32(body) !== u32(d, o + 14)) throw new Error("That backup file is damaged.");
    out[show(d.subarray(o + 30, o + 30 + k))] = body;
    o = at + n;
  }
  return out;
}

if (typeof module !== "undefined") module.exports = { Cable, packages, frame, zip, unzip, crc16, unlock, catchLoader, load, identify, readSettings, writeChanges, hello, readAll, settingsMatch, askKraken, zoneRow, setClock, askCapsule, sendAtlas, readAtlas, CHANNELS, SETTINGS };
