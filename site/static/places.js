"use strict";
{
let counties = null, reps = null, sats = null;
const map = async () => counties = counties || new Uint8Array(await (await fetch("../static/data/counties.bin")).arrayBuffer());
gates = () => { $("fList").disabled = $("bOrb").disabled = $("fOrb").disabled = busy; $("bSend").disabled = busy || !can; };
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
$("bSend").onclick = () => job("m2", async () => {
  if (!reps && !sats) return say("m2", "Get the satellites or the repeaters first.");
  const c = await map(), birds = (sats || []).map(s => s.data), n = Math.min(birds.length, SAT_ROOM);
  await connect();
  const k = await askKraken(cable), v = k && k.match(/KRAKEN 0\.(\d+)/);
  if (!v) throw new Error("Kraken didn't answer. Check that the radio is on, that it runs Kraken, and that the plug is pushed in.");
  if (+v[1] < 11) throw new Error("This radio's Kraken is too old for this. Update it on the Flasher page first.");
  log(k);
  const end = packAtlas({ counties: c }).repAt & ~63, had = !reps && await readAtlas(cable, [ATLAS_AT, ATLAS_AT + end]), f = had && freshOrbits(had[0], c, birds), a = packAtlas({ counties: c, reps: reps || [], sats: birds });
  let want = a.kept;
  if (f) {                                 /* the map and the repeaters stay as they are: only whole blocks around the satellites go */
    want = f.head[16] | f.head[17] << 8;
    const from = f.satAt & ~63, last = f.end & ~63, d = new Uint8Array(last + 64);
    d.set(a.data.subarray(0, last + 64));
    if (f.end & 63) { const own = d.slice(last, f.end); d.set(had[1], last); d.set(own, last); }
    d.set(f.head);
    say("m2", "Sending the new orbits.");
    await sendAtlas(cable, ATLAS_AT, d, bar("p2"), from);
  } else {
    if (!reps && !confirm("This radio needs the whole map this time, and no repeater list is chosen. Send it without repeaters?")) return say("m2", "Get the repeaters in step 2, then send again.");
    if (!sats && !confirm("No orbits were chosen, so the radio will have no satellites. Send it anyway?")) return say("m2", "Get the satellites in step 1, then send again.");
    say("m2", "Sending " + Math.round(a.data.length / 1024) + " KB. Leave the cable alone.");
    await sendAtlas(cable, ATLAS_AT, a.data, bar("p2"));
  }
  say("m2", "Sent. Waiting for the radio to restart.");
  await sleep(6500);
  let t = null;
  for (let i = 0; i < 5 && !t; i++) t = await askKraken(cable);
  if (t) log(t);
  if (!t || !t.includes(" atlas " + want + " ") || !t.includes(" sats " + n + " ")) throw new Error("It was sent, but the radio doesn't report it. Switch the radio off and on, then send it again.");
  const left = a.kept < a.all && !f ? " The " + (a.all - a.kept).toLocaleString() + " repeaters farthest from the middle of the US didn't fit." : "";
  say("m2", "Done. The radio has " + [n && n + (n === 1 ? " satellite" : " satellites"), want && want.toLocaleString() + (want === 1 ? " repeater" : " repeaters"), "every US county"].filter(Boolean).join(", ").replace(/, ([^,]*)$/, " and $1") + "." + left, "ok");
});
gates();
}
