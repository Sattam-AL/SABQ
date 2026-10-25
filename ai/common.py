"""ثوابت مشتركة بين التوليد والتدريب والـ API"""
WORK_TYPES = ["ground", "height", "excavation", "electrical", "heavy_machinery", "concrete"]
WORK_AR = {"ground": "أعمال أرضية", "height": "أعمال على ارتفاع", "excavation": "حفريات",
           "electrical": "أعمال كهربائية", "heavy_machinery": "معدات ثقيلة", "concrete": "صب خرسانة"}
WORK_BASE = {"ground": 5, "height": 22, "excavation": 18, "electrical": 16,
             "heavy_machinery": 20, "concrete": 10}
NUM_FEATURES = ["hour", "temperature", "humidity", "vibration", "wind_speed",
                "workers_count", "shift_hours", "recent_incidents"]
FEATURES = NUM_FEATURES + ["work_" + w for w in WORK_TYPES]
LEVELS = ["low", "medium", "high"]
LEVEL_AR = {"low": "منخفض", "medium": "متوسط", "high": "عالي"}

def risk_rules(r):
    """قواعد الخطر (المنطق الخبير) - تُستخدم لتوليد البيانات الاصطناعية فقط"""
    s = WORK_BASE[r["work_type"]]
    if r["temperature"] > 38: s += (r["temperature"] - 38) * 1.8
    if r["shift_hours"] > 8: s += (r["shift_hours"] - 8) * 4
    if r["wind_speed"] > 30 and r["work_type"] in ("height", "heavy_machinery"):
        s += (r["wind_speed"] - 30) * 0.9
    if r["humidity"] > 70: s += (r["humidity"] - 70) * 0.15
    s += r["vibration"] * (2.2 if r["work_type"] in ("excavation", "heavy_machinery") else 1.0)
    s += r["workers_count"] * 0.5
    s += r["recent_incidents"] * 5
    if 12 <= r["hour"] <= 15: s += 6          # ذروة الحر
    if r["hour"] >= 20 or r["hour"] <= 4: s += 8  # إرهاق/إضاءة
    return s
