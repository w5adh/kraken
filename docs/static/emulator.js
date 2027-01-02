"use strict";
{
let plug = null;
const read = () => { try { plug = unpack(JSON.parse(localStorage.getItem("kraken-draft"))); } catch (e) { plug = null; } return plug; };
/* ---- the emulator: Kraken's own screen and key code ---- */
const names = ["Startup", "Home", "Receiving", "Transmitting", "Listen only", "Menu", "Channels", "Zones", "Band scope", "GPS", "Colors", "About", "Missed calls", "Clock", "Quick menu", "Tuned in", "Near me", "Storm Watch", "Weather warning", "Screen", "Satellites", "Satellite", "Set the time", "Frequency", "Edit channel", "Name", "Save in", "FM radio", "My group", "Group member"];
const k5 = !model.gps, W = k5 ? 160 : 148;
if (k5) names[9] = "Places";
if (model.id === "uv22") document.querySelector(".keys .bk").style.color = "#ff8a80";      /* its back key is red */
$("model").append(...KRAKEN.models.map(m => el("option", { value: m.id }, m.name)));
$("model").value = model.id;
$("model").onchange = () => { try { localStorage.setItem("kraken-radio", $("model").value); } catch (e) { /* private window */ } location.reload(); };
$("lcd").width = W;
let fill = null;
$("pad").append(..."1 2 3 4 5 6 7 8 9 * 0 #".split(" ").map(t => { const k = { 1: 10, 2: 11, 3: 12, 4: 13, 5: 14, 6: 15, 8: 1, "*": 9, 0: 4 }[t]; return el("button", { ...(k === undefined ? t !== "#" ? { "data-k": 99 } : { disabled: true } : { "data-k": k }), "aria-label": t === "*" ? "Star" : t === "#" ? "Pound" : t }, t); }));
$("eMine").onclick = () => fill && fill(true);
$("eDemo").onclick = () => fill && fill(false);
WebAssembly.instantiate(b64(KRAKEN.screens[model.id]), {}).then(({ instance: { exports: x } }) => {
  const text = s => { const m = new Uint8Array(x.memory.buffer, x.text_in(), 16); m.fill(0); [...s].slice(0, 12).forEach((c, i) => { m[i] = c.charCodeAt(0) & 127; }); };
  const screens = [...document.querySelectorAll(".lcd")].map(c => c.getContext("2d"));
  /* the real county map, and made-up repeaters around the sample position */
  fetch("../static/data/counties.bin").then(r => r.arrayBuffer()).then(b => {
    const a = packAtlas({ counties: new Uint8Array(b), reps: KRAKEN.sampleReps.map(repeater), sats: sampleSats(Date.now()), places: k5 ? KRAKEN.samplePlaces : null }).data;
    if (a.length <= x.atlas_size()) { new Uint8Array(x.memory.buffer, x.atlas_in(), a.length).set(a); x.atlas_ready(); setTime(); }
  }).catch(e => log("map: " + e.message));
  let t0 = Date.now(), calling = false, held = false, last = -1;
  /* Once a second, what a GPS receiver would send: the real time, and a sample position. */
  let sunny = true, sent = 0;
  const say1 = t => { let c = 0; for (const k of t) c ^= k.charCodeAt(0); for (const k of "$" + t + "*" + c.toString(16).toUpperCase().padStart(2, "0") + "\r\n") x.gps(k.charCodeAt(0)); };
  const setTime = () => { if (k5) { const s = Math.floor(Date.now() / 1000) - 946684800; x.clock(Math.floor(s / 86400), s % 86400, zoneRow()); } };
  const sky = () => {
    const now = new Date(), sec = Math.floor(now / 1000);
    if (k5 || !x.gps_on() || sec === sent) return;
    sent = sec;
    const t = now.toISOString(), hms = t.slice(11, 19).replace(/:/g, "") + ".000", at = "3906.0000,N,09434.8000,W";
    say1(sunny ? "GNGGA," + hms + "," + at + ",1,11,0.9,277.0,M,-28.0,M,," : "GNGGA,,,,,,0,00,25.5,,,,,,");
    say1(sunny ? "GNRMC," + hms + ",A," + at + ",0.1,," + t.slice(8, 10) + t.slice(5, 7) + t.slice(2, 4) + ",,,A" : "GNRMC,,V,,,,,,,,,,N");
  };
  const paint = () => {
    const s = Math.floor((Date.now() - t0) / 1000), w = x.where();
    x.seconds(s); x.tick(performance.now()); sky();
    if (w === 3 && s >= 180) x.timeout();
    if (calling && w !== 2) call(false);
    const img = new ImageData(new Uint8ClampedArray(x.memory.buffer, x.draw(), W * 128 * 4), W, 128);
    for (const c of screens) c.putImageData(img, 0, 0);
    $("lcd").style.filter = ["brightness(0)", "brightness(.35)", ""][x.light()];
    if (w !== last) { last = w; $("lcd").setAttribute("aria-label", "Kraken, " + names[w] + " screen"); }
  };
  const call = on => {
    if (on) for (let i = 0; i < 4 && x.where() !== 1; i++) x.press(3);
    x.receive(on ? 1 : 0, +$("sig").value);
    calling = on && x.where() === 2;
    if (calling) t0 = Date.now();
    $("rx").textContent = calling ? "End the call" : "Start a call";
    $("rx").setAttribute("aria-pressed", calling);
  };
  const press = k => { x.press(k); paint(); };
  const talk = on => { if (on === held) return; held = on; if (on) { if (calling) call(false); t0 = Date.now(); } $("ptt").classList.toggle("on", on); press(on ? 5 : 6); };
  fill = mine => {
    if (mine && !read()) { say("me", "No channels yet. Read your radio or open a file in the codeplug editor, then come back.", "bad"); return false; }
    const src = mine ? plug.map(z => [z.name, z.ch.filter(c => c && !problem(c)).map(c => [c.name || "NO NAME", c.rx, c.tx, c.tt, (c.rx >= 10800000 && c.rx < 13600000 ? 1 : 0) | (c.power === 1 ? 2 : c.power === 2 ? 32 : 0) | (c.narrow ? 8 : 0) | (c.scan ? 0 : 16)])]) : KRAKEN.sample;
    const n = src.reduce((k, z) => k + z[1].length, 0);
    if (!n) { say("me", "The codeplug editor's list is empty.", "bad"); return false; }
    talk(false); call(false); x.clear();
    for (let i = 0; i < 10; i++) { const [z, list] = src[i] || ["ZONE " + (i + 1), []]; text(z); x.add_zone(i); for (const [name, rx, tx, tone, flags] of list) { text(name); x.add_chan(i, rx, tx, tone, flags || 0); } }
    x.start(mine ? -1 : 1, 0); x.hours(-Math.max(new Date(2027, 0, 1).getTimezoneOffset(), new Date(2027, 6, 1).getTimezoneOffset()) / 60); setTime(); x.press(3); paint();
    say("me", mine ? "Showing your " + n + " channels." : "Showing sample channels.", mine ? "ok" : "");
    return true;
  };
  document.querySelectorAll("[data-k]").forEach(b => { b.onclick = () => { const n = /^\d$/.test(b.textContent) && x.digits(); if (n || +b.dataset.k !== 99) press(n ? 19 + +b.textContent : +b.dataset.k); }; });
  document.querySelectorAll("[data-hold]").forEach(b => {       /* a key that does something else when it's held */
    let t = 0, done = false;
    b.onpointerdown = () => { done = false; t = setTimeout(() => { done = true; press(+b.dataset.hold); }, 500); };
    b.onpointerup = b.onpointerleave = b.onpointercancel = () => clearTimeout(t);
    b.onclick = () => { if (!done) press(+b.dataset.k); done = false; };
  });
  $("pad").querySelectorAll("button").forEach(b => {            /* on the FM radio, a number held down goes to the station saved there */
    if (!/^[1-9]$/.test(b.textContent)) return;
    let t = 0, done = false;
    const was = b.onclick;
    b.onpointerdown = () => { done = false; t = setTimeout(() => { if (names[x.where()] === "FM radio") { done = true; x.hold(19 + +b.textContent); paint(); } }, 500); };
    b.onpointerup = b.onpointerleave = b.onpointercancel = () => clearTimeout(t);
    b.onclick = e => { if (!done) was.call(b, e); done = false; };
  });
  const p = $("ptt");
  p.onpointerdown = e => { p.setPointerCapture(e.pointerId); talk(true); };
  p.onpointerup = p.onpointercancel = p.onlostpointercapture = p.onblur = () => talk(false);
  p.oncontextmenu = e => e.preventDefault();
  window.addEventListener("blur", () => talk(false));
  const keys = { ArrowUp: 0, ArrowDown: 1, Enter: 2, Escape: 3 };
  const mineKey = e => !(e.target.closest && e.target.closest("input,select") ) && (e.target === document.body || e.target === p || e.key !== "Enter" && e.key !== " ");
  window.addEventListener("keydown", e => { if (!mineKey(e)) return; if (e.key === " ") { e.preventDefault(); talk(true); } else if (e.key in keys) { e.preventDefault(); press(keys[e.key]); } else if (/^\d$/.test(e.key) && !e.ctrlKey && !e.metaKey && !e.altKey) [...$("pad").children].find(b => b.textContent === e.key).click(); });
  window.addEventListener("keyup", e => { if (e.key === " ") talk(false); });
  $("rx").onclick = () => { call(!calling); paint(); };
  $("sky").onclick = () => { sunny = !sunny; sent = 0; $("sky").textContent = sunny ? "Lose the GPS signal" : "Bring the GPS signal back"; paint(); };
  $("gone").onclick = () => {
    if (calling) call(false);
    for (let i = 0; i < 4 && x.where() !== 1; i++) x.press(3);
    const all = []; for (let z = 0; z < 10; z++) for (let c = 0; c < Math.min(x.count(z), 4); c++) all.push([z, c]);
    for (let i = 0; i < 3 && all.length; i++) { const [[z, c]] = all.splice(Math.floor(Math.random() * all.length), 1); x.miss(z, c, 0, 1 + Math.floor(Math.random() * 3)); }
    paint(); say("me", "Open Menu, then Missed calls, to see them.", "ok");
  };
  const crowd = [["KC0ABC", 391820, -944010, 64], ["N0XYZ", 388870, -948150, 91], ["W0DEF", 390250, -942700, 38]];
  let who = 0;
  $("mate").onclick = () => { const [call, lat, lon, bat] = crowd[who++ % crowd.length]; text(call); x.mate(lat, lon, bat); paint(); say("me", call + " sent a place. Open Menu, then My group.", "ok"); };
  $("wx").onclick = () => {
    if (calling) call(false);
    for (let i = 0; i < 5 && x.where() !== 1; i++) x.press(3);
    const say = () => { const s = "ZCZC-WXR-TOR-0" + (String(x.where_to()).padStart(5, "0")) + "+0045-0010000-KEAX/NWS-", m = new Uint8Array(x.memory.buffer, x.text_in(), 80); m.fill(0); [...s].forEach((c, i) => { m[i] = c.charCodeAt(0); }); return x.warn(); };
    if (!say()) { x.press(2); x.press(1); x.press(1); x.press(1); x.press(2); x.press(2); x.press(3); x.press(3); say(); }      /* switch Storm Watch on first */
    paint();
  };
  $("sig").oninput = () => { if (calling) x.receive(1, +$("sig").value); paint(); };
  if (location.hash !== "#mine" || !fill(true)) { const said = $("me").textContent; fill(false); if (said) say("me", said, "bad"); }
  setInterval(() => { x.scan_step(); paint(); }, 300);
}).catch(e => { log("emulator: " + e.message); say("me", "The emulator can't start in this browser.", "bad"); });
}
