#!/usr/bin/env python3
"""The picture that shows when a link to the site is shared: static/img/share.jpg. The octopus and the name stay in the middle, because some apps crop it to a square."""
import base64, os
from playwright.sync_api import sync_playwright
os.chdir(os.path.dirname(os.path.abspath(__file__)))
font = base64.b64encode(open("../fonts/BarlowSemiCondensed-800.ttf", "rb").read()).decode()
page = """<style>@font-face{font-family:B;src:url(data:font/ttf;base64,%s)}*{margin:0}body{width:1200px;height:630px;background:radial-gradient(circle at 50%% 42%%,#0f4c59,#072a34 48%%,#04181f 85%%);
display:flex;flex-direction:column;align-items:center;justify-content:center;font-family:B;color:#f2f7ee}svg{width:520px;height:auto;display:block}h1{font-size:150px;line-height:1;margin-top:18px}</style>%s<h1>Kraken</h1>""" % (font, open("pages/kraken.svg").read())
with sync_playwright() as p:
    b = p.chromium.launch(executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"), args=["--no-sandbox"])
    g = b.new_page(viewport={"width": 1200, "height": 630}); g.set_content(page); g.wait_for_timeout(500)
    g.screenshot(path="static/img/share.jpg", type="jpeg", quality=90)
