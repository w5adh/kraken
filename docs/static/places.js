"use strict";
{
let counties = null, reps = null, sats = null;
const map = async () => counties = counties || new Uint8Array(await (await fetch("../static/data/counties.bin")).arrayBuffer());
gates = () => { $("bClk").disabled = busy || !can; $("fList").disabled = $("bOrb").disabled = $("fOrb").disabled = busy; $("bSend").disabled = busy || !can; };
const took = (list, from) => {
  reps = tidy(list);
  if (!reps.length) { reps = null; throw new Error("There are no repeaters Kraken can use in that list."); }
  const n = reps.length;
  say("m1", n.toLocaleString() + (n === 1 ? " repeater from " : " repeaters from ") + from + ". Go to step 3.", "ok");
};
$("fList").onchange = e => job("m1", async () => {
  const f = e.target.files[0];
  if (!f) return;
  const s = await f.text();
  e.target.value = "";
  let list = null;
  try { list = JSON.parse(s); } catch (err) { /* then it's a table */ }
  took(list ? fromHearham(Array.isArray(list) ? list : list.repeaters || Object.values(list)) : fromCsv(s), list ? "Hearham.com" : f.name);
});
const orbits = text => {
  const r = satRecords(text);
  if (!r.length) throw new Error("There are no satellites Kraken knows in that.");
  sats = r;
  const old = Math.max(0, Math.round((Date.now() - Math.min(...r.map(x => x.epoch))) / 864e5));
  say("m3", r.map(x => x.name).join(", ") + (old > 7 ? ". These orbits are " + old + " days old, so look for a newer file." : ". The orbits are from the last " + (old < 2 ? "two days" : old + " days") + "."), "ok");
};
$("bOrb").onclick = () => job("m3", async () => {
  say("m3", "Getting the orbits.");
  let got = "";
  for (const b of BIRDS) {
    try { const r = await fetch("https://celestrak.org/NORAD/elements/gp.php?CATNR=" + b.id + "&FORMAT=tle"); if (r.ok) got += await r.text() + "\n"; else log("celestrak: " + r.status); }
    catch (e) { log("celestrak: " + e.message); break; }
  }
  if (!satRecords(got).length) { $("ownOrb").open = true; throw new Error("The orbits couldn't be reached from here. Use AMSAT's file below."); }
  orbits(got);
});
$("fOrb").onchange = e => job("m3", async () => {
  const f = e.target.files[0];
  if (!f) return;
  const s = await f.text();
  e.target.value = "";
  orbits(s);
});

/* ---- your places, for a radio without GPS ---- */
let places = [];
try { places = (JSON.parse(localStorage.getItem("kraken-places")) || []).slice(0, PLACE_ROOM).map(p => ({ name: String(p.name || ""), at: String(p.at || "") })); } catch (e) { /* private window */ }
if (!places.length) places = [{ name: "Home", at: "" }];
const keepPlaces = () => { try { localStorage.setItem("kraken-places", JSON.stringify(places)); } catch (e) { /* private window */ } };
function drawPlaces() {
  $("plist").replaceChildren(...places.map((p, i) => {
    const note = el("small"), at = el("input", { id: "p" + i + "at", value: p.at, placeholder: "35.1376, -97.6614 or EM15", "aria-label": "Where place " + (i + 1) + " is", onchange: e => { p.at = e.target.value.trim(); keepPlaces(); check(); } });
    const check = () => { const bad = p.at && !placeOf(p.at); at.classList.toggle("wrong", !!bad); note.textContent = bad ? "Use latitude, longitude or a grid square" : ""; };
    check();
    return el("div", { className: "place" }, el("input", { id: "p" + i + "name", value: p.name, maxLength: 12, "aria-label": "Name of place " + (i + 1), onchange: e => { p.name = e.target.value = plainText(e.target.value).slice(0, 12); keepPlaces(); } }), at,
      el("button", { className: "x", "aria-label": "Remove place " + (i + 1), disabled: places.length < 2, onclick: () => { places.splice(i, 1); keepPlaces(); drawPlaces(); } }, "Remove"), note);
  }));
  $("bAdd").disabled = places.length >= PLACE_ROOM;
}
$("bAdd").onclick = () => { places.push({ name: "Place " + (places.length + 1), at: "" }); keepPlaces(); drawPlaces(); $("p" + (places.length - 1) + "name").select(); };
$("bHere").onclick = () => job("m4", async () => {
  if (!navigator.geolocation) throw new Error("This browser can't say where you are. Type it instead.");
  say("m4", "Asking your browser.");
  const g = await new Promise((yes, no) => navigator.geolocation.getCurrentPosition(yes, () => no(new Error("Your browser didn't give its location. Type it instead.")), { timeout: 15000 }));
  let i = places.findIndex(p => !p.at);
  if (i < 0) { if (places.length >= PLACE_ROOM) throw new Error("The list is full. Remove one first."); i = places.push({ name: "Here", at: "" }) - 1; }
  places[i].at = g.coords.latitude.toFixed(4) + ", " + g.coords.longitude.toFixed(4);
  keepPlaces(); drawPlaces();
  say("m4", "Filled in " + (places[i].name || "a place") + ". It stays on this computer and in your radio.", "ok");
});
function listPlaces() {                    /* ready for the radio, or an error */
  const out = [];
  places.forEach((p, i) => {
    if (!p.at) return;
    const w = placeOf(p.at);
    if (!w) throw new Error("Place " + (i + 1) + " needs a latitude and longitude, or a grid square.");
    out.push({ name: plainText(p.name).slice(0, 12) || "Place " + (i + 1), ...w });
  });
  if (!out.length) throw new Error("Add at least one place first. This radio has no GPS, so it has to be told where it is.");
  return out;
}
drawPlaces();

async function reached() {                 /* connects, and says what Kraken said */
  await connect();
  const k = await askKraken(cable), v = k && k.match(/KRAKEN 0\.(\d+)/);
  if (!v) throw new Error("Kraken didn't answer. Check that the radio is on, that it runs Kraken, and that the plug is pushed in.");
  if (k.includes(" k5plus ") !== (model.id === "k5plus")) throw new Error("This isn't a " + model.short + ". Choose the right radio at the top.");
  if (+v[1] < 11) throw new Error("This radio's Kraken is too old for this. Update it on the Flasher page first.");
  log(k);
}
$("bClk").onclick = () => job("m5", async () => {
  await reached();
  if (!await setClock(cable)) throw new Error("The radio didn't take the time. Try again.");
  say("m5", "The clock is set. It keeps going until you switch the radio off.", "ok");
});
$("bSend").onclick = () => job("m2", async () => {
  const mine = model.gps ? null : listPlaces();
  if (!reps && !sats && !mine) return say("m2", "Get the satellites or the repeaters first.");
  const c = await map(), birds = (sats || []).map(s => s.data);
  await reached();
  const a = packAtlas({ counties: c, reps: reps || [], sats: birds, places: mine, here: mine && mine[0] }), from = a.satAt & ~63, last = a.repAt & ~63, blocks = [ATLAS_AT];
  for (let o = from; o <= last; o += 64) blocks.push(ATLAS_AT + o);
  const had = !reps && await readAtlas(cable, blocks), f = had && freshOrbits(had[0], c, sats && birds, mine);
  let want = a.kept, n = Math.min(birds.length, SAT_ROOM);
  if (f) {                                 /* the map and the repeaters stay as they are: only whole blocks around the satellites and places go */
    want = f.head[16] | f.head[17] << 8;
    n = f.head[18] | f.head[19] << 8;
    const d = new Uint8Array(last + 64);
    had.slice(1).forEach((b, i) => d.set(b, from + i * 64));
    if (sats) d.set(a.data.subarray(a.satAt, a.satAt + SAT_ROOM * 96), a.satAt);
    if (mine) d.set(a.data.subarray(a.placeAt, a.repAt), a.placeAt);
    d.set(f.head);
    say("m2", sats ? "Sending the new orbits." : "Sending your places.");
    await sendAtlas(cable, ATLAS_AT, d, bar("p2"), from);
  } else {
    if (!reps && !confirm("This radio needs the whole map this time, and no repeater list is chosen. Send it without repeaters?")) return say("m2", "Get the repeaters, then send again.");
    if (!sats && !confirm("No orbits were chosen, so the radio will have no satellites. Send it anyway?")) return say("m2", "Get the satellites, then send again.");
    say("m2", "Sending " + Math.round(a.data.length / 1024) + " KB. Leave the cable alone.");
    await sendAtlas(cable, ATLAS_AT, a.data, bar("p2"));
  }
  say("m2", "Sent. Waiting for the radio to restart.");
  await sleep(6500);
  let t = null;
  for (let i = 0; i < 5 && !t; i++) t = await askKraken(cable);
  if (t) log(t);
  if (!t || !t.includes(" atlas " + want + " ") || !t.includes(" sats " + n + " ")) throw new Error("It was sent, but the radio doesn't report it. Switch the radio off and on, then send it again.");
  const timed = mine && await setClock(cable);
  const left = a.kept < a.all && !f ? " The " + (a.all - a.kept).toLocaleString() + " repeaters farthest from " + (mine ? mine[0].name : "the middle of the US") + " didn't fit." : "";
  say("m2", "Done. The radio has " + [mine && mine.length + (mine.length === 1 ? " place" : " places"), n && n + (n === 1 ? " satellite" : " satellites"), want && want.toLocaleString() + (want === 1 ? " repeater" : " repeaters"), "every US county"].filter(Boolean).join(", ").replace(/, ([^,]*)$/, " and $1") + "." + (timed ? " Its clock is set." : "") + left, "ok");
});
gates();
}
