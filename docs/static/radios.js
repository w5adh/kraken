const KRAKEN = {
 "site": "https://w5adh.github.io",
 "repo": "https://github.com/w5adh/kraken",
 "counter": "https://kraken-counter.w5adh-us.workers.dev",
 "models": [
  {
   "id": "uv17progps",
   "name": "Baofeng UV-17 Pro GPS",
   "short": "UV-17 Pro GPS",
   "protocol": "kdh",
   "answers": "^UV-?17 ?PRO",
   "version": "0.13.0",
   "date": "2027-01-01",
   "limit": 122880,
   "greeting": "PROGRAMCOLORPROU",
   "status": "Used on the air, on one radio so far",
   "power": "Turn the volume knob until it clicks off, then on again.",
   "known": [
    {
     "name": "1.03 on the Cortex-M4 board",
     "size": 119528,
     "sha256": "c8b89b5ca8456157c1177c306eeb997900404f562a5080ac408a9876aaade41a"
    },
    {
     "name": "1.11 on the Cortex-M0 board",
     "size": 120392,
     "sha256": "a0b0310b6caa93b475c0d1988a53dcd6f51d01a5736e885d8f9835e5af9b175c"
    }
   ],
   "gps": true,
   "when": "January 1, 2027",
   "sha": "eb9084e71dbb5b9d72cea0c3724646e370760ba3f49cd1523292fd1dcbb1876b",
   "size": 117136,
   "bin": "firmware/kraken-uv17progps-0.13.0.bin"
  },
  {
   "id": "k5plus",
   "name": "Baofeng UV-K5 Plus",
   "short": "UV-K5 Plus",
   "protocol": "kdh",
   "answers": "^(?!.*(UV-?17|UV-?32|DM-?32|UV-?2[12]|17L|5R ?MINI|NRFB|YP07))",
   "version": "0.13.0",
   "date": "2027-01-01",
   "limit": 61440,
   "greeting": "PROGRAMBFNORMALU",
   "gps": false,
   "status": "New, and not yet run on a real radio",
   "power": "Switch it off. Hold both small side keys, switch it on, then let go. The screen stays dark.",
   "when": "January 1, 2027",
   "sha": "dc42e201bc2a29fea69dea91c382b9784f0b80666fffde7364630891b69915a2",
   "size": 59652,
   "bin": "firmware/kraken-k5plus-0.13.0.bin"
  }
 ]
};
