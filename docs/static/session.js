/* The connection to the radio, for the flasher and the codeplug editor. */
"use strict";
let running = "", cable = null, mode = null, busy = false, stopped = false;
const can = "serial" in navigator;
let gates = () => {}, changed = () => {};           /* each page says what to allow, and what a new choice of radio clears */
async function job(id, work) {
  if (busy) return;
  busy = true; stopped = false; running = "s" + id.slice(1); gates();
  try { await work(); } catch (e) {
    if (e.name === "NotFoundError") say(id, "No port was chosen.");
    else { say(id, e.message, "bad"); log(e.stack || ""); }
    if (cable && cable.error) { cable = null; mode = null; }
  }
  busy = false;
  document.querySelectorAll(".stop").forEach(b => { b.hidden = true; });
  gates();
}
async function connect() {
  if (cable) await cable.close();
  cable = null; mode = null;
  const c = new Cable(await navigator.serial.requestPort(), log);
  try { await c.open(); } catch (e) { throw new Error("The port would not open. Close any other radio program or tab that uses it, then try again."); }
  cable = c;
}
/* What is running on the radio: "kraken", "plus" (Capsule+), "backup", "stock", or an error that says why not. */
async function who() {
  const k = await askKraken(cable);
  if (k) {
    log(k);
    const is = (KRAKEN.models.find(m => k.includes(m.tag)) || { id: "uv17progps" }).id;
    if (is !== model.id) throw new Error("This radio runs Kraken for the " + (KRAKEN.models.find(m => m.id === is) || { short: "other model" }).short + ", not for the " + model.short + ". Nothing was changed. Choose the right radio at the top.");
    return "kraken";
  }
  let s = null;
  if (model.id === "k5plus") {
    s = await identify(cable, model.greeting);
    if (!s) for (let t = 0; t < 2; t++) if (await askCapsule(cable)) return "plus";
  } else if (await hello(cable)) return "backup";
  await cable.quiet(1200);
  for (let t = 0; t < 3 && !s; t++) s = await identify(cable, model.greeting);
  if (!s) throw new Error("The radio didn't answer. Check that it's on and the plug is pushed in all the way, then try again.");
  log("model " + s.model + ", " + hex(s.info));
  if (!new RegExp(model.answers, "i").test(model.id === "k5plus" ? s.model + " " + show(s.info) : s.model)) throw new Error("This radio says it is \"" + s.model + "\", not a " + model.short + ". Nothing was changed. Copy the technical log if you want to report it.");
  return "stock";
}
const reach = () => { if (!cable) throw new Error("Connect the radio first."); };


$("model").append(...KRAKEN.models.map(m => el("option", { value: m.id }, m.name)));
$("model").value = model.id;
$("model").onchange = async () => {
  if (cable) await cable.close();
  cable = null; mode = null;
  model = KRAKEN.models.find(m => m.id === $("model").value) || model;
  try { localStorage.setItem("kraken-radio", model.id); } catch (e) { /* private window */ }
  $("rel").textContent = "v" + model.version + ", " + niceDate(model.date);
  fitModel(); changed(); gates();
};
$("nope").hidden = can;
window.addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });
if ($("bLog")) $("bLog").onclick = async () => { try { await navigator.clipboard.writeText($("log").textContent); $("bLog").textContent = "Copied"; setTimeout(() => { $("bLog").textContent = "Copy the log"; }, 1500); } catch (e) { save("kraken-log.txt", $("log").textContent, "text/plain"); } };
