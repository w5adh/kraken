// SPDX-License-Identifier: MIT
// The Kraken install counter: a Cloudflare Worker with one D1 database bound as DB. Setup steps are in README.md.
//
// The flasher adds one after an install finishes. It keeps numbers only: how many installs and how many updates each
// radio model and Kraken version had, per day. No IP address, serial number, callsign or anything else about who installed.
//
//   POST /hit?model=uv17progps&version=0.3[&update=1]    from the flasher page only
//   GET  /count                                          totals by model, for the flasher page
//   GET  /                                               the same as a page you can read, with versions and days
//
// A new model needs no change here: it appears the first time someone installs it.
const SITE = "https://w5adh.github.io";
const MAX_ROWS = 20000;                    // a stop for junk; about ten models for years

async function ready(db) {
	await db.prepare("CREATE TABLE IF NOT EXISTS installs (model TEXT, version TEXT, day TEXT, fresh INTEGER NOT NULL DEFAULT 0, updates INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (model, version, day))").run();
}
const rows = async (db, sql) => (await db.prepare(sql).all()).results;
const byModel = db => rows(db, "SELECT model, SUM(fresh) AS installs, SUM(updates) AS updates FROM installs GROUP BY model ORDER BY installs DESC, model");

export default {
	async fetch(request, env) {
		const url = new URL(request.url), path = url.pathname, q = url.searchParams;
		const headers = { "Access-Control-Allow-Origin": SITE, "Access-Control-Allow-Methods": "GET, POST", "Cache-Control": "no-store" };
		const json = (body, status = 200) => new Response(JSON.stringify(body), { status, headers: { ...headers, "Content-Type": "application/json" } });
		if (request.method === "OPTIONS") return new Response(null, { headers });
		try {
			await ready(env.DB);
			if (path === "/hit" && request.method === "POST") {
				if (request.headers.get("Origin") !== SITE) return json({ error: "not from the flasher" }, 403);
				const model = q.get("model") || "", version = q.get("version") || "";
				if (!/^[a-z0-9-]{2,24}$/.test(model) || !/^[0-9a-z.-]{1,12}$/.test(version)) return json({ error: "bad model or version" }, 400);
				if ((await rows(env.DB, "SELECT COUNT(*) AS n FROM installs"))[0].n > MAX_ROWS) return json({ error: "full" }, 507);
				const update = q.get("update") === "1" ? 1 : 0, day = new Date().toISOString().slice(0, 10);
				await env.DB.prepare("INSERT INTO installs (model, version, day, fresh, updates) VALUES (?1, ?2, ?3, ?4, ?5) ON CONFLICT (model, version, day) DO UPDATE SET fresh = fresh + ?4, updates = updates + ?5")
					.bind(model, version, day, 1 - update, update).run();
				return json({ ok: true });
			}
			if (path === "/count" && request.method === "GET") {
				const models = await byModel(env.DB);
				return json({ installs: models.reduce((n, m) => n + m.installs, 0), models });
			}
			if (path === "/" && request.method === "GET") {
				const table = (title, head, list) => `<h2>${title}</h2><table><tr>${head.map(h => `<th>${h}</th>`).join("")}</tr>${list.map(r => `<tr>${Object.values(r).map(v => `<td>${v}</td>`).join("")}</tr>`).join("")}</table>`;
				const body = table("By model", ["Model", "Installs", "Updates"], await byModel(env.DB))
					+ table("By version", ["Model", "Version", "Installs", "Updates"], await rows(env.DB, "SELECT model, version, SUM(fresh), SUM(updates) FROM installs GROUP BY model, version ORDER BY model, version DESC"))
					+ table("Last 30 days with installs", ["Day", "Model", "Installs", "Updates"], await rows(env.DB, "SELECT day, model, SUM(fresh), SUM(updates) FROM installs GROUP BY day, model ORDER BY day DESC, model LIMIT 30"));
				return new Response(`<!DOCTYPE html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Kraken installs</title><style>body{font:16px/1.5 system-ui;margin:24px;max-width:700px}table{border-collapse:collapse}td,th{text-align:left;padding:6px 24px 6px 0;border-bottom:1px solid #ccc}</style><h1>Kraken installs</h1>${body}</html>`, { headers: { "Content-Type": "text/html; charset=utf-8", "Cache-Control": "no-store" } });
			}
			return json({ error: "not found" }, 404);
		} catch (e) {
			return json({ error: "the counter is not set up: check the D1 binding named DB" }, 500);
		}
	},
};
