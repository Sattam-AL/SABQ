"""مثالين جاهزين للعرض: موقع هادئ وموقع خطر"""
import json, predictor
calm = dict(zone_id="Z-0-1", hour=8, temperature=29, humidity=40, vibration=1.0, wind_speed=10,
            work_type="ground", workers_count=5, shift_hours=4, recent_incidents=0)
danger = dict(zone_id="Z-2-3", hour=13, temperature=46, humidity=30, vibration=6.5, wind_speed=38,
              work_type="height", workers_count=18, shift_hours=10, recent_incidents=3)
for name, s in [("الموقع الهادئ", calm), ("الموقع الخطر", danger)]:
    print(f"\n=== {name} ==="); print(json.dumps(predictor.predict(s), ensure_ascii=False, indent=2))
