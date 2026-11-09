# Engineer App & worker alerts (Omar)

`index.html` — site dashboard + multilingual worker alerts. Built on Omar's MVP page.

## Run
```bash
cd ai && uvicorn app:app --port 8000      # Aryam's model API
cd app && python -m http.server 8766      # open http://localhost:8766
```
If the API is not reachable the page computes the risk locally with the same rules as `ai/common.py` (badge shows "محلي").

## Alerts
| id | meaning |
|---|---|
| 001 | safe |
| 002 | heat caution |
| 003 | heat danger — stop, shade, water |
| 004 | wind / height danger — come down |
| 005 | fall detected (helmet MPU6050) |
| 006 | general danger |

Audio: `audio/<folder>/<id>.mp3` — same layout as the DFPlayer microSD card for the helmet tag (copy the folders to the card root).

| folder | language | audio |
|---|---|---|
| 01 | Arabic | generated |
| 02 | Urdu | generated (Hindi voice reading Hindustani wording) |
| 03 | Hindi | generated |
| 04 | Bengali | **text only — needs a native-speaker recording** |
| 05 | Nepali | generated |
| 06 | English | generated |

Texts: `audio/alerts.json` (source: `tools/alerts.py`, audio built with `tools/make_audio.py`).
Translations must be checked by native speakers before the demo.

## Open items
- `vibration` is sent as 0 until Aryam & Sattam agree on noise vs. helmet MPU6050.
- Bengali audio recording.

## site.html – live AutoCAD site plan
- Opens the site plan exported from **AutoCAD as DXF** (button «فتح مخطط أوتوكاد»). A sample plan is built in (`cad/site_plan.dxf`, made by `tools/make_site_dxf.py`).
- **Zones = layers**: draw each zone boundary (closed polyline or circle) on a layer named `ZONE_A`, `ZONE_B`, `ZONE_C` … → zone ids `Z-A`, `Z-B`, `Z-C` in the API.
- Every 3 s it reads `GET /status-all` and colours each zone green / amber / red with score, temperature, wind, low light.
- **Workers panel**: add a worker and choose the alert language → `POST /worker`. The helmet tag polls `/status/<zone>?worker_id=…` and switches language (and zone) within 5 s, replaying the current alert in the new language.
- Falls and restricted-zone entries pulse on the plan and appear in the events list.
