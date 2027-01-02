#!/usr/bin/env python3
"""Drives the site in docs/ in Chrome against a pretend radio. python3 test/browser.py [CPS.dat]"""
import base64, hashlib, io, json, os, subprocess, sys, tempfile, zipfile
from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
FAKE = r"""
const K=[67,79,32,55],cr=d=>{let c=0;for(const b of d){c^=b<<8;for(let i=0;i<8;i++)c=(c&0x8000?c<<1^0x1021:c<<1)&65535}return c};
const ci=d=>d.map((b,i)=>{const x=K[i%4];return x===32||b===0||b===255||b===x||b===(x^255)?b:b^x});
const R=window.R={run:'stock',model:'UV17PRO',nor:new Uint8Array(1<<21).fill(255),flash:new Uint8Array(131072).map((_,i)=>i*13+(i>>9)),pages:{},hits:[],fail:0,lose:0,writes:[],drop:0,out:null,power(){this.run=this.flash[0x1000+920]===0x11?this.run:this.app();this.window=performance.now()+260;this.in=[]},
 app(){const s=String.fromCharCode(...this.flash.subarray(0x1000,0x1800));return this.kind},kind:'stock',in:[],window:0};
for(let i=0;i<64*4;i++)R.nor[0xF000+i]=200-(i&63);
const put=(f)=>{const e=new TextEncoder().encode(f[1]);const b=new Uint8Array(32);const bc=(v,o)=>{for(let i=0;i<4;i++){b[o+i]=(Math.floor(v/10)%10)<<4|v%10;v=Math.floor(v/100)}};bc(f[2],0);bc(f[3],4);b[15]=4;b[12]=5;b.set(e,20);R.nor.set(b,f[0]*32)};
put([0,'W5YJ/STLWTR',14671500,14611500]);put([1,'NOAA 4',16247500,16247500]);put([100,'2M CALLING',14652000,14652000]);
R.nor.set(new TextEncoder().encode('REPEATERS\0\0\0\0\0\0\0'),0xA200);
const send=a=>{const d=Uint8Array.from(a);if(R.out)setTimeout(()=>{try{R.out.enqueue(d)}catch(e){}},1)};
const frame=(c,a)=>{const b=[c,a,0,0],k=cr(b);return[0xAA,...b,k>>8,k&255,0xEF]};
let expect=-1,count=0;
function got(bytes){
  if(R.echo)send(bytes);
  for(const v of bytes)R.in.push(v);
  for(;;){const q=R.in;if(!q.length)return;
    const loader=R.run==='loader'||performance.now()<R.window;
    if(q[0]===0xAA){if(q.length<5)return;const n=q[3]<<8|q[4];if(q.length<n+8)return;const f=q.splice(0,n+8);
      if(!loader){if(f[1]===0x42&&R.kind!=='stock'){R.run=R.kind;R.window=performance.now()+260}continue}
      if((f[n+5]<<8|f[n+6])!==cr(f.slice(1,n+5))){send(frame(f[1],0xE1));continue}
      R.run='loader';R.window=0;
      if(f[1]===0x42){send(frame(0x42,6))}
      else if(f[1]===1){expect=-1;send(frame(1,6))}
      else if(f[1]===4){count=f[5];expect=0;send(frame(4,6))}
      else if(f[1]===3){if(f[2]!==expect||n!==1024){send(frame(3,0xE2));continue}
        if(R.fail&&expect===R.fail){R.fail=0;send(frame(3,0xE3));continue}
        let p=f.slice(5,5+n);const i=expect;if(i>=2&&i<count-2&&i%3){const k=i%3===1?[75,68,72,84]:[82,66,71,73];p=p.map((b,j)=>{const x=k[j%4];return b===0||b===255||b===x||b===(x^255)?b:b^x})}
        R.flash.fill(255,0x1000+i*1024,0x1000+Math.min(i+2,120)*1024);R.flash.set(p,0x1000+i*1024);expect++;
        if(R.lose&&i===R.lose){R.lose=0;continue}
        send(frame(3,6))}
      else if(f[1]===0x45){const s=Array.from(R.flash.subarray(0x1000,0x1000+70000),b=>String.fromCharCode(b)).join('');R.kind=s.includes('KRAKEN BACKUP 1')?'backup':s.includes('KRAKEN 0.14.1 board')?'kraken':'rebuilt';R.run=R.kind;R.window=performance.now()+260}
      continue}
    if(loader&&R.run==='loader'){q.shift();continue}
    if(R.run==='backup'){if(q[0]!==0x4B){q.shift();continue}if(q.length<6)return;const f=q.splice(0,6),a=f[2]|f[3]<<8|f[4]<<16,c=f[1];
      if(R.drop&&Math.random()<R.drop)continue;
      let d;if(c===105)d=[...new TextEncoder().encode('KRAKEN BACKUP 1\0'),0x41,0xC2,0x0F,0x41,0x20,0x40,0x15,0];else d=[...(c===102?R.flash:R.nor).subarray(a,a+256)];
      if(R.flaky&&c===115&&a===0x300)d[5]^=Math.random()*255|1;
      const b=[c,f[2],f[3],f[4],...d],k=cr(b);send([0x4B,0x44,...b,k>>8,k&255]);continue}
    if(R.run==='kraken'&&q[0]===63){q.shift();const at=0x14C000,have=String.fromCharCode(...R.nor.subarray(at,at+8))==='KRAKATL1'?R.nor[at+16]|R.nor[at+17]<<8:0;send(new TextEncoder().encode('KRAKEN 0.14.1 board M4 mhz 96 channels 3 screen 1 chip 0 0 key 0 gps 900 20 1 mv 7900 atlas '+have+' 9861 sats '+(have?R.nor[at+18]:0)+' wx 0\r\n'));continue}
    if(R.run!=='stock'&&R.run!=='kraken'){q.shift();continue}
    if(q[0]===80){if(q.length<16)return;const s=String.fromCharCode(...q.splice(0,16));if(s==='PROGRAMCOLORPROU')send([6]);continue}
    if(q[0]===70){q.shift();send(new Uint8Array(16).fill(1));continue}
    if(q[0]===77){q.shift();send(new TextEncoder().encode(R.model));continue}
    if(q[0]===83){if(q.length<25)return;q.splice(0,25);send([6]);continue}
    if(q[0]===82){if(q.length<4)return;const f=q.splice(0,4),a=f[1]<<8|f[2];let d=[...R.nor.subarray(a,a+64)];send([...f,...(a>=0xF000?d:ci(d))]);continue}
    if(q[0]===0x58){if(q.length<68)return;const f=q.splice(0,68),a=f[1]<<16|f[2]<<8|f[3];if(a<0x14C000||a>=0x1FE000)throw Error('wrote outside the free part');R.sent=(R.sent||0)+1;if(R.miss&&R.sent===R.miss)continue;R.nor.set(f.slice(4),a);send([6]);continue}
    if(q[0]===0x59){if(q.length<4)return;const f=q.splice(0,4),a=f[1]<<16|f[2]<<8|f[3];send([...f,...R.nor.subarray(a,a+64)]);continue}
    if(q[0]===87){if(q.length<68)return;const f=q.splice(0,68),a=f[1]<<8|f[2];if(a>=0xE000)throw Error('wrote calibration');R.writes.push(a);R.nor.set(ci(f.slice(4)),a);send([6]);continue}
    q.shift()}
}
const port={async open(){this.readable=new ReadableStream({start:c=>{R.out=c}});this.writable=new WritableStream({write:d=>got(d)})},async close(){R.out=null},async setSignals(){}};
Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>port}});
const F=window.fetch;window.fetch=async(u,o)=>{if(String(u).includes('kraken-counter')){R.hits.push([(o||{}).method||'GET',String(u).split('.dev')[1]]);return new Response(JSON.stringify({installs:3,models:[{model:'uv17progps',installs:2,updates:0},{model:'uv-32',installs:1,updates:0}]}))}return F(u,o)};
"""
DIST = HERE + "/../../docs/"
SITE = "https://w5adh.github.io/kraken/"
KINDS = {"html": "text/html; charset=utf-8", "json": "application/manifest+json", "js": "text/javascript", "css": "text/css", "png": "image/png", "webp": "image/webp", "svg": "image/svg+xml", "ttf": "font/ttf", "bin": "application/octet-stream"}


def serve(r):
    path = r.request.url.split("?")[0].split("#")[0][len(SITE):] or "index.html"
    if os.path.isfile(DIST + path):
        r.fulfill(body=open(DIST + path, "rb").read(), content_type=KINDS[path.rsplit(".", 1)[1]])
    else:
        missing.append(path)
        r.fulfill(status=404, body="")


missing = []
kraken = open(HERE + "/../../build/kraken.bin", "rb").read()
backup = open(HERE + "/../../build/backup.bin", "rb").read()
tmp = tempfile.mkdtemp()


def start(b, width=1280, at="flash/index.html"):
    c = b.new_context(viewport={"width": width, "height": 900}, accept_downloads=True)
    p = c.new_page()
    p.errors = []
    p.on("pageerror", lambda e: p.errors.append(str(e)))
    p.on("dialog", lambda d: d.accept())
    p.route(SITE + "**", serve)
    p.add_init_script(FAKE)
    p.goto(SITE + at)
    return p


def said(p, i, text, ms=60000):
    p.wait_for_function("([i,t])=>document.getElementById(i).textContent.includes(t)", arg=[i, text], timeout=ms)


def agree(p):
    for i in range(1, 5):
        p.check("#a%d" % i)


def get(p, sel):
    with p.expect_download(timeout=120000) as d:
        p.click(sel)
    path = os.path.join(tmp, d.value.suggested_filename)
    d.value.save_as(path)
    return path


def flash(p):
    return bytes(p.evaluate("Array.from(R.flash)"))


with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox"])
    # the home page and every link on it that stays on the site
    p = start(b, at="index.html")
    p.wait_for_selector("#count:not([hidden])")
    assert p.inner_text("#count") == "3 installs so far: 2 UV-17 Pro GPS, 1 uv-32", p.inner_text("#count")
    assert "v0.14.1" in p.inner_text(".rel") and "2027" in p.inner_text(".rel")
    p.evaluate("document.querySelectorAll('img').forEach(i=>i.loading='eager')"); p.wait_for_load_state("networkidle")
    assert p.evaluate("[...document.images].every(i=>i.naturalWidth>0)"), "a picture is missing"
    m = p.context.new_cdp_session(p); m.send("Page.enable"); got = m.send("Page.getAppManifest"); assert got.get("data") and not got["errors"], got
    wrong = [e["errorId"] for e in m.send("Page.getInstallabilityErrors")["installabilityErrors"] if e["errorId"] not in ("in-incognito", "not-from-secure-origin")]      # those two are this test's own doing
    assert not wrong, wrong                               # a phone can add it as an app
    links = p.evaluate("[...new Set([...document.querySelectorAll('a[href]')].map(a=>a.href.split('#')[0]).filter(h=>h.startsWith(location.origin)))]")
    for l in links: assert os.path.isfile(DIST + (l[len(SITE):] or "index.html")), l
    p.screenshot(path="/tmp/home1.png", full_page=True)
    p.click("nav a:has-text('Flasher')"); p.wait_for_url("**/flash/index.html")
    assert p.evaluate("s1.inert&&s2.inert&&s3.inert&&s4.inert")
    p.screenshot(path="/tmp/site1.png")
    agree(p)
    original = flash(p)
    p.click("#bCon"); said(p, "m1", "Go to step 2")
    assert p.evaluate("s3.inert&&s4.inert"), "steps opened too early"
    f = get(p, "#bSet"); said(p, "m2", "Saved 3 channels")
    assert json.load(open(f))["zones"][0]["channels"][0]["name"] == "W5YJ/STLWTR"
    assert flash(p) == original
    # full backup, with one lost answer and a few dropped replies
    p.evaluate("R.drop=0.002")
    with p.expect_download(timeout=240000) as d:
        p.click("#bBak"); said(p, "m3", "switch the radio off, then on"); p.wait_for_timeout(700); p.evaluate("R.power()")
    z = os.path.join(tmp, "b.zip"); d.value.save_as(z); said(p, "m3", "matched against step 2", 240000)
    a = zipfile.ZipFile(z); assert a.testzip() is None
    fw = a.read("firmware.bin")
    assert fw[:0x1000] == original[:0x1000] and fw[0x1800:] == original[0x1800:] and fw[0x1000:0x1000 + len(backup)] == backup
    assert a.read("memory.bin") == bytes(p.evaluate("Array.from(R.nor)")) and p.evaluate("s4.inert"), "install opened before the file was proved"
    open(tmp + "/wrong.zip", "wb").write(open(z, "rb").read()[:-1] + b"\1")
    p.set_input_files("#fBak", tmp + "/wrong.zip"); said(p, "m3", "isn't the backup")
    assert p.evaluate("s4.inert")
    p.set_input_files("#fBak", z); said(p, "m3", "hasn't been checked against"); assert p.evaluate("s4.inert")
    import hashlib
    p.evaluate("k=>{KRAKEN.models[0].known.push(k)}", {"name": "the test radio", "size": 118872, "sha256": hashlib.sha256(original[0x1800:0x1000 + 118872]).hexdigest()})
    p.set_input_files("#fBak", z); said(p, "m3", "it's good")
    p.evaluate("R.lose=20;R.fail=40")
    p.click("#bIns"); said(p, "m4", "found 3 channels", 90000)
    assert flash(p)[0x1000:0x1000 + len(kraken)] == kraken
    assert ["POST", "/hit?model=uv17progps&version=0.14.1"] in p.evaluate("R.hits")
    p.wait_for_function("!s4.inert"); p.click("#bIns"); p.wait_for_timeout(500); said(p, "m4", "found 3 channels", 90000)
    p.wait_for_function("R.hits.filter(h=>h[0]==='POST').length===2")
    assert p.evaluate("R.hits.filter(h=>h[0]==='POST')[1][1]").endswith("&update=1")
    # the original again, and the backup made earlier: no second copy needed; another radio's backup is refused
    q = start(b); agree(q); q.evaluate("k=>{KRAKEN.models[0].known.push(k)}", {"name": "the test radio", "size": 118872, "sha256": hashlib.sha256(original[0x1800:0x1000 + 118872]).hexdigest()})
    q.evaluate("([m,n])=>{R.flash.set(m);R.nor.set(n)}", [list(original), list(a.read("memory.bin"))])
    q.click("#bCon"); said(q, "m1", "Go to step 2"); get(q, "#bSet"); said(q, "m2", "Saved 3 channels"); assert q.evaluate("s4.inert")
    mem = bytearray(a.read("memory.bin")); mem[0xF005] ^= 1
    with zipfile.ZipFile(tmp + "/other.zip", "w") as o: o.writestr("firmware.bin", fw); o.writestr("memory.bin", bytes(mem))
    q.set_input_files("#fBak", tmp + "/other.zip"); said(q, "m3", "isn't from this radio"); assert q.evaluate("s4.inert")
    q.set_input_files("#fBak", z); said(q, "m3", "it's good"); q.click("#bIns"); said(q, "m4", "switch the radio off, then on"); q.wait_for_timeout(500); q.evaluate("R.power()"); said(q, "m4", "Kraken is running", 90000)
    assert flash(q)[0x1000:0x1000 + len(kraken)] == kraken
    print("install: check, save, back up, prove, install and update all worked; lost and refused pages were recovered")

    # channels: read, edit, write only what changed
    radio = p.evaluate("[Array.from(R.nor),R.kind]"); p.click("nav a:has-text('Codeplug')"); p.wait_for_url("**/codeplug/index.html"); p.evaluate("([n,k])=>{R.nor.set(n);R.kind=R.run=k}", radio); p.click("#cRead"); said(p, "mc", "Read 3 channels")
    p.fill("#c0name", "w5yj/okc"); p.keyboard.press("Tab")
    p.fill("#c0tt", "88.5"); p.keyboard.press("Tab")
    p.fill("#c1rx", "999"); p.keyboard.press("Tab")
    p.click("#cWrite"); said(p, "mc", "Channel 2 in REPEATERS: The radio can't receive on 999")
    p.click("#cUndo"); p.evaluate("R.writes=[]")
    get(p, "#cWrite"); said(p, "mc", "Written and checked")
    assert p.evaluate("R.writes") == [0], p.evaluate("R.writes")
    n = bytes(p.evaluate("Array.from(R.nor.subarray(0,64))"))
    assert n[20:32] == b"W5YJ/OKC".ljust(12, b"\0") and n[10:12] == (885).to_bytes(2, "little") and n[12] == 5 and n[32 + 20:32 + 26] == b"NOAA 4"
    p.click("#cWrite"); said(p, "mc", "already has these")
    assert p.inner_text("#rows tr:nth-child(2) small") == "Listen only"
    p.click("#cAdd"); p.fill("#c2name", "TEST"); p.keyboard.press("Tab"); p.fill("#c2rx", "446"); p.keyboard.press("Tab")
    assert p.input_value("#c2tx") == "446.000"
    p.click("#c2up"); assert p.input_value("#c1name") == "TEST"
    p.check("#c1ch"); p.select_option("#cMove", "3"); said(p, "mc", "Moved 1")
    csv = get(p, "#cCsv"); p.set_input_files("#cOpen", csv); said(p, "mc", "with 4 channels")
    if len(sys.argv) > 1:
        p.set_input_files("#cOpen", sys.argv[1]); said(p, "mc", "with 562 channels")
        p.locator("#zones button").nth(1).click()
    p.wait_for_timeout(300); p.screenshot(path="/tmp/site2.png")
    assert not p.errors, p.errors
    print("channels: read, edit, check, undo, write, move, CSV" + (" and CPS file" if len(sys.argv) > 1 else "") + " worked; only the changed block was written")

    # emulator: the editor's channels, keys, calls, talking and the listen-only rule
    p.click("#cTry"); p.wait_for_url("**/emulator/index.html#mine"); said(p, "me", "Showing your")
    label = lambda: p.get_attribute("#lcd", "aria-label")
    shot = lambda: p.evaluate("lcd.toDataURL()")
    p.wait_for_function("lcd.getAttribute('aria-label').includes('Home')")
    p.screenshot(path="/tmp/site4.png")
    p.click("#rx"); assert "Receiving" in label(); p.click("#rx"); assert "Home" in label()
    h = shot(); p.click(".top button:nth-child(4)"); assert shot() != h and "Home" in label(); p.click(".top button:nth-child(4)"); p.evaluate("Math.random=()=>0"); p.click("#gone"); p.click(".top button:nth-child(1)"); [p.click(".top button:nth-child(3)") for _ in range(7)]; p.click(".top button:nth-child(1)"); assert "Missed" in label(), label(); p.screenshot(path="/tmp/emu.png"); p.click(".top button:nth-child(1)"); assert "Home" in label()
    for _ in range(1): p.click(".top button:nth-child(1)")
    for _ in range(11): p.click(".top button:nth-child(3)")
    p.click(".top button:nth-child(1)"); assert "GPS" in label(), label(); g = shot(); p.click("#sky"); p.wait_for_timeout(1500); assert shot() != g; p.click("#sky")
    p.click(".top button:nth-child(4)"); p.click(".top button:nth-child(3)"); p.click(".top button:nth-child(1)"); assert "Clock" in label(), label(); p.click(".top button:nth-child(4)"); p.click(".top button:nth-child(4)"); assert "Home" in label()
    p.click("#eDemo")                                     # the missed call may have been in a zone with one channel
    # typing: a frequency to talk on, saved as a channel; a broadcast station; the group
    pad = lambda t: [p.click("#pad button[aria-label='%s']" % c) for c in t]; top = lambda n, t=1: [p.click(".top button:nth-child(%d)" % n) for _ in range(t)]
    pad("14658"); assert "Frequency" in label(), label(); top(1); assert "Tuned" in label(), label()
    b0 = p.locator("#ptt").bounding_box(); p.mouse.move(b0["x"] + 20, b0["y"] + 20); p.mouse.down(); assert "Transmitting" in label(); p.mouse.up(); assert "Tuned" in label()
    top(1); assert "Edit channel" in label(), label(); top(1); assert "Name" in label(); pad("2"); top(1); top(2); top(1); assert "Save in" in label(), label(); top(1); assert "Home" in label(), label(); p.screenshot(path="/tmp/emu_saved.png")
    p.keyboard.type("1011"); top(1); assert "FM radio" in label(), label(); h = shot(); top(1); p.wait_for_timeout(1800); assert shot() != h; p.screenshot(path="/tmp/emu_fm.png"); top(4, 2); assert "Home" in label(), label()
    p.click("#mate"); top(1); top(3, 9); top(1); assert "My group" in label(), label(); top(1); assert "Group member" in label(), label(); p.screenshot(path="/tmp/emu_mate.png"); top(4, 3); assert "Home" in label(), label()
    p.click("#eDemo")
    p.click(".top button:nth-child(1)"); assert "Menu" in label(); p.keyboard.press("Escape"); assert "Home" in label()
    h = shot(); p.click("[data-k='8']"); assert shot() != h; p.click("[data-k='8']"); p.click("[data-k='7']"); assert "Home" in label(); p.click("[data-k='7']")
    p.click("#pad button:nth-child(10)"); assert "Quick" in label(), label(); h = shot(); p.click("#pad button:nth-child(1)"); assert shot() != h; p.click(".top button:nth-child(4)"); assert "Home" in label()
    p.click(".top button:nth-child(1)"); [p.click(".top button:nth-child(3)") for _ in range(6)]; p.click(".top button:nth-child(1)"); assert "Band scope" in label(), label()
    p.wait_for_timeout(1500); p.click(".top button:nth-child(1)"); assert "Tuned" in label(), label(); p.click(".top button:nth-child(4)"); assert "Band scope" in label(); [p.click(".top button:nth-child(4)") for _ in range(2)]; assert "Home" in label()
    p.click(".top button:nth-child(1)"); [p.click(".top button:nth-child(3)") for _ in range(2)]; p.wait_for_timeout(1500); p.click(".top button:nth-child(1)"); assert "Near me" in label(), label()
    h = shot(); p.click(".top button:nth-child(3)"); assert shot() != h; p.click(".top button:nth-child(1)"); assert "Tuned" in label(); [p.click(".top button:nth-child(4)") for _ in range(3)]; assert "Home" in label(), label()
    p.click(".top button:nth-child(1)"); [p.click(".top button:nth-child(3)") for _ in range(4)]; p.click(".top button:nth-child(1)"); assert "Satellites" in label(), label()
    p.wait_for_timeout(2500); p.click(".top button:nth-child(1)"); p.wait_for_timeout(3500); assert "Satellite" in label(); p.screenshot(path="/tmp/globe.png"); h = shot(); p.click(".top button:nth-child(3)"); assert shot() != h; [p.click(".top button:nth-child(4)") for _ in range(3)]; assert "Home" in label(), label()
    p.click("#wx"); assert "Weather warning" in label(), label(); p.screenshot(path="/tmp/wx.png"); p.click(".top button:nth-child(4)"); p.click(".top button:nth-child(4)"); assert "Home" in label(), label()
    p.click("#eDemo")
    b1 = p.locator("#ptt").bounding_box(); p.mouse.move(b1["x"] + 20, b1["y"] + 20); p.mouse.down(); assert "Transmitting" in label(); p.mouse.up(); assert "Home" in label()
    for _ in range(2): p.click(".top button:nth-child(2)")
    p.mouse.move(b1["x"] + 20, b1["y"] + 20); p.mouse.down(); assert "Listen only" in label(), label(); p.mouse.up()
    assert not p.errors, p.errors
    print("emulator: own channels, keys, keypad, calls, talking and the NOAA lock worked")

    # things that must stop
    p = start(b); agree(p); p.evaluate("R.model='UV32'"); p.click("#bCon"); said(p, "m1", "not a UV-17 Pro GPS"); assert p.evaluate("s2.inert&&s3.inert&&s4.inert")
    p.evaluate("R.model='UV17PRO';R.run='off'"); p.click("#bCon"); said(p, "m1", "didn't answer")
    p.evaluate("R.run='stock';R.flaky=1"); p.click("#bCon"); said(p, "m1", "step 2"); get(p, "#bSet"); said(p, "m2", "Saved")
    p.click("#bBak"); said(p, "m3", "off, then on"); p.click("#bStop"); said(p, "m3", "Stopped. Nothing was changed"); assert flash(p) == original
    p.click("#bBak"); said(p, "m3", "off, then on"); p.wait_for_timeout(500); p.evaluate("R.power()"); said(p, "m3", "came out different", 240000); assert p.evaluate("s4.inert")
    open(tmp + "/x.kdhx", "wb").write(kraken); open(tmp + "/junk.bin", "wb").write(b"\0" * 5000)
    p.evaluate("document.querySelectorAll('details').forEach(d=>d.open=true)"); p.check("#aBack")
    p.set_input_files("#fBack", tmp + "/x.kdhx"); p.click("#bBack"); said(p, "m6", "can't be loaded")
    p.set_input_files("#fBack", tmp + "/junk.bin"); p.click("#bBack"); said(p, "m6", "not a program")
    print("refusals: other models, no answer, stopping, unsteady copies, .kdhx and junk files all stopped safely")
    # a radio left dark half way: the loader still takes Kraken
    p = start(b); agree(p); p.evaluate("R.kind='dead';R.run='dead'"); p.click("#bStuck"); said(p, "m1", "off, then on"); p.wait_for_timeout(400); p.evaluate("R.power()"); said(p, "m1", "loader is waiting")
    p.click("#bIns"); said(p, "m4", "Kraken is running", 90000); assert flash(p)[0x1000:0x1000 + len(kraken)] == kraken
    # original restored from a rebuilt file (made here by joining the original's first pages back on)
    whole = original[0x1000:0x1000 + 118872]
    whole = (0x200075E8).to_bytes(4, "little") + (0x08001279).to_bytes(4, "little") + whole[8:]
    open(tmp + "/stock.bin", "wb").write(whole)
    p.evaluate("document.querySelectorAll('details').forEach(d=>d.open=true)"); p.check("#aBack"); p.set_input_files("#fBack", tmp + "/stock.bin"); p.click("#bBack"); said(p, "m6", "Written", 90000)
    assert flash(p)[0x1000:0x1000 + len(whole)] == whole
    assert not p.errors, p.errors
    print("recovery: a dark radio took Kraken, and a rebuilt original loaded byte for byte")
    # the map and the repeaters: from the web, from a file, with a lost byte on the way, and into the free part of memory only
    p = start(b, at="places/index.html")
    list_ = [dict(callsign="W5AAA", latitude=35.2226, longitude=-97.4395, city="Norman, OK USA", mode="FM", encode="141.3", decode="", frequency=146880000, offset=-600000, operational=1),
             dict(callsign="W5BBB", latitude=35.4, longitude=-97.5, city="Moore", mode="DMR", encode="", decode="", frequency=443000000, offset=5000000, operational=1),
             dict(callsign="W5CCC", latitude=35.5, longitude=-97.6, city="Oklahoma City", mode="FM", encode="", decode="", frequency=444100000, offset=5000000, operational=1)]
    json.dump(list_, open(tmp + "/v1.json", "w")); p.set_input_files("#fList", tmp + "/v1.json"); said(p, "m1", "2 repeaters from Hearham")
    p.route("https://celestrak.org/**", lambda r: r.abort()); p.click("#bOrb"); said(p, "m3", "couldn't be reached"); assert p.evaluate("ownOrb.open")
    p.unroute("https://celestrak.org/**"); orb = open(HERE + "/../sample-orbits.txt").read().splitlines()
    p.route("https://celestrak.org/**", lambda r: r.fulfill(body="\r\n".join(l for i, l in enumerate(orb) if orb[i - i % 3 + 1][2:7] in r.request.url), headers={"access-control-allow-origin": "*"})); p.click("#bOrb"); said(p, "m3", "SO-50, ISS, AO-123, PO-101")
    p.click("#bSend"); said(p, "m2", "Kraken didn't answer")
    p.evaluate("R.run=R.kind='kraken';R.miss=900;R.was=R.nor.slice()"); p.click("#bSend"); said(p, "m2", "Done. The radio has 4 satellites, 2 repeaters and every US county", 240000)
    nor = bytes(p.evaluate("Array.from(R.nor)")); was = bytes(p.evaluate("Array.from(R.was)"))
    rep = nor[0x14C000 + int.from_bytes(nor[0x14C014:0x14C018], "little"):]
    assert nor[:0x14C000] == was[:0x14C000] and nor[0x14C008:0x14C00C] != b"\xff" * 4 and rep[16:28] == b"W5AAANorman".replace(b"AN", b"A\0N"), rep[:32]
    # later, new orbits alone: quick, and nothing else may move
    nor0 = nor; pp = start(b, at="places/index.html"); pp.evaluate("([a])=>{R.nor.set(Uint8Array.from(atob(a),c=>c.charCodeAt(0)));R.run=R.kind='kraken'}", [base64.b64encode(nor0).decode()])
    open(tmp + "/orb.txt", "w").write("SB KEPS @ AMSAT\nAMSAT Orbital Elements\n" + "\n".join(orb[:6]) + "\n/EX\n"); pp.set_input_files("#fOrb", tmp + "/orb.txt"); said(pp, "m3", "SO-50, ISS"); pp.click("#bSend"); said(pp, "m2", "Done. The radio has 2 satellites, 2 repeaters and every US county", 60000)
    nor1 = bytes(pp.evaluate("Array.from(R.nor)")); at = 0x14C000 + int.from_bytes(nor1[0x14C018:0x14C01C], "little")
    assert pp.evaluate("R.sent") < 30 and nor1[0x14C012] == 2 and nor1[:0x14C012] == nor0[:0x14C012] and nor1[0x14C014:at] == nor0[0x14C014:at] and nor1[at + 768:] == nor0[at + 768:] and nor1[at:at + 5] == b"SO-50", "new orbits moved something else"
    assert not pp.errors, pp.errors
    open(tmp + "/own.csv", "w").write('Callsign,City,Frequency,Input Freq,Uplink Tone,Lat,Long\n"W5ZZZ","Blanchard",146.7,146.1,100.0,35.14,-97.66\n')
    p.set_input_files("#fList", tmp + "/own.csv"); said(p, "m1", "1 repeater from own.csv")
    open(tmp + "/bad.csv", "w").write("a,b\n1,2\n"); p.set_input_files("#fList", tmp + "/bad.csv"); said(p, "m1", "no column for the callsign")
    assert not p.errors, p.errors
    print("places: the list came from the web or a file, and the map went in past a lost byte without touching anything else")
    for w in (360, 390, 760, 1000):
        for at in ("index.html", "flash/index.html", "codeplug/index.html", "emulator/index.html", "places/index.html"):
            p = start(b, w, at)
            assert p.evaluate("document.documentElement.scrollWidth<=innerWidth"), (at, w, "scrolls sideways")
            assert not p.errors, p.errors
            if w == 390: p.evaluate("document.querySelectorAll('img').forEach(i=>i.loading='eager')"); p.wait_for_load_state("networkidle"); p.screenshot(path="/tmp/ph-%s.png" % at.split("/")[0].replace(".html", ""), full_page=True)
    p = start(b, 390, "index.html"); p.click("#navb"); p.click("nav a:has-text('Emulator')"); p.wait_for_url("**/emulator/index.html")
    assert not missing, missing
    print("site: home page, links, pictures and the phone menu all worked at four widths")
    b.close()
