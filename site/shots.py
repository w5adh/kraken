#!/usr/bin/env python3
"""Pictures of Kraken's screens, drawn by the firmware's own screen code with finer edges (hd/make_hd.py first): static/img/*.webp. Needs Playwright and Chrome."""
import base64, io, json, os, subprocess
from PIL import Image
from playwright.sync_api import sync_playwright

os.chdir(os.path.dirname(os.path.abspath(__file__)))
wasm = base64.b64encode(open("../build/hd/kraken.wasm", "rb").read()).decode()
wasm5 = base64.b64encode(open("../build/hd/k5plus.wasm", "rb").read()).decode()
sample = json.load(open("sample.json"))
atlas, atlas5 = (base64.b64encode(subprocess.run(["node", "-e", "const a=require('./atlas.js');process.stdout.write(a.packAtlas({counties:require('fs').readFileSync('data/counties.bin'),reps:require('./sample-repeaters.json').map(a.repeater),places:%s,sats:require('./orbit.js').satRecords(require('fs').readFileSync('sample-orbits.txt','utf8')).map(s=>s.data)}).data)" % pl], capture_output=True, check=True).stdout).decode() for pl in ("null", "[{name:'Home',lat:39.1,lon:-94.58},{name:'Lake',lat:38.2,lon:-92.63},{name:'Work',lat:38.98,lon:-94.67}]"))
JS = r"""async ([w, sample, theme, steps, atlas]) => {
  const raw = t => Uint8Array.from(atob(t), c => c.charCodeAt(0));
  const {instance:{exports:x}} = await WebAssembly.instantiate(window.mod[w], {}).then(i => ({instance: i}));
  new Uint8Array(x.memory.buffer, x.art_in(), window.art.length).set(window.art);
  new Uint8Array(x.memory.buffer, x.atlas_in(), 300000).set(Uint8Array.from(atob(atlas), c => c.charCodeAt(0))); x.atlas_ready();
  const W = x.width();
  const warn = s => { const m = new Uint8Array(x.memory.buffer, x.text_in(), 80); m.fill(0); [...s].forEach((c, i) => m[i] = c.charCodeAt(0)); x.warn(); };
  const text = s => { const m = new Uint8Array(x.memory.buffer, x.text_in(), 16); m.fill(0); [...s].forEach((c, i) => m[i] = c.charCodeAt(0)); };
  sample.forEach(([z, l], i) => { text(z); x.add_zone(i); l.forEach(([n, rx, tx, t, f]) => { text(n); x.add_chan(i, rx, tx, t, f || 0); }); });
  for (let i = sample.length; i < 10; i++) { text('ZONE ' + (i + 1)); x.add_zone(i); }
  x.start(1, 0); x.hours(-6);
  const say = t => { let c = 0; for (const k of t) c ^= k.charCodeAt(0); for (const k of '$' + t + '*' + c.toString(16).toUpperCase().padStart(2, '0') + '\r\n') x.gps(k.charCodeAt(0)); };
  const sky = () => { if (x.clock) { x.clock(9862, 1440, 1); x.tick(9e6 + 1000); return; } say('GNGGA,002400.000,3906.0000,N,09434.8000,W,1,11,0.9,277.0,M,-28.0,M,,'); say('GNRMC,002400.000,A,3906.0000,N,09434.8000,W,14.0,45.0,010127,,,A'); x.tick(9e6 + 1000); };
  const pass = () => { x.tick(9e6 - 400); if (x.clock) x.clock(9863, 57980, 1); else { say('GNGGA,160620.000,3906.0000,N,09434.8000,W,1,11,0.9,277.0,M,-28.0,M,,'); say('GNRMC,160620.000,A,3906.0000,N,09434.8000,W,0.1,,020127,,,A'); } for (let i = 0; i < 900; i++) x.tick(9e6 - 400 + i / 3); };
  let late = 9e6;
  const key = { sk2: 8, star: 9, n1: 10, n4: 13, menu: 2, up: 0, down: 1, back: 3, ab: 4, talk: 5};
  if (steps[0] !== 'start') {
    x.tick(9e6 - 500);                                     /* the same moment as below, or the screen would have gone dark */
    x.press(3);
    if (theme) { for (const k of [2, ...Array(14).fill(1), 2]) x.press(k); for (let i = 0; i < theme; i++) x.press(1); x.press(2); x.press(3); }
    for (const s of steps) { if (s === 'sweep') { for (let i = 0; i < 60; i++) x.tick(9e6 + i * 650); } else if (s === 'sky') { x.tick(9e6); sky(); for (let i = 0; i < 40; i++) x.tick(9e6 + 1000); } else if (typeof s === 'number') x.seconds(s); else if (s === 'gone') { x.tick(9e6); x.miss(0, 0, 7e5, 3); x.miss(1, 1, 5e5, 1); x.miss(0, 1, 1.3e5, 2); sky(); } else if (s === 'pass') pass(); else if (s === 'slow') x.tick(late += 2000); else if (s === 'stay') { for (let i = 0; i < 9; i++) x.tick(9e6 + 9000 + i * 400); } else if (s === 'friend') { text('KC0ABC'); x.mate(391820, -944010, 64); } else if (s === 'wait') { for (let i = 0; i < 120; i++) x.tick(9e6 + 50 + i); } else if (s === 'test') warn('ZCZC-WXR-RWT-029095+0100-0010000-KEAX/NWS-'); else if (s === 'flood') warn('ZCZC-WXR-FFW-029095+0300-0010000-KEAX/NWS-'); else if (s.startsWith('!')) x.hold(19 + +s[1]); else if (s.startsWith('#')) for (const n of s.slice(1)) x.press(19 + +n); else if (s === 'tornado') warn('ZCZC-WXR-TOR-029095+0045-0010000-KEAX/NWS-'); else if (s.startsWith('rx')) x.receive(1, +s.slice(2)); else x.press(key[s]); }
  }
  const S = x.scale(), d = document.createElement('canvas'); d.width = W * S; d.height = 128 * S;
  d.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(x.memory.buffer, x.draw(), W * S * 128 * S * 4), W * S, 128 * S), 0, 0);
  return d.toDataURL().split(',')[1];
}"""
D = "down"
SHOTS = {"startup": (0, ["start"]), "home": (0, []), "receiving": (0, ["rx8", 12]), "transmitting": (0, ["talk", 4]), "listen": (0, ["up", "up", "talk"]),
         "menu": (0, ["menu"]), "channels": (0, ["menu", "menu"]), "zones": (0, ["menu", D, "menu"]), "missed": (0, ["gone", "menu"] + [D] * 7 + ["menu"]), "missed-home": (0, ["gone"]), "quick": (0, ["star", "n4", "n4", "n1"]), "single": (0, ["sk2"]), "gps": (0, ["sky", "menu"] + [D] * 11 + ["menu"]), "clock": (0, ["sky", "menu"] + [D] * 12 + ["menu"]),
         "tuned": (0, ["back", "menu"] + [D] * 6 + ["menu", "sweep", "menu", "sweep"]), "scope": (0, ["back", "menu"] + [D] * 6 + ["menu", "sweep"]),
         "near": (0, ["sky", "menu", D, D, "menu", "sky"]), "storm": (0, ["sky", "menu", D, D, D, "menu", "menu", "sky", "test"]), "alert": (0, ["sky", "menu", D, D, D, "menu", "menu", "sky", "tornado"]),
         "fm": (0, ["#1011", "menu", "#01", "down", "down", "down", "#02", "!1", "stay"]), "type": (0, ["#14652"]), "edit": (0, ["#14694", "menu", "menu", "down", "down", "menu", "down", "down", "menu"] + ["up"] * 12 + ["menu"]),
         "group": (0, ["sky", "friend", "menu"] + [D] * 9 + ["menu", "menu"]),
         "sats": (0, ["pass", "menu"] + [D] * 4 + ["menu", "wait"]), "globe": (0, ["pass", "menu"] + [D] * 4 + ["menu", "menu", "wait", "menu", "wait"]), "sky": (0, ["pass", "menu"] + [D] * 4 + ["menu", "menu", "wait", D])}
NAMES = ["abyss", "blood-tide", "kelp", "treasure", "deep-violet", "ice", "sandbar", "ink", "night-watch", "daylight", "night-dive", "day-dive"]
SHOTS.update({"color-" + n: (i, [[], ["rx7", 9], ["menu"]][i % 3]) for i, n in enumerate(NAMES)})
K5 = {"k5-home": ["sky"], "k5-alert": ["sky", "menu", D, D, D, "menu", "menu", "sky", "tornado"], "k5-flood": ["sky", "menu", D, D, D, "menu", "menu", "sky", "flood"], "k5-name": ["#14652", "menu", "menu", "menu", "#555", "slow", "#2", "slow", "#55", "slow", "#33"], "k5-places": ["sky", "menu"] + [D] * 11 + ["menu"],
      "k5-set": ["menu"] + [D] * 12 + ["menu", "menu", "#01022709"]}
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"), args=["--no-sandbox"])
    p = b.new_page()
    p.evaluate("async ([a, b, art]) => { const raw = t => Uint8Array.from(atob(t), c => c.charCodeAt(0)); window.art = raw(art); window.mod = [await WebAssembly.compile(raw(a)), await WebAssembly.compile(raw(b))]; }", [wasm, wasm5, base64.b64encode(open("../build/hd/art.bin", "rb").read()).decode()])

    def save(name, *args):                                 # 960 x 768: a 4:3 panel, sharp on phones and big screens too
        im = Image.open(io.BytesIO(base64.b64decode(p.evaluate(JS, list(args))))).convert("RGB")
        im.resize((960, 768), Image.LANCZOS).save("static/img/%s.webp" % name, quality=90, method=6)

    for name, (theme, steps) in SHOTS.items():
        save(name, 0, sample, theme, steps, atlas)
    for name, steps in K5.items():
        save(name, 1, sample, 0, steps, atlas5)
print(len(SHOTS) + len(K5), "screens")
