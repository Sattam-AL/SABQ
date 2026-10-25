"""منطق التنبؤ (يُستخدم من الـ API ومن أي سكربت)"""
import joblib, pandas as pd
from common import *

_bundle = joblib.load("model/sabq_model.joblib")
_clf, _reg = _bundle["clf"], _bundle["reg"]
HIGH_ALERT_THRESHOLD = 0.30   # نهج السلامة أولاً: ننبّه إذا احتمال "عالي" ≥ 30%

def _row(d):
    row = {f: d[f] for f in NUM_FEATURES}
    for w in WORK_TYPES: row["work_" + w] = int(d["work_type"] == w)
    return pd.DataFrame([row])[FEATURES]

def reasons(d):
    r = []
    if d["temperature"] >= 40: r.append(f"حرارة مرتفعة ({d['temperature']}°م)")
    if d["shift_hours"] > 8: r.append(f"ساعات عمل متواصلة طويلة ({d['shift_hours']} ساعة)")
    if d["wind_speed"] > 30 and d["work_type"] in ("height", "heavy_machinery"):
        r.append(f"رياح قوية ({d['wind_speed']} كم/س) مع {WORK_AR[d['work_type']]}")
    if d["vibration"] >= 5: r.append(f"اهتزاز مرتفع ({d['vibration']})")
    if d["recent_incidents"] >= 2: r.append(f"حوادث سابقة في المنطقة ({d['recent_incidents']})")
    if d["work_type"] in ("height", "excavation", "electrical", "heavy_machinery"):
        r.append(f"نوع العمل عالي الخطورة: {WORK_AR[d['work_type']]}")
    if d["workers_count"] >= 20: r.append(f"كثافة عمال عالية ({d['workers_count']})")
    if d["hour"] >= 20 or d["hour"] <= 4: r.append("عمل في ساعات الليل")
    elif 12 <= d["hour"] <= 15: r.append("وقت الذروة الحرارية")
    return r[:4]

def predict(d: dict) -> dict:
    X = _row(d)
    proba = dict(zip(_clf.classes_, _clf.predict_proba(X)[0]))
    score = float(max(0, min(100, _reg.predict(X)[0])))
    level = max(proba, key=proba.get)
    if proba.get("high", 0) >= HIGH_ALERT_THRESHOLD or score >= 55: level = "high"
    return {"zone_id": d.get("zone_id", "-"), "risk_level": level, "risk_level_ar": LEVEL_AR[level],
            "risk_score": round(score, 1), "probabilities": {k: round(float(v), 3) for k, v in proba.items()},
            "reasons": reasons(d)}

def heatmap(zones: list, grid=5):
    """zones: قائمة مدخلات لكل منطقة. يرجع شبكة مصفوفة grid x grid لدرجات الخطر (للخريطة الحرارية)"""
    cells = [predict(z) for z in zones]
    matrix = [[None] * grid for _ in range(grid)]
    for c in cells:
        _, i, j = c["zone_id"].split("-")
        matrix[int(i)][int(j)] = c["risk_score"]
    ranked = sorted(cells, key=lambda c: -c["risk_score"])
    return {"grid": matrix, "zones": cells, "top_risk": ranked[:3]}
