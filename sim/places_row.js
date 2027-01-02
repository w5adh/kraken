// Opening Places must begin on a place, whatever list was open before (it once kept the old list's row). node sim/places_row.js
const fs = require('fs'), a = require('../site/atlas.js');
for (const w of ['k5plus', 'uv22']) {
  const x = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(__dirname + '/../build/' + w + '.wasm')), {}).exports;
  const places = [['Home', 39.1, -94.58], ['Lake', 38.2, -92.63], ['Work', 38.98, -94.67]].map(([name, lat, lon]) => ({ name, lat, lon }));
  new Uint8Array(x.memory.buffer, x.atlas_in(), 300000).set(a.packAtlas({ counties: fs.readFileSync(__dirname + '/../site/data/counties.bin'), reps: [], places, sats: [] }).data); x.atlas_ready();
  x.start(1, 0); x.tick(5000); x.press(3);
  const pic = () => Buffer.from(new Uint8Array(x.memory.buffer, x.draw(), x.width() * 512)).toString('base64');
  const go = n => { x.press(2); for (let i = 0; i < n; i++) x.press(1); x.press(2); };
  go(11); const first = pic(); x.press(3); x.press(3);
  go(14); for (let i = 0; i < 11; i++) x.press(1); x.press(3); x.press(3);
  go(11); if (pic() !== first) { console.log(w, 'FAILED: Places opened on another row'); process.exit(1); }
  console.log(w, 'Places opens on its own first row');
}
