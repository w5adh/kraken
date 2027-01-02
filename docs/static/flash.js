"use strict";
{
/* The pins differ between boards, so a first install is only offered when the original firmware in the backup is one
 * that Kraken's wiring was checked against. The first 2 KB are left out: the backup tool sits there. */
async function checked(mcu) {
  if (ascii2(mcu.subarray(0x1000, 0x1000 + 90000)).includes("KRAKEN 0.") && !ascii2(mcu.subarray(0x1000, 0x1400)).includes("KRAKEN BACKUP")) return "Kraken";
  for (const k of model.known) if (await sha(mcu.slice(0x1800, 0x1000 + k.size)) === k.sha256) return k.name;
  return null;
}
const ascii2 = b => { let s = ""; for (let i = 0; i < b.length; i += 8192) s += String.fromCharCode(...b.subarray(i, i + 8192)); return s; };
const UNKNOWN = "This radio's firmware is one Kraken hasn't been checked against, and its parts may be wired differently, so installing is off. The backup is good. Open an issue on the GitHub page to get this version checked. Don't post the backup there: it holds your channels.";
const k5 = () => model.id === "k5plus";      /* no backup tool for it */
const chip = () => !model.gps;               /* its lettering goes in the memory chip, and the website sets its clock */
const turn = () => k5() ? "Now: " + model.power : "Now switch the radio off, then on." + (model.gps ? "" : " " + model.power);
let settings = null, proof = null, backedUp = false, wasKraken = false;
gates = () => {
  const agreed = [...document.querySelectorAll(".agree")].every(x => x.checked || x.closest("[hidden]")), at = (id, on) => { $(id).inert = busy ? id !== running : !on; };
  at("s1", can && agreed);
  at("s2", can && agreed && mode === "stock");
  at("s3", can && agreed && (mode === "stock" && settings || mode === "backup"));
  at("s4", can && agreed && (mode === "kraken" || mode === "loader" || mode === "plus" || mode === "stock" && k5() && settings || (mode === "backup" || mode === "stock") && backedUp));
  $("bIns").textContent = mode === "kraken" ? "Update Kraken" : "Install Kraken";
  $("bBack").disabled = busy || !can || !agreed || !$("aBack").checked || !$("fBack").files.length;
  $("model").disabled = busy;
};
/* ---- install ---- */
$("bCon").onclick = () => job("m1", async () => {
  await connect();
  settings = null; backedUp = false; proof = null;
  say("m1", "Asking the radio what it is.");
  mode = await who();
  wasKraken = mode === "kraken";
  say("m1", { kraken: "Kraken is already on this radio. Go to step 4 to update it.", backup: "The backup tool is running. Go to step 3.", stock: "This is a " + model.short + " with Baofeng's firmware. Go to step 2.",
    plus: "This radio runs Capsule+. Go to the install step. Your channels stay, but zones made in Capsule+ don't. To keep those, save them in the Capsule+ channel editor first." }[mode], "ok");
});
$("bStuck").onclick = () => job("m1", async () => {
  await connect();
  settings = null; backedUp = false;
  say("m1", turn() + " Waiting up to a minute.");
  if (!k5() && await hello(cable)) { mode = "backup"; return say("m1", "The backup tool is running. Go to step 3.", "ok"); }
  if (!await catchLoader(cable, 60)) throw new Error("The radio's loader wasn't seen, and nothing was changed. Check the plug and try again.");
  if (!confirm("The loader can't say which radio it is. Is this the " + model.name + " you were working on?")) throw new Error("Stopped. Switch the radio off and on to leave update mode.");
  mode = "loader";
  say("m1", "The loader is waiting. Go to the install step.", "ok");
});
$("bSet").onclick = () => job("m2", async () => {
  reach();
  if (await who() !== "stock") throw new Error("The radio changed since step 1. Connect again.");
  if (k5()) {                              /* Baofeng's firmware on this radio doesn't give out everything: what it does give is kept */
    settings = await readSettings(cable, bar("p2"), [[0, 0x8040]]);
    for (const r of [[0xA000, 0x2C0], [0xF000, 0x280]]) try { settings.push(...await readSettings(cable, null, [r])); } catch (e) { log("not given out: " + r[0].toString(16)); if (r[0] === 0xA000) settings.push({ start: r[0], data: new Uint8Array(r[1]).fill(255) }); }
  } else settings = await readSettings(cable, bar("p2"));
  const n = plugFrom(settings).reduce((k, z) => k + z.ch.filter(Boolean).length, 0);
  save(model.id + "-channels-" + day() + ".json", JSON.stringify(pack(plugFrom(settings), settings, model.id)), "application/json");
  say("m2", "Saved " + n + " channels. Check that the file is in your downloads, then go to step 3.", "ok");
});
$("bStop").onclick = $("bStop4").onclick = () => { stopped = true; };

async function enter(id, stop) {
  say(id, turn() + " Waiting up to two minutes.");
  $(stop).hidden = false;
  const ok = await catchLoader(cable, 120, () => stopped);
  $(stop).hidden = true;
  if (!ok) throw new Error(stopped ? "Stopped. Nothing was changed." : "The radio's loader wasn't seen, and nothing was changed. Switch the radio on and connect again.");
}
$("bBak").onclick = () => job("m3", async () => {
  reach();
  say("m3", "Checking the radio.");
  let tool = await hello(cable);
  if (!tool) {
    await enter("m3", "bStop");
    mode = "loader";
    say("m3", "Loading the backup tool.");
    await load(cable, b64(KRAKEN.files[model.id].backup));
    await sleep(600);
    for (let t = 0; t < 6 && !tool; t++) tool = await hello(cable);
    if (!tool) throw new Error("The backup tool was sent but doesn't answer. Switch the radio off and on, then press this button again.");
  }
  mode = "backup";
  log("processor " + tool.cpu.toString(16) + ", memory chip " + tool.chip);
  if (!tool.chipOk) throw new Error("The backup tool can't read the memory chip, so the copy would be useless. Copy the technical log and report it.");
  say("m3", "Copying the radio. Leave the cable alone.");
  const a = await readAll(cable, tool, bar("p3"), model.flash);
  say("m3", "Checking the important parts a second time.");
  const b = await readAll(cable, { size: 65536 }, bar("p3"), model.flash);
  if (!same(a.mcu, b.mcu) || !same(a.nor.subarray(0, 65536), b.nor)) throw new Error("Two readings came out different, so this copy can't be trusted. Push the plug in firmly and press the button again.");
  if (a.nor.subarray(0xF000, 0xF240).every(v => v === a.nor[0xF000])) throw new Error("The factory calibration reads as blank, so something is wrong. Nothing more was changed. Copy the technical log and report it.");
  const match = settings ? settingsMatch(settings, a.nor) : null;
  if (match === false) log("the memory chip differs from what the original firmware reported");
  const about = ["Kraken backup of a " + model.name, day(), "processor " + tool.cpu.toString(16), "memory chip " + tool.chip, "firmware sha256 " + await sha(a.mcu), "memory sha256 " + await sha(a.nor),
    "compared with step 2: " + (match === null ? "not done" : match ? "same" : "different")].join("\r\n");
  const file = zip([["firmware.bin", a.mcu], ["memory.bin", a.nor], ["about.txt", ascii(about)]]);
  proof = await sha(file);
  save(model.id + "-backup-" + day() + ".zip", file, "application/zip");
  say("m3", "Copied" + (match ? " and matched against step 2" : "") + ". Keep the .zip somewhere safe: it's the only copy. Now choose it here.", "ok");
});
$("fBak").onchange = e => job("m3", async () => {
  const f = e.target.files[0];
  if (!f) return;
  const d = new Uint8Array(await f.arrayBuffer());
  e.target.value = "";                     /* so that choosing the same file again counts */
  const z = unzip(d);
  if (proof && await sha(d) !== proof) throw new Error("That isn't the backup just made. Choose the newest .zip in your downloads.");
  if (!z["firmware.bin"] || z["firmware.bin"].length !== (model.flash || FLASH) || !z["memory.bin"]) throw new Error("That isn't a Kraken backup.");
  const name = await checked(z["firmware.bin"]);
  log("original firmware: " + (name || "not known"));
  if (!name) throw new Error(UNKNOWN);
  if (mode === "stock") {                  /* an earlier backup: it must be of this radio, going by the factory calibration */
    const cal = settings && settings.find(r => r.start === 0xF000);
    if (!cal || !same(cal.data, z["memory.bin"].subarray(0xF000, 0xF000 + cal.data.length))) throw new Error("That backup isn't from this radio. Use the button to make a new one.");
  }
  backedUp = true;
  say("m3", "The backup is on your computer and it's good. Go to step 4.", "ok");
});

async function report(update) {           /* adds one to the counter: model and version, nothing else */
  if (location.origin !== KRAKEN.site || !KRAKEN.counter) return;
  try { await fetch(KRAKEN.counter + "/hit?model=" + model.id + "&version=" + model.version + (update ? "&update=1" : ""), { method: "POST", keepalive: true }); } catch (e) { log("the counter could not be reached"); }
  counts();
}
$("bIns").onclick = () => job("m4", async () => {
  reach();
  const img = b64(KRAKEN.files[model.id].firmware);
  if (await sha(img) !== model.sha) throw new Error("This page is damaged. Reload it. Nothing was changed.");
  if (mode !== "loader") {
    say("m4", "Asking the radio to restart.");
    if (!await catchLoader(cable, 4)) await enter("m4", "bStop4");      /* our own programs restart by themselves */
  } else if (!await catchLoader(cable, 1)) await enter("m4", "bStop4");
  mode = "loader";
  say("m4", "Installing. Don't touch the cable or the switch.");
  await load(cable, img, bar("p4"), model.limit);
  await sleep(3500);
  let k = null;
  for (let t = 0; t < 5 && !k; t++) k = await askKraken(cable);
  if (!k) return say("m4", "Kraken was written, but it doesn't answer. Switch the radio off and on. If the screen stays dark, press \"The screen stays dark\" in step 1 and install again, then send the technical log.", "bad");
  log(k);
  mode = "kraken";
  if (chip()) {
    if (!k.includes(model.tag)) throw new Error("Something other than Kraken for the " + model.short + " answered. Send the technical log.");
    if (k.includes(" art 0")) {
      say("m4", "Kraken is in. Sending its lettering and pictures.");
      await sendAtlas(cable, 0x1F0000, b64(KRAKEN.files[model.id].art), bar("p4"));
      say("m4", "Sent. Waiting for the radio to restart.");
      await sleep(6500);
      k = null;
      for (let t = 0; t < 5 && !k; t++) k = await askKraken(cable);
      if (!k || k.includes(" art 0")) throw new Error("The lettering didn't arrive whole. Kraken itself is fine: press Install again.");
      log(k);
    }
    say("m4", "Setting the clock.");
    if (!await setClock(cable)) log("the clock was not set");
  }
  const n = (k.match(/channels (\d+)/) || [])[1];
  say("m4", "Kraken is running and found " + n + " channels. " + (chip() ? "Now send your places and the map on the Places page." : "Go to step 5."), "ok");
  await report(wasKraken);
  wasKraken = true;
});
$("bBack").onclick = () => job("m6", async () => {
  const f = $("fBack").files[0], img = new Uint8Array(await f.arrayBuffer());
  if (!/\.bin$/i.test(f.name)) throw new Error("Choose a .bin file. Baofeng's .kdhx updates can't be loaded here.");
  checkImage(img);
  if (img.length === FLASH) throw new Error("That is a whole-radio copy, not a rebuilt program.");
  if (!cable) await connect();
  if (!await catchLoader(cable, 4)) await enter("m6", "bStop");
  mode = "loader";
  say("m6", "Loading. Don't touch the cable or the switch.");
  await load(cable, img, bar("p6"));
  mode = null;
  say("m6", "Written. If the radio doesn't start by itself, switch it off and on.", "ok");
});

document.querySelectorAll(".agree,#aBack,#fBack").forEach(x => x.addEventListener("change", gates));
changed = () => {
  settings = null; backedUp = false;
  $("what").textContent = "Kraken " + model.version + ", " + niceDate(model.date) + ".";
  $("risk").textContent = model.status + ". Install at your own risk";
  $("power").textContent = model.power;
};
changed(); gates();
}
