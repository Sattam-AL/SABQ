"""توليد بيانات اصطناعية (محاكاة) لمخاطر مواقع البناء - تشغيل: python generate_data.py"""
import numpy as np, pandas as pd
from common import *

rng = np.random.default_rng(42)
N = 8000
GRID = 5  # شبكة 5x5 مناطق

p = np.r_[np.full(5, .01), np.full(2, .03), np.full(8, .075), np.full(5, .05), np.full(4, .02)]
hour = rng.choice(np.arange(24), N, p=p / p.sum())   # أغلب العمل نهاراً
month_heat = rng.normal(0, 1, N)
temperature = np.clip(30 + 10 * np.sin((hour - 9) / 24 * 2 * np.pi) + month_heat * 4 + rng.normal(3, 2, N), 15, 52)
df = pd.DataFrame({
    "zone_id": [f"Z-{rng.integers(GRID)}-{rng.integers(GRID)}" for _ in range(N)],
    "hour": hour,
    "temperature": temperature.round(1),
    "humidity": np.clip(rng.normal(45, 20, N), 5, 95).round(1),
    "vibration": np.clip(rng.gamma(2, 1.2, N), 0, 10).round(2),
    "wind_speed": np.clip(rng.gamma(3, 6, N), 0, 70).round(1),
    "work_type": rng.choice(WORK_TYPES, N, p=[.25, .2, .12, .13, .18, .12]),
    "workers_count": rng.integers(1, 30, N),
    "shift_hours": np.clip(rng.normal(8, 2.5, N), 1, 14).round(1),
    "recent_incidents": rng.poisson(0.8, N),
})
score = df.apply(risk_rules, axis=1) + rng.normal(0, 3, N)   # ضوضاء عشان يبان واقعي
df["risk_score"] = np.clip(score, 0, 100).round(1)
df["risk_level"] = pd.cut(df["risk_score"], [-1, 33, 55, 101], labels=LEVELS).astype(str)
df.to_csv("data/synthetic_site_data.csv", index=False)
print(df["risk_level"].value_counts(normalize=True).round(3))
print("saved data/synthetic_site_data.csv", df.shape)
