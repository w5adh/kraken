#!/usr/bin/env python3
"""The site with a pretend UV-K5 Plus: install from Baofeng's firmware and from Capsule+, the lettering, the clock, places, channels and the emulator."""
import json, os, re, tempfile
from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
src = open(HERE + "/browser.py").read()
FAKE = re.search(r'FAKE = r"""(.*?)"""', src, re.S)[1]


def swap(a, b):
    global FAKE
    assert FAKE.count(a) == 1, a
    FAKE = FAKE.replace(a, b)


swap("model:'UV17PRO'", "model:'5RHNRF'")
swap("s.includes('KRAKEN 0.14.1 board')", "s.includes('KRAKEN 0.14.1 board')&&s.includes(' k5plus art ')")
swap("if(f[1]===0x42&&R.kind!=='stock')", "if(f[1]===0x42&&R.kind==='kraken')")
swap("if(s==='PROGRAMCOLORPROU')send([6]);continue}", "if(s==='PROGRAMBFNORMALU'?R.run==='stock':s==='PROGRAMCOLORPROU'&&R.run==='kraken')send([6]);continue}")
swap("if(R.run!=='stock'&&R.run!=='kraken'){q.shift();continue}", "if(R.run==='plus'){if(q[0]===80&&q.length>=13&&String.fromCharCode(...q.slice(0,13))==='PROGRAMBF-5RH'){q.splice(0,13);send([6]);continue}if(q[0]===80&&q.length<13)return;if(q[0]===0xA6)R.ended=1;q.shift();continue}if(R.run!=='stock'&&R.run!=='kraken'){q.shift();continue}if(q[0]===84&&R.run==='kraken'){if(q.length<7)return;R.clock=q.splice(0,7);send([6]);continue}")
swap(" gps 900 20 1", "")
swap("' wx 0\\r\\n'", "' wx 0 k5plus art '+(R.nor[0x1F0000]===0x4B&&R.nor[0x1F0000+4]===R.flash[R.idAt]&&R.nor[0x1F0000+5]===R.flash[R.idAt+1]?1:0)+' places '+(have||R.nor[at]===75?R.nor[at+36]:0)+' time 0\\r\\n'")
swap("a>=0x1FE000)throw", "a>=0x1FF000||a>>12===0x1EF||a>>12===0x1EE)throw")
swap("if(a>=0xE000)throw", "if(a>=0xE000||R.run!=='kraken')throw")
ns = {}
exec(src[src.index('DIST = HERE'):src.index('missing = []')].replace("def serve(r):", "missing = []\ndef serve(r):"), {"HERE": HERE, "os": os}, ns)
import types
DIST, SITE = ns["DIST"], ns["SITE"]
serve = types.FunctionType(ns["serve"].__code__, {**globals(), **ns, "os": os, "open": open})
fw, art = (open(HERE + "/../../build/k5plus%s.bin" % x, "rb").read() for x in ("", "-art"))
ID_AT = 0x1000 + fw.index(art[4:8])                       # the number the program expects its lettering to have
tmp = tempfile.mkdtemp()


def start(b, at, width=1280, state=None):
    c = b.new_context(viewport={"width": width, "height": 900}, accept_downloads=True, geolocation={"latitude": 35.1376, "longitude": -97.6614}, permissions=["geolocation"], timezone_id="America/Chicago")
    p = c.new_page()
    p.errors = []
    p.on("pageerror", lambda e: p.errors.append(str(e)))
    p.on("dialog", lambda d: d.accept())
    p.route(SITE + "**", serve)
    p.add_init_script("localStorage.getItem('kraken-radio')||localStorage.setItem('kraken-radio','k5plus');" + FAKE + "R.idAt=%d;" % ID_AT)
    p.goto(SITE + at)
    if state:
        p.evaluate("([n,f,k])=>{R.nor.set(n);R.flash.set(f);R.run=R.kind=k}", state)
    return p


def said(p, i, text, ms=90000):
    try:
        p.wait_for_function("([i,t])=>document.getElementById(i).textContent.includes(t)", arg=[i, text], timeout=ms)
    except Exception:
        raise SystemExit("wanted %r in %s, it says %r\n%s" % (text, i, p.inner_text("#" + i), p.text_content("#log")))


def agree(p):
    for i in (1, 2, 3, 4, 5):
        p.check("#a%d" % i)


def install(p):
    p.click("#bIns")
    if p.evaluate("R.kind") != "kraken":
        said(p, "m4", "side keys"); p.wait_for_timeout(500); p.evaluate("R.power()")
    said(p, "m4", "found 3 channels")
    f = bytes(p.evaluate("Array.from(R.flash)")); n = bytes(p.evaluate("Array.from(R.nor)"))
    assert f[0x1000:0x1000 + len(fw)] == fw and n[0x1F0000:0x1F0000 + len(art)] == art
    c = p.evaluate("R.clock"); days = c[1] | c[2] << 8
    assert c[6] == 1 and days > 9800 and "Places page" in p.inner_text("#m4"), c


with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox"])
    p = start(b, "flash/index.html")
    assert p.evaluate("s3.hidden&&s1.inert")
    for i in (1, 2, 3, 4): p.check("#a%d" % i)
    assert p.evaluate("s1.inert"), "the board wasn't confirmed, yet it opened"
    p.check("#a5"); p.screenshot(path="/tmp/k5flash.png", full_page=True)
    p.click("#bCon"); said(p, "m1", "Go to step 2"); assert p.evaluate("s4.inert")
    with p.expect_download() as d: p.click("#bSet")
    said(p, "m2", "Saved 3 channels"); d.value.save_as(tmp + "/k5.json")
    assert json.load(open(tmp + "/k5.json"))["zones"][0]["channels"][0]["name"] == "W5YJ/STLWTR"
    was = bytes(p.evaluate("Array.from(R.nor.subarray(0,0x10000))")); install(p)
    assert bytes(p.evaluate("Array.from(R.nor.subarray(0,0x10000))")) == was, "the channels or the calibration changed"
    p.wait_for_function("R.hits.some(h=>h[1]==='/hit?model=k5plus&version=0.14.1')")
    p.wait_for_function("!s4.inert"); p.evaluate("R.sent=0"); p.click("#bIns"); p.wait_for_timeout(500); said(p, "m4", "found 3 channels"); assert p.evaluate("R.sent") == 0, "an update sent lettering that was already there"
    assert not p.errors, p.errors
    state = p.evaluate("[Array.from(R.nor),Array.from(R.flash),'kraken']")
    # from Capsule+, and things that must stop
    q = start(b, "flash/index.html"); agree(q); q.evaluate("R.kind=R.run='plus'"); q.click("#bCon"); said(q, "m1", "runs Capsule+"); assert q.evaluate("R.ended") == 1; install(q); assert not q.errors, q.errors
    for name in ("UV17PRO", "UV32", "5RHNRFB"):
        q = start(b, "flash/index.html"); agree(q); q.evaluate("m=>{R.model=m}", name); q.click("#bCon"); said(q, "m1", "not a UV-K5 Plus"); assert q.evaluate("s2.inert&&s4.inert")
    q = start(b, "flash/index.html", state=state); q.select_option("#model", "uv17progps"); assert q.evaluate("!s3.hidden"); [q.check("#a%d" % i) for i in (1, 2, 3, 4)]
    q.click("#bCon"); said(q, "m1", "not for the UV-17 Pro GPS"); assert q.evaluate("s4.inert"), "the wrong radio's file could be installed"
    print("UV-K5 Plus install: from Baofeng's firmware and from Capsule+, with lettering and clock; wrong radios and boards refused")
    # places
    p = start(b, "places/index.html", state=state)
    p.click("#bSend"); said(p, "m2", "Add at least one place")
    p.click("#bHere"); said(p, "m4", "Filled in Home"); assert p.input_value("#p0at") == "35.1376, -97.6614"
    p.click("#bAdd"); p.fill("#p1name", "Lake"); p.fill("#p1at", "nowhere"); p.keyboard.press("Tab"); p.click("#bSend"); said(p, "m2", "Place 2 needs"); p.fill("#p1at", "EM15"); p.keyboard.press("Tab")
    p.set_input_files("#fOrb", HERE + "/../sample-orbits.txt"); said(p, "m3", "SO-50")
    open(tmp + "/own.csv", "w").write('Callsign,City,Frequency,Input Freq,Uplink Tone,Lat,Long\n"W5ZZZ","Blanchard",146.7,146.1,100.0,35.14,-97.66\n'); p.set_input_files("#fList", tmp + "/own.csv"); said(p, "m1", "1 repeater")
    p.screenshot(path="/tmp/k5places.png", full_page=True)
    p.click("#bSend"); said(p, "m2", "2 places, 4 satellites, 1 repeater and every US county. Its clock is set")
    n = bytes(p.evaluate("Array.from(R.nor)")); at = 0x14C000; w = lambda o: int.from_bytes(n[at + o:at + o + 4], "little"); pl = at + w(28)
    assert n[at + 36] == 2 and n[pl:pl + 4] == b"Home" and int.from_bytes(n[pl + 12:pl + 16], "little", signed=True) == 351376 and int.from_bytes(n[pl + 48:pl + 52], "little", signed=True) == -970000, n[pl:pl + 64]
    assert n[at + w(20) + 16:at + w(20) + 21] == b"W5ZZZ"
    # later: one more place alone is quick, and the satellites and repeaters stay
    state[0] = list(n); store = p.evaluate("localStorage.getItem('kraken-places')")
    q = start(b, "places/index.html", state=state); q.evaluate("s=>localStorage.setItem('kraken-places',s)", store); q.reload(); q.evaluate("([n,f,k])=>{R.nor.set(n);R.flash.set(f);R.run=R.kind=k}", state)
    q.click("#bAdd"); q.fill("#p2name", "Work"); q.fill("#p2at", "35.4676 -97.5164"); q.keyboard.press("Tab"); q.click("#bSend"); said(q, "m2", "3 places, 4 satellites, 1 repeater")
    m = bytes(q.evaluate("Array.from(R.nor)"))
    assert q.evaluate("R.sent") < 30 and m[at + 36] == 3 and m[pl + 64:pl + 68] == b"Work" and m[at + w(24):pl] == n[at + w(24):pl] and m[at + w(20):] == n[at + w(20):] and m[at + 64:at + w(24)] == n[at + 64:at + w(24)], "something else moved"
    q.evaluate("R.clock=null"); q.click("#bClk"); said(q, "m5", "The clock is set"); assert q.evaluate("R.clock[6]") == 1
    assert not p.errors + q.errors, p.errors + q.errors
    print("places: typed, found by the browser and by grid; added later in %d blocks; clock set" % q.evaluate("R.sent"))
    # channels
    p = start(b, "codeplug/index.html", state=state); p.click("#cRead"); said(p, "mc", "Read 3 channels"); p.fill("#c0name", "TEST"); p.keyboard.press("Tab"); p.evaluate("R.writes=[]")
    with p.expect_download(): p.click("#cWrite")
    said(p, "mc", "its clock is set"); assert p.evaluate("R.writes") == [0]
    q = start(b, "codeplug/index.html"); q.click("#cRead"); said(q, "mc", "works with Kraken only")
    # emulator
    p = start(b, "emulator/index.html"); p.wait_for_function("lcd.getAttribute('aria-label').includes('Home')"); p.wait_for_timeout(1500)
    label = lambda: p.get_attribute("#lcd", "aria-label"); key = lambda n, t=1: [p.click(".top button:nth-child(%d)" % n) for _ in range(t)]
    assert p.evaluate("lcd.width") == 160
    p.click("text=V/M"); assert "Tuned" in label(), label(); p.click("text=V/M"); assert "Home" in label(), label(); p.click("text=V/M", delay=800); assert "Zones" in label(), label(); key(4, 2); p.click("text=BAND"); assert "Band scope" in label(); key(4)
    while "Home" not in label(): key(4)
    key(1); key(3, 11); key(1); assert "Places" in label(), label(); p.screenshot(path="/tmp/k5emu.png"); key(1)
    while "Home" not in label(): key(4)
    key(1); key(3, 12); key(1); assert "Clock" in label()
    while "Home" not in label(): key(4)
    p.click("#wx"); assert "Weather warning" in label(), label(); p.screenshot(path="/tmp/k5wx.png"); key(4, 2); assert "Home" in label()
    p.select_option("#model", "uv17progps"); p.wait_for_timeout(1500); assert p.evaluate("lcd.width") == 148
    assert not p.errors, p.errors
    for w in (360, 1000):
        for at_ in ("flash/index.html", "places/index.html", "emulator/index.html", "codeplug/index.html"):
            p = start(b, at_, w); assert p.evaluate("document.documentElement.scrollWidth<=innerWidth"), (at_, w); assert not p.errors, p.errors
            if w == 360 and "places" in at_: p.screenshot(path="/tmp/k5ph.png", full_page=True)
    print("channels, emulator and narrow screens all right")
    b.close()
