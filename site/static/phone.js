/* The Phone page: Kraken on a UV-5R Mini over Bluetooth. What goes back and forth is described in mini/phone.c. */
"use strict";
(() => {
const NUS = "6e400001-b5a3-f393-e0a9-e50e24dcca9e", TO = "6e400002-b5a3-f393-e0a9-e50e24dcca9e", FROM = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";
const dec = b => new TextDecoder().decode(b).replace(/\0.*$/s, "").trim();
const mhz = f => (f / 1e5).toFixed(5).replace(/0{1,2}$/, "");
const LETTERS = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
const callOf = v => { let s = ""; for (let i = 0; i < 6; i++) { s = (LETTERS[v % 40] || "") + s; v = Math.floor(v / 40); } return s.trim(); };
const callTo = s => { let v = 0; for (let i = 0; i < 6; i++) v = v * 40 + (s[i] ? LETTERS.indexOf(s[i]) : 0); return v; };
const HOW = ["", "Sending", "Sent", "Delivered", "No answer", "Not sent"];

let dev = null, tx = null, buf = new Uint8Array(0), sending = Promise.resolve(), tab = 0, timer = 0, leaving = false;
let S = null, msgs = [], zones = [], heard = [], mates = [], watch = null, lastPlace = null, newMsgs = [], newHeard = [], newMates = [];

if (!navigator.bluetooth) { $("nope").hidden = false; $("bCon").disabled = true; }

/* ---- the link ---- */
function put(type, ...b) {                                 /* one after the other: the radio loses the link when many come at once */
  const d = Uint8Array.of(type.charCodeAt(0), b.length, ...b), c = tx;
  if (!c) return Promise.resolve();
  sending = sending.then(async () => { for (let i = 0; i < d.length; i += 20) await c.writeValueWithResponse(d.slice(i, i + 20)); }).catch(e => log("write: " + e.message));
  return sending;
}
const quad = v => [v & 255, v >> 8 & 255, v >> 16 & 255, v >>> 24];
function came(e) {
  const v = new Uint8Array(e.target.value.buffer, e.target.value.byteOffset, e.target.value.byteLength), n = new Uint8Array(buf.length + v.length);
  n.set(buf); n.set(v, buf.length); buf = n;
  let at = 0;
  while (buf.length - at >= 3) {
    const len = buf[at + 1] | buf[at + 2] << 8;
    if (buf.length - at < 3 + len) break;
    try { piece(String.fromCharCode(buf[at]), buf.slice(at + 3, at + 3 + len)); } catch (x) { log(x.message); }
    at += 3 + len;
  }
  buf = buf.slice(at);
}
const wait = ms => new Promise(r => setTimeout(r, ms));
async function open() {
  const g = await dev.gatt.connect(), s = await g.getPrimaryService(NUS), rx = await s.getCharacteristic(FROM), c = await s.getCharacteristic(TO);
  buf = new Uint8Array(0);
  rx.oncharacteristicvaluechanged = came;
  say("mc", "Connected. If the phone asks for a code, type the one on the radio's screen.");
  for (let t = 0; ; t++) {                                 /* the first try makes the phone pair, and may fail while it does */
    try { await rx.startNotifications(); break; } catch (e) { log("notify: " + e.message); if (t > 9 || !dev.gatt.connected) throw new Error("The radio and the phone aren't paired. Press 0 on the radio's Phone screen and try again."); await wait(3000); }
  }
  tx = c; sending = Promise.resolve();
  try { await wake(); } catch (e) { /* the phone may sleep then */ }
}
let lock = null;
const wake = async () => { if (navigator.wakeLock && document.visibilityState === "visible") lock = await navigator.wakeLock.request("screen"); };
$("bCon").onclick = async () => {
  $("bCon").disabled = true; leaving = false;
  try {
    dev = await navigator.bluetooth.requestDevice({ filters: [{ services: [NUS] }, { namePrefix: "Kraken" }], optionalServices: [NUS] });
    dev.ongattserverdisconnected = lost;
    say("mc", "Connecting…");
    await open();
  } catch (e) { tx = null; log(e.name + ": " + e.message); say("mc", e.name === "NotFoundError" ? "No radio was chosen." : e.message, e.name === "NotFoundError" ? "" : "bad"); if (dev && dev.gatt.connected) dev.gatt.disconnect(); }
  $("bCon").disabled = false;
};
$("bOff").onclick = () => { leaving = true; if (dev) dev.gatt.disconnect(); };
async function lost() {
  tx = null; clearInterval(timer); timer = 0;
  if (leaving || !S) { show(false); say("mc", leaving ? "Disconnected." : ""); S = null; return; }
  for (let t = 0; t < 6 && !leaving; t++) {
    say("mp", "The link dropped. Trying again…", "bad");
    try { await open(); say("mp", ""); return; } catch (e) { log(e.message); await wait(2500); }
  }
  S = null; show(false); say("mc", "The radio is out of reach. Press Connect to try again.", "bad");
}
function show(on) { $("papp").hidden = !on; $("pconnect").hidden = $("pintro").hidden = on; }

/* ---- what the radio says ---- */
function piece(k, b) {
  const v = new DataView(b.buffer), u32 = i => v.getUint32(i, true), i32 = i => v.getInt32(i, true);
  if (k === "V") {
    log(dec(b)); say("mc", ""); show(true); S = S || {}; zones = [];
    const now = new Date(), d = Math.floor(now / 864e5) - 10957, s = Math.floor(now / 1000) % 86400;
    put("t", d & 255, d >> 8, s & 255, s >> 8 & 255, s >> 16, zoneRow());
    put("z");
    screenOn(2);
    clearInterval(timer); timer = setInterval(() => { if (!document.hidden) screenOn(1); }, 5000);
    lastPlace = null; if ($("pgps").checked) gps();
  } else if (k === "S") {
    const side = o => ({ zone: b[o], chan: b[o + 1], flags: b[o + 2], rx: u32(o + 3), tx: u32(o + 7), name: dec(b.subarray(o + 11, o + 23)) });
    S = { battery: b[1], screen: b[2], active: b[3], live: b[4], meter: b[5], flags: b[6], group: b[7], me: u32(8), lat: i32(12) / 1e4, lon: i32(16) / 1e4, side: [side(20), side(43)] };
    drawStatus();
  } else if (k === "M") { if (!b[0]) newMsgs = []; newMsgs[b[0]] = { how: b[1], id: b[2], meter: b[3], far: b[4], group: b[5], seen: b[6], call: u32(7), when: u32(11), text: dec(b.subarray(15)) }; }
  else if (k === "m") { msgs = b[0] ? newMsgs : []; newMsgs = []; drawMsgs(); }
  else if (k === "H") { if (!b[0]) newHeard = []; newHeard[b[0]] = { placed: b[1], t: Date.now() - v.getUint16(2, true) * 6e4, lat: i32(4) / 1e4, lon: i32(8) / 1e4, call: dec(b.subarray(12, 22)), note: dec(b.subarray(22)) }; }
  else if (k === "h") { heard = b[0] ? newHeard : []; newHeard = []; drawNear(); }
  else if (k === "G") { if (!b[0]) newMates = []; newMates[b[0]] = { placed: 1, battery: b[2], t: Date.now() - v.getUint16(3, true) * 6e4, call: callOf(u32(5)), id: u32(5), lat: i32(9) / 1e4, lon: i32(13) / 1e4, note: "In your group" + (b[2] <= 100 ? ", battery " + b[2] + "%" : "") }; }
  else if (k === "g") { mates = b[0] ? newMates : []; newMates = []; drawNear(); drawTo(); }
  else if (k === "Z") zones[b[0]] = { name: dec(b.subarray(2)), ch: [] };
  else if (k === "C") { if (zones[b[0]]) zones[b[0]].ch[b[1]] = { flags: b[2], rx: u32(3), name: dec(b.subarray(7)) }; }
  else if (k === "z") drawChans();
  else if (k === "N") say("mp", dec(b), "bad");
  else if ("PRL".includes(k)) row(k, b, v);
}

/* ---- the screen ---- */
const g2 = $("pscr").getContext("2d"), pic = g2.createImageData(128, 128);
pic.data.fill(255);
function row(k, b, v) {
  const y = b[0], d = pic.data, at = y * 512;
  if (y > 127) return;
  const dot = (x, c) => { d[at + x * 4] = (c >> 11) * 255 / 31; d[at + x * 4 + 1] = (c >> 5 & 63) * 255 / 63; d[at + x * 4 + 2] = (c & 31) * 255 / 31; };
  if (k === "R") { if (y) d.copyWithin(at, at - 512, at); }
  else if (k === "L") for (let x = 0; x < 128; x++) dot(x, v.getUint16(1 + x * 2, true));
  else { const n = b[1]; let x = 0; for (let i = 2 + n * 2; i < b.length; i++) { const c = v.getUint16(2 + (b[i] >> 4) * 2, true); for (let w = (b[i] & 15) + 1; w-- && x < 128;) dot(x++, c); } }
  g2.putImageData(pic, 0, 0, 0, y, 128, 1);
}
const screenOn = how => put("w", tab === 0 && !document.hidden ? how : 0);
document.addEventListener("visibilitychange", () => { if (tx) { screenOn(2); wake().catch(() => {}); } });
[["Menu", 2, "go"], ["Up", 3], ["Down", 4], ["Exit", 5, "bk"], ["1", 6], ["2", 7], ["3", 8], ["*", 9], ["4", 10], ["5", 11], ["6", 12], ["0", 13], ["7", 14], ["8", 15], ["9", 16], ["#", 17], ["A/B", 18], ["VFO", 19], ["=", 20], ["Lamp", 21]]
  .forEach(([n, code, c]) => $("pkeys").append(el("button", { className: c || "", onclick: () => put("k", code), ...(n === "=" ? { "aria-label": "Band scope" } : {}) }, n)));

/* ---- drawing the rest ---- */
function drawStatus() {
  $("pcall").textContent = callOf(S.me) || "Kraken";
  $("pbat").textContent = S.battery <= 100 ? S.battery + "% battery" : "";
  $("psides").replaceChildren(...S.side.map((c, i) => el("button", { className: (i === S.active ? "on" : "") + (S.live === i + 1 ? " live" : ""), "aria-pressed": String(i === S.active), onclick: () => put("a", i) },
    el("b", {}, c.name || mhz(c.rx)), el("span", {}, (i ? "B  " : "A  ") + mhz(c.rx) + (S.live === i + 1 ? "  Receiving, signal " + S.meter : "")))));
  if (document.activeElement !== $("pcs") && !$("pcs").dataset.dirty) $("pcs").value = callOf(S.me);
  drawNear.soon();
}
function ago(t) { const m = Math.round((Date.now() - t) / 6e4); return m < 1 ? "just now" : m < 60 ? m + " min ago" : m < 1440 ? Math.round(m / 60) + " h ago" : Math.round(m / 1440) + " d ago"; }
function drawMsgs() {
  const box = $("plog");
  box.replaceChildren(...(msgs.length ? [...msgs].reverse().map(m => el("div", { className: "pmsg " + (m.how ? "mine" : "") }, el("b", {}, m.how ? "To " + (m.call ? callOf(m.call) : "everyone") : callOf(m.call)), el("p", {}, m.text),
    el("small", {}, [m.how ? m.how === 3 && !m.call ? "Heard by " + m.seen : HOW[m.how] : "Signal " + m.meter, m.when ? ago((m.when * 60 + 946684800) * 1000) : ""].filter(Boolean).join(", ")))) : [el("p", { className: "empty" }, "No messages yet. Kraken radios on the same channel and group number get what you send.")]));
  box.scrollTop = box.scrollHeight;
  const n = msgs.filter(m => !m.how && !m.seen).length;
  $("t1").textContent = n && tab !== 1 ? "Messages (" + n + ")" : "Messages";
  if (n && tab === 1) put("r");
  drawTo();
}
function drawTo() {
  const was = $("pto").value, who = new Map([["0", "Everyone in your group"]]);
  mates.forEach(m => who.set(String(m.id), m.call)); msgs.forEach(m => { if (m.call) who.set(String(m.call), callOf(m.call)); });
  $("pto").replaceChildren(...[...who].map(([v, n]) => el("option", { value: v }, n)));
  if (who.has(was)) $("pto").value = was;
}
$("ptext").oninput = () => { $("pleft").textContent = 40 - $("ptext").value.length; };
$("pwrite").onsubmit = e => {
  e.preventDefault();
  const t = $("ptext").value.normalize("NFKD").replace(/[\u2018\u2019]/g, "'").replace(/[\u201c\u201d]/g, '"').replace(/[^\x20-\x7e]/g, "").trim();
  if (!t) return;
  if (S && !S.me) { say("mp", "Set your callsign under Setup first.", "bad"); return; }
  say("mp", "");
  put("m", ...quad(Number($("pto").value)), ...[...t].map(c => c.charCodeAt(0)));
  $("ptext").value = ""; $("pleft").textContent = 40;
};
function drawChans() {
  const q = $("pfind").value.trim().toLowerCase();
  const hit = zones.flatMap((z, zi) => { const l = z.ch.map((c, i) => [c, i]).filter(([c]) => !q || (c.name + " " + mhz(c.rx)).toLowerCase().includes(q)); return l.length ? [el("h3", {}, z.name), el("div", { className: "pchans" }, ...l.map(([c, i]) => el("button", { onclick: () => { put("c", S.active, zi, i); pick(0); } }, el("b", {}, c.name || mhz(c.rx)), el("span", {}, mhz(c.rx)))))] : []; });
  $("plist").replaceChildren(...(hit.length ? hit : [el("p", { className: "empty" }, zones.length ? "No channel has that in it." : "The radio has no channels yet.")]));
}
$("pfind").oninput = drawChans;
function away(a) {
  if (!S || !(S.flags & 1) || !a.placed) return "";
  const r = Math.PI / 180, dy = a.lat - S.lat, dx = (a.lon - S.lon) * Math.cos(S.lat * r), mi = Math.hypot(dx, dy) * 69.09, w = (Math.atan2(dx, dy) / r + 360) % 360;
  return (mi < 10 ? mi.toFixed(1) : Math.round(mi)) + " miles " + ["north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"][Math.round(w / 45) % 8];
}
function drawNear() {
  const all = [...mates, ...heard];
  $("pnear").replaceChildren(...(all.length ? all.map(a => el("div", { className: "pst" }, el("b", {}, a.call), el("span", {}, [away(a), ago(a.t)].filter(Boolean).join(", ")), el("p", {}, a.note), ...(a.placed ? [el("a", { href: "https://www.openstreetmap.org/?mlat=" + a.lat + "&mlon=" + a.lon + "#map=13/" + a.lat + "/" + a.lon, target: "_blank", rel: "noopener" }, "Map")] : []))) :
    [el("p", { className: "empty" }, "Nobody yet. Your group shows up here when they share their place, and APRS stations while the radio's APRS screen is open.")]));
}
drawNear.at = 0;
drawNear.soon = () => { if (Date.now() - drawNear.at > 20000) { drawNear.at = Date.now(); drawNear(); } };

/* ---- setup ---- */
$("pcs").oninput = () => { $("pcs").dataset.dirty = 1; };
$("pme").onsubmit = e => {
  e.preventDefault();
  const c = $("pcs").value.trim().toUpperCase();
  if (!/^[A-Z0-9]{3,6}$/.test(c)) { say("mp", "A callsign has three to six letters and numbers.", "bad"); return; }
  put("i", ...quad(callTo(c))); delete $("pcs").dataset.dirty; say("mp", "Saved on the radio.", "ok");
};
function gps() {
  if (watch !== null) navigator.geolocation.clearWatch(watch);
  watch = navigator.geolocation.watchPosition(p => {
    const la = Math.round(p.coords.latitude * 1e4), lo = Math.round(p.coords.longitude * 1e4);
    if (lastPlace && Math.hypot(la - lastPlace[0], lo - lastPlace[1]) < 3 && Date.now() - lastPlace[2] < 6e4) return;
    lastPlace = [la, lo, Date.now()];
    put("g", ...quad(la), ...quad(lo));
    say("mg", "The radio knows where you are, to about " + Math.max(10, Math.round(p.coords.accuracy * 3.28)) + " feet.", "ok");
  }, e => { $("pgps").checked = false; say("mg", e.code === 1 ? "The phone didn't allow it. Allow location for this page, then try again." : "The phone doesn't know where it is yet.", "bad"); }, { enableHighAccuracy: true, maximumAge: 15000 });
}
$("pgps").onchange = () => { if ($("pgps").checked) { lastPlace = null; gps(); } else { if (watch !== null) navigator.geolocation.clearWatch(watch); watch = null; say("mg", ""); } };

/* ---- the tabs ---- */
function pick(n) {
  tab = n; say("mp", "");
  for (let i = 0; i < 5; i++) { $("t" + i).setAttribute("aria-selected", i === n); $("t" + i).tabIndex = i === n ? 0 : -1; $("v" + i).hidden = i !== n; }
  if (tx) screenOn(2);
  if (n === 1) drawMsgs();
  if (n === 3) drawNear();
}
for (let i = 0; i < 5; i++) { $("t" + i).onclick = () => pick(i); $("t" + i).onkeydown = e => { const d = e.key === "ArrowRight" ? 1 : e.key === "ArrowLeft" ? 4 : 0; if (d) { pick((tab + d) % 5); $("t" + tab).focus(); } }; }
pick(0);
})();
