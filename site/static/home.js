"use strict";
$("share").onclick = async () => { try { await navigator.clipboard.writeText(location.href.split("#")[0]); $("share").textContent = "Copied"; } catch (e) { $("share").textContent = "Copy it from the address bar"; } setTimeout(() => { $("share").textContent = "Copy the link"; }, 2500); };
