#!/usr/bin/env python3
"""The Phone page with a pretend Bluetooth radio that says what the real firmware said in the emulator: python3 site/test/phone.py PHONE.bin PICTURES"""
import base64, functools, http.server, os, sys, threading
from playwright.sync_api import sync_playwright
DOCS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "docs")
raw = open(sys.argv[1], "rb").read(); out = sys.argv[2]


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass


srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=DOCS)); threading.Thread(target=srv.serve_forever, daemon=True).start()
FAKE = """window.W=[];window.P=[];{const raw=Uint8Array.from(atob('%s'),c=>c.charCodeAt(0));
const dev=new EventTarget();let fails=1;dev.name='Kraken';
const rx={async startNotifications(){if(fails-->0)throw new Error('GATT Error: Not supported.');let i=0;const go=()=>{if(!dev.gatt.connected)return;for(let k=0;k<6&&i<raw.length;k++,i+=20)P.say(raw.slice(i,i+20));if(i<raw.length)setTimeout(go,2);else P.done=1};setTimeout(go,10)}};
P.say=b=>rx.oncharacteristicvaluechanged({target:{value:new DataView(Uint8Array.from(b).buffer)}});
const tx={async writeValueWithResponse(b){W.push(...b)}};
dev.gatt={connected:false,async connect(){this.connected=true;return{getPrimaryService:async()=>({getCharacteristic:async u=>u.startsWith('6e400003')?rx:tx})}},disconnect(){this.connected=false;dev.ongattserverdisconnected()}};
Object.defineProperty(navigator,'bluetooth',{value:{requestDevice:async()=>dev},configurable:true});}""" % base64.b64encode(raw).decode()


def sent(p):
    w = bytes(p.evaluate("W")); r = []
    while w: r.append((chr(w[0]), w[2:2 + w[1]])); w = w[2 + w[1]:]
    return r


with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox"])
    url = "http://127.0.0.1:%d/phone/index.html" % srv.server_address[1]
    for name, size in (("phone", (390, 844)), ("desk", (1200, 900))):
        c = b.new_context(viewport=dict(width=size[0], height=size[1]), device_scale_factor=2, geolocation=dict(latitude=35.1376, longitude=-97.6614), permissions=["geolocation"])
        p = c.new_page(); errors = []; p.on("pageerror", lambda e: errors.append(str(e))); p.add_init_script(FAKE); p.goto(url)
        assert p.locator("nav a", has_text="Phone").count() == 0; p.screenshot(path=out + "/%s0.png" % name)
        p.click("#bCon"); p.wait_for_function("P.done", timeout=20000); p.wait_for_timeout(300)
        assert p.is_visible("#papp") and p.inner_text("#pcall") == "W5ADH", p.inner_text("#pcall")
        k = sent(p); assert k[0][0] == "t" and k[0][1][5] < 32 and ("z", b"") in k and ("w", b"\x02") in k, k
        p.screenshot(path=out + "/%s1.png" % name)
        p.click("#pkeys button:has-text('Menu')"); p.click("#t1"); p.screenshot(path=out + "/%s2.png" % name)
        p.fill("#ptext", "See you at the lake \u2019til 5"); p.click("#pwrite button")
        p.click("#t2"); assert p.locator(".pchans button").count() == 4; p.screenshot(path=out + "/%s3.png" % name)
        p.fill("#pfind", "446"); assert p.locator(".pchans button").count() == 1; p.click(".pchans button"); assert p.get_attribute("#t0", "aria-selected") == "true"
        p.click("#t3"); p.click("#t4"); p.check("#pgps"); p.wait_for_function("document.getElementById('mg').textContent.includes('feet')"); p.screenshot(path=out + "/%s4.png" % name)
        p.fill("#pcs", "k5"); p.click("#pme button"); assert "three to six" in p.inner_text("#mp"); p.fill("#pcs", "k5yyx"); p.click("#pme button"); p.wait_for_timeout(200)
        k = sent(p)
        assert ("k", b"\x02") in k and ("c", bytes([0, 0, 3])) in k and ("m", bytes(4) + b"See you at the lake 'til 5") in k, k
        import struct
        assert ("g", struct.pack("<ii", 351376, -976614)) in k and k[-1][0] == "i", k[-3:]
        w = 0
        for x in "K5YYX\0": w = w * 40 + (ord(x) - 64 if x > "@" else ord(x) - 21 if x > "\0" else 0)
        assert struct.unpack("<I", k[-1][1])[0] == w
        p.evaluate("P.say([0x7a,1]);P.say([0,5]);P.say([0x4e,3,0,0x48,0x69,0x21])"); assert "Hi!" in p.inner_text("#mp"), "a piece in pieces"
        assert p.evaluate("document.documentElement.scrollWidth<=innerWidth"), "too wide"
        p.click("#bOff"); assert p.is_visible("#pconnect") and "Disconnected" in p.inner_text("#mc"); assert not errors, errors
    p = b.new_page(); p.add_init_script("Object.defineProperty(Navigator.prototype,'bluetooth',{value:undefined})"); p.goto(url); assert p.is_visible("#nope") and p.is_disabled("#bCon")
    print("phone page: connects, shows, sends, and says so when a browser can't"); b.close()
