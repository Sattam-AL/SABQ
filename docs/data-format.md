# Data format

## Station → AI (every 60 s)

```json
{
  "site_id": "ARAR-01",
  "time": "2026-11-05T13:00:00+03:00",
  "temp_c": 44.2,
  "humidity": 18,
  "noise_db": 86,
  "near_hazard": false
}
```

## Added by the safety engineer (per zone, per day)

```json
{ "zone": "B", "activity": "work_at_height", "workers": 35, "shift_start": "06:00" }
```

## AI → App

```json
{ "zone": "B", "risk_score": 82, "level": "high", "top_reasons": ["heat", "work_at_height", "hour_7_of_shift"] }
```

Levels: `low` (0–39) · `medium` (40–69) · `high` (70–100).
Agreed by Sattam & Aryam — change only together.
