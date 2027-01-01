"use strict";
{
let counties = null, reps = null;
const map = async () => counties = counties || new Uint8Array(await (await fetch("../static/data/counties.bin")).arrayBuffer());
gates = () => { $("bGet").disabled = busy; $("fList").disabled = busy; $("bSend").disabled = busy || !can; };
const took = (list, from) => {
  reps = tidy(list);
  if (!reps.length) { reps = null; throw new Error("There are no repeaters Kraken can use in that list."); }
  const n = reps.length;
  say("m1", n.toLocaleString() + (n === 1 ? " repeater from " : " repeaters from ") + from + ". Go to step 2.", "ok");
};
$("bGet").onclick = () => job("m1", async () => {
  say("m1", "Getting the list. It can take a minute.");
  let list;
  try { const r = await fetch("https://hearham.com/api/repeaters/v1"); if (!r.ok) throw new Error(r.status); list = await r.json(); }
  catch (e) { log("hearham: " + e.message); $("hand").open = true; throw new Error("Your browser couldn't get the list by itself. Open Hearham's own file below, save it, then press Use a file."); }
  took(fromHearham(list), "Hearham.com");
});
$("fList").onchange = e => job("m1", async () => {
  const f = e.target.files[0];
  if (!f) return;
  const s = await f.text();
  e.target.value = "";
  let list = null;
  try { list = JSON.parse(s); } catch (err) { /* then it's a table */ }
  took(list ? fromHearham(Array.isArray(list) ? list : list.repeaters || Object.values(list)) : fromCsv(s), f.name);
});
$("bSend").onclick = () => job("m2", async () => {
  const c = await map();
  if (!reps && !confirm("Send only the county map, without repeaters?")) return say("m2", "Get the repeaters in step 1 first.");
  await connect();
  const k = await askKraken(cable), v = k && k.match(/KRAKEN 0\.(\d+)/);
  if (!v) throw new Error("Kraken didn't answer. Check that the radio is on, that it runs Kraken, and that the plug is pushed in.");
  if (+v[1] < 10) throw new Error("This radio's Kraken is too old for this. Update it on the Flasher page first.");
  log(k);
  const a = packAtlas({ counties: c, reps: reps || [] });
  say("m2", "Sending " + Math.round(a.data.length / 1024) + " KB. Leave the cable alone.");
  await sendAtlas(cable, ATLAS_AT, a.data, bar("p2"));
  say("m2", "Sent. Waiting for the radio to restart.");
  await sleep(6500);
  let t = null;
  for (let i = 0; i < 5 && !t; i++) t = await askKraken(cable);
  if (t) log(t);
  if (!t || !t.includes(" atlas " + a.kept + " ")) throw new Error("It was sent, but the radio doesn't report it. Switch the radio off and on, then send it again.");
  say("m2", "Done. The radio has " + (a.kept ? a.kept.toLocaleString() + " repeaters and " : "") + "every US county" + (a.kept < a.all ? ". The " + (a.all - a.kept).toLocaleString() + " farthest from the middle of the US didn't fit" : "") + ".", "ok");
});
gates();
}
