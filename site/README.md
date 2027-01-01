# Kraken website

The finished site is in `../docs`: the home page, `flash/`, `codeplug/`, `emulator/`, the pictures and the firmware. GitHub Pages serves it: Settings, Pages, Deploy from a branch, `main`, folder `/docs`. It lives at <https://w5adh.github.io/kraken/>.

## A new version

Change `version` and `date` in `models/uv17progps.json`, then `make site` from the folder above. For new screen pictures, run `python3 shots.py` first. The words on the home page are in `pages/home.html`, and the features and screens lists are in `build.py`.

## The install counter

A Cloudflare Worker with a D1 database. In the Cloudflare dashboard:

1. Storage & Databases, D1: create a database named `kraken-installs`.
2. Workers: create a Worker named `kraken-counter`, choose Edit code, and replace everything with `worker/worker.js`. Deploy.
3. In the Worker's settings, add a binding: D1 database, variable name `DB`, database `kraken-installs`. Deploy.
4. Open the Worker's address. An empty "Kraken installs" page means it works.

The page expects `https://kraken-counter.w5adh-us.workers.dev`. If yours is different, change `counter` in `config.json` and run `python3 build.py`. If the site moves off `https://w5adh.github.io`, change `site` there and `SITE` in `worker.js`.

With wrangler instead: `wrangler d1 create kraken-installs`, put the ID in `worker/wrangler.toml`, `wrangler deploy`.

The Worker's address shows installs by model, version and day to anyone who opens it. It stores nothing about who installed. A first install and an update are counted apart. Someone determined could add false installs, as with any open counter.

## Add another radio

1. Copy `models/uv17progps.json` to a new name and change every field. `answers` is what the radio must call itself over the cable; anything else is refused.
2. Point `firmware` and `backup` at files built for that radio.
3. Run `python3 build.py`. The radio appears in the lists and on the home page, and the counter picks it up by itself.

This covers radios with the same loader and channel layout. Others need their own code in `cable.js` and `codeplug.js` first.

## Test

    node test/data.test.js
    python3 test/browser.py        (needs Playwright and Chrome)
