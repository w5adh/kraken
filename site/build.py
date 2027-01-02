#!/usr/bin/env python3
"""Builds the whole site into ../docs, which GitHub Pages serves: home, flash/, emulator/, codeplug/ and static/.

To add a radio: copy models/uv17progps.json to a new name, change its fields, point "firmware" and "backup" at its
files, and run this again. The counter picks up the new model by itself. "protocol" must be "kdh" for now: a radio
with another kind of loader needs its own code in cable.js first. For a new version, change "version" and "date".
"""
import base64, datetime, glob, hashlib, html, json, os, re, shutil, sys
import radios as drawings

os.chdir(os.path.dirname(os.path.abspath(__file__)))
read = lambda p: open(p, encoding="utf-8").read()
b64 = lambda p: base64.b64encode(open(p, "rb").read()).decode()
config, models, files, screens = json.loads(read("config.json")), [], {}, {}
testing = []
for p in sorted(glob.glob("models/*.json")):
    m = json.loads(read(p))
    if "only" in m:                                        # a radio in testing: on the pages it names, and nowhere else
        re.compile(m["answers"])
        testing.append(m)
        continue
    missing = {"id", "name", "short", "protocol", "answers", "version", "date", "firmware", "screen", "limit", "tag", "greeting", "gps", "status", "power"} - set(m)
    if missing or m["protocol"] != "kdh" or not re.fullmatch(r"[a-z0-9-]{2,24}", m["id"]) or not re.fullmatch(r"[0-9a-z.-]{1,12}", m["version"]):
        sys.exit("%s: missing %s, or a protocol, id or version this site can't use" % (p, sorted(missing)))
    re.compile(m["answers"])
    m["when"] = datetime.date.fromisoformat(m["date"]).strftime("%B %-d, %Y")
    raw = open(m["firmware"], "rb").read()
    m["sha"], m["size"], m["bin"] = hashlib.sha256(raw).hexdigest(), len(raw), "firmware/kraken-%s-%s.bin" % (m["id"], m["version"])
    if len(raw) > m["limit"]:
        sys.exit(p + ": the firmware is too big for that radio")
    files[m["id"]] = {k: b64(m.pop(k)) for k in ("firmware", "backup", "art") if k in m}
    screens[m["id"]] = b64(m.pop("screen"))
    m["raw"] = raw
    if not m["gps"] and "art" not in files[m["id"]]: sys.exit(p + ": a radio without GPS needs its lettering")
    models.append(m)
models.sort(key=lambda m: m["id"] != "uv17progps")         # the first radio first
top = max(models, key=lambda m: m["date"])

I = {  # icons, 24 by 24
    "name": "M3 6h18v12H3zM6 10h9M6 14h5", "dual": "M4 4h16v7H4zM4 13h16v7H4z", "call": "M5 12a7 7 0 0 1 14 0M8.5 12a3.5 3.5 0 0 1 7 0M12 12v8",
    "talk": "M12 3a3 3 0 0 1 3 3v5a3 3 0 0 1-6 0V6a3 3 0 0 1 3-3zM5 11a7 7 0 0 0 14 0M12 18v3", "lock": "M6 11h12v9H6zM8.5 11V8a3.5 3.5 0 0 1 7 0v3",
    "quick": "M13 3 5 13h6l-1 8 9-11h-6z",
    "sat": "M9 15l6-6M8 5l4 4-3 3-4-4zM16 13l4 4-3 3-4-4zM10 10l4 4M4 15a5 5 0 0 0 5 5",
    "storm": "M7 15a4 4 0 0 1 .6-8A5.5 5.5 0 0 1 18 8.5a3.3 3.3 0 0 1 0 6.5M12.5 11l-3 5h4l-2.5 5", "near": "M12 3v7M12 10l-5 11M12 10l5 11M9 16h6M7 7a6.5 6.5 0 0 1 0-5M17 7a6.5 6.5 0 0 0 0-5", "screen": "M4 4h16v12H4zM9 20h6M12 16v4",
    "group": "M9 11a3 3 0 1 0 0-6 3 3 0 0 0 0 6zM3 20a6 6 0 0 1 12 0M16 5.5a3 3 0 0 1 0 5M17.5 14a6 6 0 0 1 3.5 6", "fm": "M3 9h18v11H3zM6 9l11-5M15 14.5a2.5 2.5 0 1 0 .01 0M6 13h4M6 16h4",
    "type": "M5 5h3v3H5zM10.5 5h3v3h-3zM16 5h3v3h-3zM5 10.5h3v3H5zM10.5 10.5h3v3h-3zM16 10.5h3v3h-3zM10.5 16h3v3h-3z", "edit": "M4 20l1-4L16 5l3 3L8 19zM13.5 7.5l3 3",
    "battery": "M3 8h15v8H3zM18 11h3v2h-3M6 11v2M9 11v2M12 11v2",
    "missed": "M4 5h16v11H9l-5 4zM12 8v3M12 13.5v.1",
    "gps": "M12 21s7-6.5 7-11.5a7 7 0 0 0-14 0C5 14.5 12 21 12 21zM12 12a2.5 2.5 0 1 0 0-5 2.5 2.5 0 0 0 0 5z", "clock": "M12 21a9 9 0 1 0 0-18 9 9 0 0 0 0 18zM12 7v5l3.5 2",
    "scan": "M4 12a8 8 0 0 1 14-5l2 2M20 4v5h-5M20 12a8 8 0 0 1-14 5l-2-2M4 20v-5h5", "scope": "M3 20h18M5 17v-4M9 17V8M13 17V4M17 17v-6M20 17v-3",
    "zone": "M3 6h7l2 2h9v11H3z", "color": "M12 3a9 9 0 1 0 0 18c2 0 2-2 1-3s0-3 2-3h3c2 0 3-1 3-3 0-5-4-9-9-9zM7.5 11h.01M11 7.5h.01M15.5 8.5h.01",
    "save": "M5 4h11l3 3v13H5zM8 4v5h7V4M8 20v-6h8v6", "cable": "M8 3v5M16 3v5M6 8h12v4a6 6 0 0 1-12 0zM12 18v3", "try": "M7 2h10v20H7zM10 5h4M9.5 9h5v5h-5zM10 18h4"}
FEATURES = [
    ("storm", "Storm Watch", "Listens to the nearest NOAA weather station between calls, and sounds an alarm when a warning names your county. The screen turns red with the warning in the biggest letters that fit, and NOAA's announcer follows the siren. Press 1 in Storm Watch to try the alarm. New, and not yet checked against a real warning."),
    ("sat", "Satellites", "A live globe with you, the satellite, the circle where it can be worked, and its path. Counts down to when it arrives and when it leaves, shows where to point, and corrects both frequencies as it passes."),
    ("near", "Near me", "The closest repeaters, with distance and direction, from anywhere in the US and with no phone. One press tunes one, with its offset and tone."),
    ("group", "My group", "Your radio sends your callsign and position in a short burst, and friends with Kraken see how far away you are and which way. Send it by hand, after you talk, or every five minutes. New, and not yet tried between real radios."),
    ("fm", "FM radio", "Listen to broadcast stations while you wait for a call on your active channel. It goes quiet for the call, then comes back. Type a station, or let seek find the next one. Nine stay saved on the number keys."),
    ("type", "Type a frequency", "Press the number keys on the home screen, and the radio is there. Step up and down from it, talk on it, give it an offset and a tone, or save it. On the UV-K5 Plus, V/M switches between it and your channels."),
    ("edit", "Edit channels on the radio", "Change a name, frequency, tone, power or width, add a channel to any zone, or delete one. No computer needed."),
    ("name", "Easy-to-read channel names", "The channel name gets the most room on every screen, with the frequency in smaller type below. Callsign and town names are split so both can be read."),
    ("dual", "Dual watch", "Two channels on the home screen, and the radio listens to both. Blue, red on the UV-22, or A/B on the UV-K5 Plus, switches between them. A side key watches just one."),
    ("call", "Full-screen calls", "Any call fills the screen with the channel, its tone, a timer and a signal meter."),
    ("talk", "Transmit", "High, mid and low power from your radio's own factory settings, with analog tones and digital codes. It stops after three minutes."),
    ("lock", "Listen-only lock", "Lock any channel or a whole zone so the talk key does nothing there. NOAA weather and aircraft channels are always locked."),
    ("missed", "Missed calls", "Lists the channels that were active while nobody pressed a key, how many calls, and when. Open it from the menu."),
    ("battery", "Battery level", "The exact percentage and a picture of it, on the home screen and during calls. About shows the voltage."),
    ("screen", "Screen timer", "Choose when the screen dims and when it goes dark, and whether a call lights it. Any key wakes it."),
    ("gps", "GPS", "On the UV-17 Pro GPS: your grid square, latitude, longitude, altitude and heading. You can switch it off to save the battery. On the UV-K5 Plus and UV-22, pick one of your own places instead."),
    ("clock", "A clock that sets itself", "GPS sets the time on the UV-17 Pro GPS. Pick your time zone once, and US daylight saving changes happen on their own."),
    ("scan", "Scan", "Press a side key to run through the zone you're in. It stops on a call and skips channels you left out."),
    ("scope", "Band scope", "Shows 1.2 MHz around your channel, with a waterfall, and names the strongest signal. One key tunes to it, and another goes back."),
    ("zone", "Ten zones, 1,000 channels", "Uses the channels already in your radio. There's nothing to convert."),
    ("color", "Twelve color schemes", "Black Night Dive and light Day Dive in green, blue and orange, a red one that is easy on your eyes at night, and nine more."),
    ("save", "Remembers where you were", "Your channels, zone, colors and locks come back when you switch on."),
    ("cable", "Codeplug editor", "Read and write channels in your browser. It opens Baofeng CPS and CHIRP files."),
    ("try", "Emulator", "Try every screen here before you install, with your own channels if you like.")]
SCREENS = [("startup", "Startup", "Shows the version as the radio starts"), ("home", "Home", "Both sides at once, with the active one lit"), ("receiving", "Receiving", "Who's calling, how long and how strong"), ("transmitting", "Transmitting", "Turns orange while you talk"),
           ("scope", "Band scope", "Sample signals around 2M CALLING"), ("globe", "Satellite", "Orange is the part of the path where you can hear it"), ("sky", "Where to point", "The same pass across your sky"), ("sats", "Satellites", "The next passes, soonest first"),
           ("alert", "Weather warning", "A sample warning. NOAA's announcer follows the siren"), ("fm", "FM radio", "The dial slides under the needle, with your saved stations on it"), ("group", "My group", "A sample friend, how far and which way"), ("type", "Type a frequency", "On the home screen, just press the numbers"),
           ("edit", "Edit a channel", "Here, one that was typed in"), ("near", "Near me", "Sample repeaters around a sample position"), ("storm", "Storm Watch", "Your county, the NOAA station and the last alert"), ("listen", "Listen only", "What the talk key does on a locked channel"),
           ("quick", "Quick menu", "Star, then a number"), ("single", "Single watch", "SK2 switches between one channel and two"), ("menu", "Menu", "Sixteen items, four to a page"), ("channels", "Channels", "Pick a channel, or lock it"),
           ("zones", "Zones", "Shows how many channels each holds"), ("missed", "Missed calls", "Which channels, how many calls and when"), ("gps", "GPS", "Shown with a sample position"), ("clock", "Clock", "Time zones and 24-hour time")]
K5 = [("k5-home", "Home", "More room for names than on the UV-17 Pro GPS"), ("k5-alert", "Weather warning", "A sample warning, which flashes while the siren sounds"), ("k5-flood", "Two-word warnings", "Another sample"), ("k5-places", "Places", "Pick where you are"),
           ("k5-name", "Naming a channel", "With the number keys"), ("k5-set", "Set the time", "For when there's no computer around")]
COLORS = "Abyss,Blood Tide,Kelp,Treasure,Deep Violet,Ice,Sandbar,Ink,Night Watch,Daylight,Night Dive,Day Dive".split(",")
def fig(f, n, t=""):                                       # a screen opens in full size when pressed
    pic = '<img src="static/img/%s.webp" width="960" height="768" loading="lazy" alt="%s">' % (f, html.escape(n + (" screen" if t else " color scheme")))
    return "<figure>%s<figcaption>%s%s</figcaption></figure>" % ('<a href="static/img/%s.webp">%s</a>' % (f, pic) if t else pic, n, "<span>%s</span>" % t if t else "")

kraken = read("pages/kraken.svg")


LINEUP = '<ul class="lineup">%s</ul>' % "".join('<li class="%s"><div class="ht">%s</div><strong>%s</strong><span>%s</span></li>' % (c, drawings.draw(d, p and "static/img/%s.webp" % p, kraken), n, "Available" if p else "Coming soon") for c, d, n, p in (
    ("now", "uv17", "UV-17 Pro GPS", "home"), ("now", "k5plus", "UV-K5 Plus", "k5-home"), ("now", "uv22", "UV-22", "k5-home"), ("soon", "uv21", "UV-21", ""), ("soon", "mini", "UV-5R Mini", "")))
home = read("pages/home.html")
for mark, text in {
    "LINEUP": LINEUP,
    "KRAKEN": kraken.replace("<svg ", '<svg aria-hidden="true" '), "VERSION": top["version"], "REPO": config["repo"],
    "FEATURES": "".join('<div><svg viewBox="0 0 24 24" aria-hidden="true"><path d="%s"/></svg><h3>%s</h3><p>%s</p></div>' % (I[i], t, d) for i, t, d in FEATURES),
    "SCREENS": "".join(fig(*s) for s in SCREENS), "K5": "".join(fig(*s) for s in K5), "COLORS": "".join(fig("color-" + c.lower().replace(" ", "-"), c) for c in COLORS),
    "RADIOS": "".join("<h3>%s</h3><p>Version %s, %s. %s.</p>" % tuple(html.escape(m[k]) for k in ("name", "version", "when", "status")) for m in models),
    "RELEASE": "".join('<div class="release"><div><strong>Kraken %s</strong><dl><dt>Released</dt><dd>%s</dd><dt>Radio</dt><dd>%s</dd><dt>Size</dt><dd>%s bytes</dd><dt>SHA-256</dt><dd><code>%s</code></dd></dl></div><div class="row"><a class="btn go" href="flash/index.html">Install it</a>%s</div></div>'
                       % (m["version"], m["when"], html.escape(m["name"]), format(m["size"], ","), m["sha"], "<p>The flasher also sends its lettering.</p>" if "art" in files[m["id"]] else '<a class="btn" href="%s" download>Download .bin</a>' % m["bin"]) for m in models)}.items():
    assert "<!--%s-->" % mark in home, mark
    home = home.replace("<!--%s-->" % mark, text)

PAGES = [("", "Home", "Kraken firmware", "New firmware for the Baofeng UV-17 Pro GPS, UV-K5 Plus and UV-22: features, screens, the latest release and a browser installer.", ["home"], home),
         ("flash", "Flasher", "Kraken flasher", "Install or update Kraken on a Baofeng radio from Chrome or Edge.", ["cable", "codeplug", "firmware", "session", "flash"], read("pages/flash.html")),
         ("codeplug", "Codeplug editor", "Kraken codeplug editor", "Read, edit and write a Baofeng radio's channels in your browser.", ["cable", "codeplug", "session", "editor"], read("pages/codeplug.html")),
         ("places", "Places", "Kraken places", "Put satellites, repeaters and a county map in your radio.", ["cable", "codeplug", "atlas", "orbit", "session", "places"], read("pages/places.html")),
         ("emulator", "Emulator", "Kraken emulator", "Try Kraken's screens and keys in your browser.", ["cable", "codeplug", "atlas", "orbit", "screen", "emulator"], read("pages/emulator.html")),
         ("phone", "", "Kraken on your phone", "A UV-5R Mini's screen, messages and channels on your phone, over Bluetooth.", ["cable", "phone"], read("pages/phone.html"))]      # no name: not in the menu while it is a test
stamp = hashlib.sha256("".join(m["sha"] for m in models).encode() + "".join(read(p) for p in sorted(glob.glob("static/*.*") + ["cable.js", "codeplug.js", "atlas.js", "orbit.js"])).encode()).hexdigest()[:8]
os.makedirs("../docs", exist_ok=True)
for path, _, title, about, scripts, body in PAGES:
    up = "../" if path else ""
    nav = "".join('<a href="%s%sindex.html"%s>%s</a>' % (up, p + "/" if p else "", ' aria-current="page"' if p == path else "", n) for p, n, *_ in PAGES if n)
    page = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>%s</title>
<meta name="description" content="%s">
<meta property="og:title" content="%s"><meta property="og:description" content="%s">
<meta property="og:type" content="website"><meta property="og:site_name" content="Kraken"><meta property="og:image" content="https://w5adh.github.io/kraken/static/img/share.jpg"><meta property="og:image:width" content="1200"><meta property="og:image:height" content="630"><meta property="og:image:alt" content="The Kraken octopus and name"><meta name="twitter:card" content="summary_large_image">
<link rel="icon" href="%sstatic/img/icon.svg" type="image/svg+xml">
<link rel="manifest" href="%sstatic/manifest.json"><link rel="apple-touch-icon" href="%sstatic/img/icon-apple.png"><meta name="theme-color" content="#04111c">
<link rel="stylesheet" href="%sstatic/site.css?v=%s">
</head>
<body>
<a class="skip" href="#main">Skip to content</a>
<div class="head"><header><a class="brand" href="%sindex.html">%sKraken</a><button id="navb" aria-expanded="false" aria-controls="nav">Menu</button><nav id="nav" aria-label="Main">%s</nav><a class="rel" href="%sindex.html#release">Latest release<b id="rel">v%s, %s</b></a></header></div>
<main id="main"%s>
%s</main>
<div class="foot"><footer><p>Backups and channels never leave your computer. After an install, the flasher adds one to a counter with the radio model and Kraken version, and nothing else.</p><p>By W5ADH. Transmit only where your license allows. Not made or approved by Baofeng. Lettering: Barlow Semi Condensed, SIL Open Font License. County outlines: US Census Bureau.</p></footer></div>
%s
</body>
</html>
""" % (title, about, title, about, up, up, up, up, stamp, up, kraken.replace("<svg ", '<svg aria-hidden="true" '), nav, up, top["version"], datetime.date.fromisoformat(top["date"]).strftime("%b %-d, %Y"),
       "" if path else ' class="home"', body, "\n".join('<script src="%sstatic/%s.js?v=%s"></script>' % (up, s, stamp) for s in ["radios", "common"] + scripts))
    os.makedirs("../docs/" + path, exist_ok=True)
    open("../docs/%sindex.html" % (path + "/" if path else ""), "w", encoding="utf-8").write(page)

shutil.copytree("static", "../docs/static", dirs_exist_ok=True)
for f in ("cable.js", "codeplug.js", "atlas.js", "orbit.js"):
    shutil.copy(f, "../docs/static/" + f)
os.makedirs("../docs/static/data", exist_ok=True)
shutil.copy("data/counties.bin", "../docs/static/data/counties.bin")
os.makedirs("../docs/firmware", exist_ok=True)
for m in models:
    open("../docs/" + m["bin"], "wb").write(m.pop("raw"))
js = lambda name, text: open("../docs/static/%s.js" % name, "w").write(text + "\n")
js("radios", "const KRAKEN = " + json.dumps({**config, "models": models + testing}, indent=1) + ";")
js("firmware", "KRAKEN.files = " + json.dumps(files) + ";")
js("screen", "KRAKEN.sampleOrbits = " + json.dumps(read("sample-orbits.txt")) + ";\nKRAKEN.sampleReps = " + json.dumps(json.load(open("sample-repeaters.json"))) + ";\nKRAKEN.sample = %s;\nKRAKEN.samplePlaces = [{ name: \"Home\", lat: 39.1, lon: -94.58 }, { name: \"Lake\", lat: 38.2, lon: -92.63 }, { name: \"Work\", lat: 38.98, lon: -94.67 }];\nKRAKEN.screens = %s;" % (json.dumps(json.loads(read("sample.json"))), json.dumps(screens)))
open("../docs/.nojekyll", "w").close()
print("docs/: %d files, radios: %s" % (sum(len(f) for _, _, f in os.walk("../docs")), ", ".join(m["name"] + " " + m["version"] for m in models)))
