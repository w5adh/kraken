"use strict";
{
let plug = emptyPlug(), base = null, zone = 0, undo = [], chosen = new Set();
const mark = () => { undo.push(JSON.stringify(plug)); if (undo.length > 60) undo.shift(); $("cUndo").disabled = false; };
const keep = () => { try { localStorage.setItem("kraken-draft", JSON.stringify(pack(plug))); } catch (e) { /* private window */ } };

function draw() {
  $("zones").replaceChildren(...plug.map((z, i) => { const b = el("button", { onclick: () => { zone = i; chosen.clear(); draw(); }, "aria-pressed": i === zone }, z.name + " (" + z.ch.filter(Boolean).length + ")"); return b; }));
  if (document.activeElement !== $("zname")) $("zname").value = plug[zone].name;
  const want = $("find").value.trim().toUpperCase(), list = plug[zone].ch.map((c, i) => [c, i]).filter(([c]) => c && (!want || c.name.includes(want) || freqText(c.rx).startsWith(want)));
  $("rows").replaceChildren(...list.map(([c, i]) => row(c, i)));
  $("none").hidden = !!list.length;
  $("none").textContent = want ? "No channel here matches. Search looks in this zone only." : "This zone is empty. Add a channel, read the radio, or open a file.";
  $("cMove").replaceChildren(el("option", { value: "" }, "Choose a zone"), ...plug.map((z, i) => el("option", { value: i, disabled: i === zone }, z.name)));
  tools();
}
function tools() {
  const n = chosen.size;
  for (const b of ["cDel", "cMove", "cPow"]) $(b).disabled = !n;
  $("cDel").textContent = n ? "Delete " + n : "Delete chosen";
  $("all").checked = n > 0 && n === $("rows").children.length;
}
function row(c, i) {
  const id = k => "c" + i + k, name = "channel " + (i + 1), note = el("small");
  const boxes = {};
  const check = () => {
    const e = problem(c), bad = { rx: !c.rx || !canHear(c.rx), tx: Number.isNaN(c.tx), rt: Number.isNaN(c.rt), tt: Number.isNaN(c.tt) };
    for (const k in bad) { boxes[k].classList.toggle("wrong", bad[k]); boxes[k].title = bad[k] ? e || "" : ""; }
    note.textContent = e ? "Fix this" : listenOnly(c) ? "Listen only" : "";
  };
  const text = (k, value, read, list) => boxes[k] = el("input", { id: id(k), value, "aria-label": k === "name" ? name + " name" : { rx: "Receive frequency, ", tx: "Transmit frequency, ", rt: "Receive tone, ", tt: "Transmit tone, " }[k] + name, ...(list ? { list } : {}), onchange: e => {
    mark();
    const was = c.rx;
    c[k] = read(e.target.value);
    if (k === "rx" && (!c.tx || c.tx === was) && !(was && !c.tx)) c.tx = c.rx;
    e.target.value = k === "name" ? c.name : Number.isNaN(c[k]) ? e.target.value : k[1] === "x" ? freqText(c[k]) : toneText(c[k]) || "Off";
    if (k === "rx" && !Number.isNaN(c.tx)) boxes.tx.value = freqText(c.tx);
    check(); keep();
  } });
  const nm = text("name", c.name, cleanName);
  nm.maxLength = 12; nm.className = "nm";
  const pickBox = (k, items, get, set) => { const s = el("select", { id: id(k), "aria-label": items.label + ", " + name, onchange: e => { mark(); set(e.target.value); keep(); } }, ...items.map(([v, t]) => el("option", { value: v }, t))); s.value = get(); return s; };
  const tick = el("input", { type: "checkbox", id: id("ch"), checked: chosen.has(i), "aria-label": "Choose " + name, onchange: e => { e.target.checked ? chosen.add(i) : chosen.delete(i); tools(); } });
  const move = d => { const to = plug[zone].ch; let j = i + d; if (j < 0 || j > 99) return; mark(); [to[i], to[j]] = [to[j], to[i]]; chosen.clear(); keep(); draw(); const b = $("c" + j + (d < 0 ? "up" : "dn")); if (b) b.focus(); };
  const tr = el("tr", {}, el("td", {}, tick), el("td", {}, String(i + 1), note), el("td", {}, nm), el("td", {}, text("rx", freqText(c.rx), freqOf)), el("td", {}, text("tx", freqText(c.tx), freqOf)),
    el("td", {}, text("rt", toneText(c.rt) || "Off", toneOf, "tones")), el("td", {}, text("tt", toneText(c.tt) || "Off", toneOf, "tones")),
    el("td", {}, pickBox("pw", Object.assign([[0, "High"], [2, "Mid"], [1, "Low"]], { label: "Power" }), () => c.power, v => { c.power = +v; })),
    el("td", {}, pickBox("wd", Object.assign([["w", "Wide"], ["n", "Narrow"]], { label: "Width" }), () => c.narrow ? "n" : "w", v => { c.narrow = v === "n"; })),
    el("td", {}, el("input", { type: "checkbox", id: id("sc"), checked: c.scan, "aria-label": "Scan " + name, onchange: e => { mark(); c.scan = e.target.checked; keep(); } })),
    el("td", {}, el("button", { id: id("up"), className: "x", onclick: () => move(-1), "aria-label": "Move " + name + " up" }, "Up"), el("button", { id: id("dn"), className: "x", onclick: () => move(1), "aria-label": "Move " + name + " down" }, "Down")));
  check();
  return tr;
}
$("find").oninput = () => { chosen.clear(); draw(); };
$("zname").onchange = e => { mark(); plug[zone].name = cleanName(e.target.value) || "ZONE " + (zone + 1); e.target.blur(); keep(); draw(); };
$("cAdd").onclick = () => {
  const i = plug[zone].ch.findIndex(c => !c);
  if (i < 0) return say("mc", "This zone is full: it holds 100 channels.", "bad");
  mark(); $("find").value = "";
  plug[zone].ch[i] = newChannel({ name: "NEW" });
  keep(); draw(); $("c" + i + "name").focus(); $("c" + i + "name").select();
};
$("all").onchange = e => { chosen.clear(); document.querySelectorAll('#rows input[id$="ch"]').forEach(x => { x.checked = e.target.checked; if (x.checked) chosen.add(+x.id.slice(1, -2)); }); tools(); };
$("cDel").onclick = () => { mark(); const n = chosen.size; for (const i of chosen) plug[zone].ch[i] = null; chosen.clear(); keep(); draw(); say("mc", "Deleted " + n + ". Undo brings " + (n > 1 ? "them" : "it") + " back."); };
$("cMove").onchange = e => {
  if (e.target.value === "") return;
  const to = plug[+e.target.value], free = to.ch.map((c, i) => c ? -1 : i).filter(i => i >= 0);
  if (free.length < chosen.size) { e.target.value = ""; return say("mc", to.name + " has room for only " + free.length + " more.", "bad"); }
  mark(); const n = chosen.size;
  [...chosen].sort((a, b) => a - b).forEach((i, k) => { to.ch[free[k]] = plug[zone].ch[i]; plug[zone].ch[i] = null; });
  chosen.clear(); keep(); draw(); say("mc", "Moved " + n + " to " + to.name + ".", "ok");
};
$("cPow").onchange = e => { if (e.target.value === "") return; mark(); for (const i of chosen) plug[zone].ch[i].power = +e.target.value; e.target.value = ""; keep(); draw(); };
$("cUndo").onclick = () => { if (!undo.length) return; plug = JSON.parse(undo.pop()); $("cUndo").disabled = !undo.length; chosen.clear(); keep(); draw(); };
$("cSave").onclick = () => save("kraken-channels-" + day() + ".json", JSON.stringify(pack(plug, null, model.id)), "application/json");
$("cCsv").onclick = () => save("kraken-channels-" + day() + ".csv", toCsv(plug), "text/csv");
$("cOpen").onchange = e => job("mc", async () => {
  const f = e.target.files[0];
  if (!f) return;
  const d = new Uint8Array(await f.arrayBuffer());
  let p, extra = "";
  e.target.value = "";
  if (/\.csv$/i.test(f.name)) { const r = readCsv(new TextDecoder().decode(d)); p = r.plug; if (r.skipped) extra = " " + r.skipped + " lines had no usable frequency or were past channel 1,000, and were left out."; }
  else if (/\.dat$/i.test(f.name)) { try { p = readDat(d); } catch (x) { log(x.message); throw new Error("That .dat file can't be read. It should come from Baofeng's CPS for this radio."); } }
  else { let o; try { o = JSON.parse(new TextDecoder().decode(d)); } catch (x) { throw new Error("That file can't be read."); } p = unpack(o); }
  mark(); plug = p; zone = Math.max(0, p.findIndex(z => z.ch.some(Boolean))); chosen.clear(); keep(); draw();
  say("mc", "Opened " + f.name + " with " + p.reduce((n, z) => n + z.ch.filter(Boolean).length, 0) + " channels." + extra, "ok");
});
$("cRead").onclick = () => job("mc", async () => {
  if (!cable) await connect();
  const k = await who();
  if (k === "backup") throw new Error("The backup tool is on this radio. Finish the install first.");
  if (model.id === "k5plus" && k !== "kraken") throw new Error("On the UV-K5 Plus this editor works with Kraken only. Install it on the Flasher page first. Your channels stay.");
  mode = k;
  if (k === "kraken" && !await identify(cable)) throw new Error("Kraken didn't answer. Try again.");
  say("mc", "Reading the radio.");
  const got = await readSettings(cable, bar("pc"), CHANNELS);
  mark(); base = got; plug = plugFrom(got); zone = Math.max(0, plug.findIndex(z => z.ch.some(Boolean))); chosen.clear(); keep(); draw();
  say("mc", "Read " + plug.reduce((n, z) => n + z.ch.filter(Boolean).length, 0) + " channels.", "ok");
});
$("cWrite").onclick = () => job("mc", async () => {
  for (const [z, i, e] of plug.flatMap((q, z) => q.ch.map((c, i) => [z, i, c && problem(c)]))) if (e) { zone = z; $("find").value = ""; draw(); $("c" + i + "name").scrollIntoView({ block: "center" }); throw new Error("Channel " + (i + 1) + " in " + plug[z].name + ": " + e + "."); }
  if (!cable) await connect();
  const k = await who();
  if (k === "backup") throw new Error("The backup tool is on this radio. Finish the install first.");
  if (model.id === "k5plus" && k !== "kraken") throw new Error("This radio doesn't run Kraken, so nothing was written.");
  if (k === "kraken" && !await identify(cable)) throw new Error("Kraken didn't answer. Try again.");
  say("mc", "Checking what's in the radio now.");
  const now = await readSettings(cable, bar("pc"), CHANNELS);
  if (!now.every((r, i) => same(r.data, base[i].data)) && !confirm("The radio's channels changed since you read them, or this is a different radio. Replace them with the list on this page?")) throw new Error("Stopped. Nothing was written.");
  const next = plugInto(plug, now), left = next.reduce((n, r, i) => n + (same(r.data, now[i].data) ? 0 : 1), 0);
  if (!left) { base = now; return say("mc", "The radio already has these channels.", "ok"); }
  save(model.id + "-before-writing-" + day() + ".json", JSON.stringify(pack(plugFrom(now), now, model.id)), "application/json");
  say("mc", "Writing. Don't unplug the cable.");
  await writeChanges(cable, now, next, bar("pc"));
  say("mc", "Checking what was written.");
  const check = await readSettings(cable, bar("pc"), CHANNELS);
  if (!check.every((r, i) => same(r.data, next[i].data))) throw new Error("What's in the radio doesn't match what was sent. Read it again and compare. The channels from before are in your downloads.");
  base = check;
  if (model.id === "k5plus") { say("mc", "Written and checked. Setting the clock after the restart."); await sleep(6500); if (!await setClock(cable)) log("the clock was not set"); }
  say("mc", "Written and checked. " + (k === "kraken" ? model.id === "k5plus" ? "The radio has restarted, and its clock is set." : "The radio restarts by itself in a few seconds." : "Switch the radio off and on.") + " The channels from before are in your downloads.", "ok");
});

gates = () => { $("cRead").disabled = busy || !can; $("cWrite").disabled = busy || !can || !base; $("model").disabled = busy; };
changed = () => { base = null; };
$("cTry").onclick = () => { if (!plug.some(z => z.ch.some(c => c && !problem(c)))) return say("mc", "Add or open some channels first.", "bad"); keep(); location.href = "../emulator/index.html#mine"; };
$("tones").append(...CTCSS.map(t => el("option", { value: toneText(t) })), ...DCS.flatMap(d => [el("option", { value: "D" + d + "N" }), el("option", { value: "D" + d + "I" })]));
try { const d = localStorage.getItem("kraken-draft"); if (d) plug = unpack(JSON.parse(d)); } catch (e) { /* start empty */ }
zone = Math.max(0, plug.findIndex(z => z.ch.some(Boolean)));
draw(); gates();
}
