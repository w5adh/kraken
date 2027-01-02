/* Shared by every page: small helpers, the header, the install count, and one job at a time on the cable. */
"use strict";
const $ = i => document.getElementById(i), b64 = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
const day = () => { const d = new Date(); return d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0"); };
const sha = async d => hex(new Uint8Array(await crypto.subtle.digest("SHA-256", d))).replace(/ /g, "");
const log = s => { if ($("log")) $("log").textContent += new Date().toLocaleTimeString() + "  " + s + "\n"; };
const say = (id, text, how = "") => { $(id).textContent = text; $(id).className = "say " + how; if (text) log(text); };
const bar = id => { $(id).hidden = false; $(id).value = 0; return x => { $(id).value = x; }; };
function save(name, data, type = "application/octet-stream") {
  const u = URL.createObjectURL(new Blob([data], { type })), a = document.createElement("a");
  a.href = u; a.download = name; document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(u), 60000);
}

/* ---- the header and the count ---- */
const el = (tag, props = {}, ...kids) => { const e = document.createElement(tag); for (const k in props) if (k.includes("-") || k === "list") e.setAttribute(k, props[k]); else e[k] = props[k]; e.append(...kids); return e; };
const niceDate = d => new Date(d + "T12:00:00").toLocaleDateString("en-US", { month: "short", day: "numeric", year: "numeric" });
const offered = KRAKEN.models.filter(m => !m.only || m.only.some(p => location.pathname.includes("/" + p + "/")));      /* one in testing is only on the pages that know it */
let model = offered[0];
try { model = offered.find(m => m.id === localStorage.getItem("kraken-radio")) || model; } catch (e) { /* private window */ }
/* Parts of a page for some radios only: data-for="k5plus uv22" */
const fitModel = () => document.querySelectorAll("[data-for]").forEach(e => { e.hidden = !e.dataset.for.split(" ").includes(model.like || model.id); });
fitModel();
$("rel").textContent = "v" + model.version + ", " + niceDate(model.date);
$("navb").onclick = () => { const o = $("nav").classList.toggle("open"); $("navb").setAttribute("aria-expanded", o); };
async function counts() {
  if (!KRAKEN.counter || location.origin !== KRAKEN.site || !$("count")) return;
  try {
    const r = await (await fetch(KRAKEN.counter + "/count")).json(), name = id => (KRAKEN.models.find(m => m.id === id) || { short: id }).short;
    if (!(r.installs > 0)) return;
    $("count").textContent = r.installs.toLocaleString() + (r.installs === 1 ? " install" : " installs") + " so far: " + r.models.filter(m => m.installs > 0).map(m => m.installs.toLocaleString() + " " + name(m.model)).join(", ");
    $("count").hidden = false;
  } catch (e) { /* the page works without it */ }
}
counts();
