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
   "version": "0.14.0",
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
   "tag": " gps ",
   "when": "January 1, 2027",
   "sha": "b3cc115f29af8a7c6023d6c779479cd29c76d996e5b360933cefb1ff7ded6730",
   "size": 118432,
   "bin": "firmware/kraken-uv17progps-0.14.0.bin"
  },
  {
   "id": "k5plus",
   "name": "Baofeng UV-K5 Plus",
   "short": "UV-K5 Plus",
   "protocol": "kdh",
   "answers": "^(?!.*(UV-?17|UV-?32|DM-?32|UV-?2[12]|17L|5R ?MINI|NRFB|YP07))",
   "version": "0.14.0",
   "date": "2027-01-01",
   "limit": 61440,
   "greeting": "PROGRAMBFNORMALU",
   "gps": false,
   "status": "New, and running on a real radio",
   "power": "Switch it off. Hold both small side keys, switch it on, then let go. The screen stays dark.",
   "tag": " k5plus ",
   "when": "January 1, 2027",
   "sha": "6ec30735c879582b017d6e66956f468d2fb43933a80f1304c5b38e0e2fdfe855",
   "size": 61184,
   "bin": "firmware/kraken-k5plus-0.14.0.bin"
  },
  {
   "id": "uv22",
   "name": "Baofeng UV-22",
   "short": "UV-22",
   "protocol": "kdh",
   "tag": " uv22 ",
   "answers": "^UV-?22",
   "version": "0.14.0",
   "date": "2027-01-01",
   "limit": 61440,
   "flash": 65536,
   "greeting": "PROGRAMBFNORMALU",
   "gps": false,
   "status": "New, and used on the air on one radio",
   "power": "Wait 5 seconds in between. If nothing happens, do it again while holding both small side keys.",
   "known": [
    {
     "name": "V0.10 on the UV22NRF board",
     "size": 59292,
     "sha256": "9b21e004e14ad1f31c30d7b9ecf55d992eafa99be5ed0c86f71f67bc194181f0"
    }
   ],
   "when": "January 1, 2027",
   "sha": "2013e3d77d8b63ffc563c0f613bde2fc802564ae3702ee524fc885558534f8d6",
   "size": 61432,
   "bin": "firmware/kraken-uv22-0.14.0.bin"
  }
 ]
};
