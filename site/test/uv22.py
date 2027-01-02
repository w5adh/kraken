#!/usr/bin/env python3
"""The site with a pretend UV-22: the full backup, install with lettering and clock, updates, refusals, places, channels and the emulator."""
import hashlib, os, re, types, zipfile

MINE = open(os.path.dirname(os.path.abspath(__file__)) + "/k5plus.py").read()
exec(MINE[:MINE.index("swap(\"model:'UV17PRO'\"")])                          # its imports, and the pretend radio
VERSION = "0.14.0"
swap("model:'UV17PRO'", "model:'UV22    +L00000'")
swap("flash:new Uint8Array(131072)", "flash:new Uint8Array(65536)")
swap("s.includes('KRAKEN %s board')" % VERSION, "s.includes('KRAKEN %s board')&&s.includes(' uv22 art ')" % VERSION)
swap("if(s==='PROGRAMCOLORPROU')send([6]);continue}", "if(s==='PROGRAMBFNORMALU'?R.run==='stock':s==='PROGRAMCOLORPROU'&&R.run==='kraken')send([6]);continue}")
swap("if(R.run!=='stock'&&R.run!=='kraken'){q.shift();continue}", "if(R.run!=='stock'&&R.run!=='kraken'){q.shift();continue}if(q[0]===84&&R.run==='kraken'){if(q.length<7)return;R.clock=q.splice(0,7);send([6]);continue}")
swap(" gps 900 20 1", "")
swap("' wx 0\\r\\n'", "' wx 0 uv22 art '+(R.nor[0x1F0000]===0x4B&&R.nor[0x1F0000+4]===R.flash[R.idAt]&&R.nor[0x1F0000+5]===R.flash[R.idAt+1]?1:0)+' places '+(have?R.nor[at+36]:0)+' time 0\\r\\n'")
swap("a>=0x1FE000)throw", "a>=0x1FF000||a>>12===0x1EF||a>>12===0x1EE)throw")
swap("if(a>=0xE000)throw", "if(a>=0xE000||R.run!=='kraken')throw")
exec(MINE[MINE.index("ns = {}"):MINE.index("fw, art =")])
fw, art, tool = (open(HERE + "/../../build/uv22%s.bin" % x, "rb").read() for x in ("", "-art", "-backup"))
ID_AT = 0x1000 + fw.index(art[4:8])
tmp = tempfile.mkdtemp()
exec(MINE[MINE.index("def start("):MINE.index("def agree(")].replace("'kraken-radio','k5plus'", "'kraken-radio','uv22'"))


def agree(p):
    for i in (1, 2, 3, 4, 6): p.check("#a%d" % i)


with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox"])
    p = start(b, "flash/index.html")
    for i in (1, 2, 3, 4): p.check("#a%d" % i)
    assert p.evaluate("s1.inert&&!s3.hidden"), "the board wasn't confirmed, yet it opened"
    p.check("#a6"); p.screenshot(path="/tmp/u22flash.png", full_page=True)
    original = bytes(p.evaluate("Array.from(R.flash)")); was = bytes(p.evaluate("Array.from(R.nor.subarray(0,0x10000))"))
    known = {"name": "the test radio", "size": 59292, "sha256": hashlib.sha256(original[0x1800:0x1000 + 59292]).hexdigest()}
    p.click("#bCon"); said(p, "m1", "Go to step 2")
    with p.expect_download(): p.click("#bSet")
    said(p, "m2", "Saved 3 channels"); assert p.evaluate("s4.inert"), "install opened without the backup"
    with p.expect_download(timeout=240000) as d:
        p.click("#bBak"); said(p, "m3", "both small side keys"); p.wait_for_timeout(600); p.evaluate("R.power()")
    z = tmp + "/b.zip"; d.value.save_as(z); said(p, "m3", "matched against step 2", 240000)
    a = zipfile.ZipFile(z); m = a.read("firmware.bin")
    assert len(m) == 65536 and m[:0x1000] == original[:0x1000] and m[0x1800:] == original[0x1800:] and m[0x1000:0x1000 + len(tool)] == tool and len(a.read("memory.bin")) == 1 << 21
    p.set_input_files("#fBak", z); said(p, "m3", "hasn't been checked against"); assert p.evaluate("s4.inert"), "an unknown version could be installed on"
    p.evaluate("k=>{KRAKEN.models.find(m=>m.id==='uv22').known.push(k)}", known); p.set_input_files("#fBak", z); said(p, "m3", "it's good")
    p.click("#bIns"); said(p, "m4", "found 3 channels", 120000)
    f = bytes(p.evaluate("Array.from(R.flash)")); n = bytes(p.evaluate("Array.from(R.nor)"))
    assert f[0x1000:0x1000 + len(fw)] == fw and n[0x1F0000:0x1F0000 + len(art)] == art and n[:0x10000] == was and p.evaluate("R.clock[6]") == 1 and "Places page" in p.inner_text("#m4")
    p.wait_for_function("R.hits.some(h=>h[1]==='/hit?model=uv22&version=%s')" % VERSION)
    p.wait_for_function("!s4.inert"); p.evaluate("R.sent=0"); p.click("#bIns"); p.wait_for_timeout(500); said(p, "m4", "found 3 channels"); assert p.evaluate("R.sent") == 0
    assert not p.errors, p.errors
    state = p.evaluate("[Array.from(R.nor),Array.from(R.flash),'kraken']")
    for name in ("UV17PRO", "5RHNRF", "UV21"):
        q = start(b, "flash/index.html"); agree(q); q.evaluate("m=>{R.model=m}", name); q.click("#bCon"); said(q, "m1", "not a UV-22"); assert q.evaluate("s2.inert&&s3.inert&&s4.inert")
    for other, box in (("k5plus", 5), ("uv17progps", 0)):
        q = start(b, "flash/index.html", state=state); q.select_option("#model", other); [q.check("#a%d" % i) for i in (1, 2, 3, 4, box) if i]; q.click("#bCon"); said(q, "m1", "This radio runs Kraken for the UV-22"); assert q.evaluate("s4.inert")
    print("UV-22 install: backup, proof, lettering and clock; other radios and unknown versions refused")
    p = start(b, "places/index.html", state=state)
    p.click("#bHere"); said(p, "m4", "Filled in Home"); p.set_input_files("#fOrb", HERE + "/../sample-orbits.txt"); said(p, "m3", "SO-50")
    open(tmp + "/own.csv", "w").write('Callsign,City,Frequency,Input Freq,Uplink Tone,Lat,Long\n"W5ZZZ","Blanchard",146.7,146.1,100.0,35.14,-97.66\n'); p.set_input_files("#fList", tmp + "/own.csv"); said(p, "m1", "1 repeater")
    p.click("#bSend"); said(p, "m2", "1 place, 4 satellites, 1 repeater and every US county. Its clock is set")
    assert not p.errors, p.errors
    p = start(b, "codeplug/index.html", state=state); p.click("#cRead"); said(p, "mc", "Read 3 channels"); p.fill("#c0name", "TEST"); p.keyboard.press("Tab"); p.evaluate("R.writes=[]")
    with p.expect_download(): p.click("#cWrite")
    said(p, "mc", "its clock is set"); assert p.evaluate("R.writes") == [0]
    q = start(b, "codeplug/index.html"); q.click("#cRead"); said(q, "mc", "On the UV-22 this editor works with Kraken only")
    p = start(b, "emulator/index.html"); p.wait_for_function("lcd.getAttribute('aria-label').includes('Home')"); p.wait_for_timeout(1200)
    label = lambda: p.get_attribute("#lcd", "aria-label"); shot = lambda: p.evaluate("lcd.toDataURL()"); key = lambda c, **k: p.click("#pad button[aria-label='%s']" % c, **k)
    assert p.evaluate("lcd.width") == 160 and not p.is_visible("text=V/M")
    for c in "1011": key(c)
    p.click(".top button:nth-child(1)"); assert "FM radio" in label(), label()
    a = shot(); key("0"); key("3"); p.wait_for_timeout(1500); saved = shot(); [key(c) for c in "981"]; assert shot() not in (a, saved); key("3", delay=800); p.wait_for_timeout(1500); p.screenshot(path="/tmp/u22fm.png"); assert shot() == saved, "holding 3 didn't bring the saved station back"
    p.screenshot(path="/tmp/u22emu.png", full_page=True); assert not p.errors, p.errors
    for w in (360, 1000):
        for at_ in ("flash/index.html", "places/index.html", "emulator/index.html", "codeplug/index.html"):
            p = start(b, at_, w); assert p.evaluate("document.documentElement.scrollWidth<=innerWidth"), (at_, w); assert not p.errors, p.errors
    print("places, channels, emulator and narrow screens all right")
    b.close()
