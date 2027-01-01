/* node test/data.test.js [CPS.dat]   channel files and the install counter */
const assert = require("assert"), fs = require("fs"), P = require("../codeplug.js"), C = require("../cable.js");
const rnd = (() => { let s = 7; return n => (s = s * 1103515245 + 12345 >>> 0) / 4294967296 * n | 0; })();
const count = p => p.reduce((n, z) => n + z.ch.filter(Boolean).length, 0);
const radio = () => C.SETTINGS.map(([start, n]) => ({ start, data: new Uint8Array(n).fill(255) }));

// every kind of channel survives: radio memory and CSV
const plug = P.emptyPlug();
for (let i = 0; i < 1000; i++) {
  const rx = [14671500, 44452500, 46256250, 22394000, 15194000][rnd(5)] + rnd(20) * 250, t = () => [0, 885, 2541, 1 + rnd(210)][rnd(4)];
  plug[i / 100 | 0].ch[i % 100] = rnd(9) ? P.newChannel({ name: "CH" + i, rx, tx: [0, rx, rx + 60000, rx - 60000, 43200000][rnd(5)], rt: t(), tt: t(), power: rnd(3), narrow: !!rnd(2), scan: !!rnd(2) }) : null;
}
plug.forEach((z, i) => { z.name = "Z" + i; });
const mem = P.plugInto(plug, radio());
assert.deepStrictEqual(P.plugFrom(mem), plug);
const csv = P.readCsv(P.toCsv(plug));
assert.strictEqual(csv.skipped, 0);
csv.plug.forEach((z, i) => z.ch.forEach((c, k) => assert.deepStrictEqual(c, plug[i].ch[k], "csv " + i + "/" + k)));

// an unchanged list writes nothing, and bits the editor doesn't show are kept
mem[0].data[12] = 7; mem[0].data[13] = 3; mem[0].data[16] = 9;
assert(P.plugInto(P.plugFrom(mem), mem).every((r, i) => Buffer.compare(r.data, mem[i].data) === 0));
const one = P.plugFrom(mem); one[0].ch.find(Boolean).name = "RENAMED";
const after = P.plugInto(one, mem);
if (plug[0].ch[0]) assert.deepStrictEqual([...after[0].data.slice(12, 14), after[0].data[16]], [7, 3, 9]);

for (const [a, b] of [["146.52", 14652000], ["462.5625", 46256250], ["", 0]]) assert.strictEqual(P.freqOf(a), b);
assert(Number.isNaN(P.freqOf("abc")) && Number.isNaN(P.toneOf("D999N")) && Number.isNaN(P.toneOf("12")));
assert.strictEqual(P.toneText(P.toneOf("D023I")), "D023I");
assert(P.listenOnly(P.newChannel({ rx: 16247500, tx: 16247500 })) && !P.listenOnly(P.newChannel({ rx: 14652000, tx: 14652000 })));

const files = { "a.bin": new Uint8Array(5000).map((_, i) => i), "b.txt": new Uint8Array([1]) }, back = C.unzip(C.zip(Object.entries(files)));
assert(Buffer.compare(back["a.bin"], files["a.bin"]) === 0);

if (process.argv[2]) {
  const p = P.readDat(new Uint8Array(fs.readFileSync(process.argv[2]))), want = JSON.parse(fs.readFileSync(process.argv[3]));
  let n = 0;
  want.channelList.forEach((l, z) => l.forEach((w, i) => {
    const c = p[z].ch[i];
    if (!w || !w.rxFreq) return assert(!c);
    n++;
    assert.deepStrictEqual([c.rx, c.tx, c.rt, c.tt, c.narrow], [P.freqOf(w.rxFreq), P.freqOf(w.txFreq) || 0, P.toneOf(w.strRxCtsDcs), P.toneOf(w.strTxCtsDcs), !!w.bandwide]);
  }));
  const round = P.plugFrom(P.plugInto(p, radio()));
  round.forEach((z, i) => z.ch.forEach((c, k) => assert(P.sameChannel(c, p[i].ch[k]), i + "/" + k)));
  console.log("CPS file: " + n + " channels read and carried into radio memory unchanged (" + count(p) + ")");
}

(async () => {
  const { DatabaseSync } = require("node:sqlite"), db = new DatabaseSync(":memory:");
  const DB = { prepare: sql => { const st = db.prepare(sql); let a = []; const o = { bind: (...x) => (a = x, o), run: async () => st.run(...a), all: async () => ({ results: st.all(...a).map(r => ({ ...r })) }) }; return o; } };
  const src = fs.readFileSync(__dirname + "/../worker/worker.js", "utf8"), W = (await import("data:text/javascript," + encodeURIComponent(src))).default;
  const go = (m, p, o = "https://w5adh.github.io") => W.fetch(new Request("https://x" + p, { method: m, headers: { Origin: o } }), { DB });
  await Promise.all(Array.from({ length: 50 }, () => go("POST", "/hit?model=uv17progps&version=0.3")));
  await go("POST", "/hit?model=uv17progps&version=0.4&update=1");
  await go("POST", "/hit?model=uv-32&version=0.1");
  assert.strictEqual((await go("POST", "/hit?model=uv17progps&version=0.3", "https://evil.example")).status, 403);
  assert.strictEqual((await go("POST", "/hit?model=<b>&version=1")).status, 400);
  assert.deepStrictEqual(await (await go("GET", "/count")).json(), { installs: 51, models: [{ model: "uv17progps", installs: 50, updates: 1 }, { model: "uv-32", installs: 1, updates: 0 }] });
  assert((await (await go("GET", "/")).text()).includes("<td>uv17progps</td><td>50</td>"));
  assert.strictEqual((await W.fetch(new Request("https://x/count"), {})).status, 500);
  console.log("channel files and install counter: every check passed");
})();
