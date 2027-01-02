#!/usr/bin/env python3
"""The Places page and the codeplug editor with Kraken on a pretend UV-5R Mini: python3 site/test/mini.py"""
import os
U22 = open(os.path.dirname(os.path.abspath(__file__)) + "/uv22.py").read()
exec(U22[:U22.index("exec(MINE[MINE.index(\"ns = {}\")")])
swap("' wx 0 uv22 art '+", "' wx 0 mini NRF art '+")
exec(U22[U22.index("exec(MINE[MINE.index(\"ns = {}\")"):U22.index("\ndef agree(")].replace("'kraken-radio','uv22'", "'kraken-radio','uv5rmini'"))
with sync_playwright() as pw:
    b = pw.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox"])
    for at in ("flash", "emulator"):
        p = start(b, at + "/index.html"); assert "Mini" not in p.inner_text("#model"), at + " offers the test build"; assert not p.errors, p.errors
    p = start(b, "places/index.html"); p.evaluate("R.run='kraken'")
    assert "UV-5R Mini" in p.evaluate("(m=>m.options[m.selectedIndex].text)(document.getElementById('model'))") and p.is_visible("#s4") and p.is_visible("#s5")
    p.click("#bHere"); said(p, "m4", "Filled in Home"); p.set_input_files("#fOrb", HERE + "/../sample-orbits.txt"); said(p, "m3", "SO-50")
    open(tmp + "/own.csv", "w").write('Callsign,City,Frequency,Input Freq,Uplink Tone,Lat,Long\n"W5ZZZ","Blanchard",146.7,146.1,100.0,35.14,-97.66\n'); p.set_input_files("#fList", tmp + "/own.csv"); said(p, "m1", "1 repeater")
    p.click("#bSend"); said(p, "m2", "1 place, 4 satellites, 1 repeater and every US county. Its clock is set"); assert not p.errors, p.errors
    state = p.evaluate("[Array.from(R.nor),Array.from(R.flash),'kraken']")
    q = start(b, "places/index.html", state=state); q.select_option("#model", "uv22"); q.click("#bClk"); said(q, "m5", "isn't a UV-22")
    p = start(b, "codeplug/index.html", state=state); p.click("#cRead"); said(p, "mc", "Read 3 channels"); p.fill("#c0name", "TEST"); p.keyboard.press("Tab"); p.evaluate("R.writes=[]")
    with p.expect_download(): p.click("#cWrite")
    said(p, "mc", "its clock is set"); assert p.evaluate("R.writes") == [0] and not p.errors, p.errors
    print("UV-5R Mini: places, maps, clock and channels; not offered by the flasher or the emulator yet")
    b.close()
