# SABQ | سَبْق

**A smart system that predicts construction-site accidents before they happen.**
Team Al-Yamamah · IECE 2026 Engineering Hackathon · Track: Engineering Innovation – Construction Site Safety

## System

| Part | What it does | Folder |
|---|---|---|
| Site Station | ESP32 + temperature, humidity and noise sensors, siren and warning light, solar powered | `firmware/station` |
| Helmet Tag | Clips onto any hard hat: vibration, buzzer, green/yellow/red LED, worker zone | `firmware/helmet-tag` |
| AI Brain | Predicts the daily risk per zone from schedule, weather, crew hours and incident history | `ai/` |
| Engineer App | Dashboard, alerts in the worker's language, daily risk bulletin, site report | `app/` |

## Data format (station → AI)

See [`docs/data-format.md`](docs/data-format.md).

## Team

Sattam (lead, hardware & integration) · Aryam (AI) · Omar (firmware & app) · Layan (risk analysis & business) · Raneem (design)

## Rules

- Each member works in their own folder.
- Never commit passwords or API keys: copy `secrets.example.h` to `secrets.h` (ignored by git).
- Clear commit messages, e.g. "Add DHT22 reading".
