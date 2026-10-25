"""يولّد خريطة حرارية الصباح لموقع 5x5 ويحفظها كصورة + JSON"""
import json, numpy as np
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
import predictor
from common import WORK_TYPES

rng = np.random.default_rng(7)
zones = []
for i in range(5):
    for j in range(5):
        zones.append(dict(zone_id=f"Z-{i}-{j}", hour=10, temperature=float(rng.uniform(33, 47)),
            humidity=float(rng.uniform(20, 60)), vibration=float(rng.uniform(0.5, 7)),
            wind_speed=float(rng.uniform(5, 40)), work_type=str(rng.choice(WORK_TYPES)),
            workers_count=int(rng.integers(2, 25)), shift_hours=float(rng.uniform(3, 11)),
            recent_incidents=int(rng.integers(0, 4))))
res = predictor.heatmap(zones)
json.dump(res, open("model/heatmap_example.json", "w"), ensure_ascii=False, indent=2)
plt.figure(figsize=(5.5, 5)); plt.imshow(res["grid"], cmap="RdYlGn_r", vmin=0, vmax=100)
plt.colorbar(label="Risk score"); plt.title("Morning Risk Heatmap")
for i in range(5):
    for j in range(5): plt.text(j, i, f"{res['grid'][i][j]:.0f}", ha="center", va="center")
plt.tight_layout(); plt.savefig("model/heatmap_example.png", dpi=150)
print("Top 3 risk zones:", [(z["zone_id"], z["risk_score"]) for z in res["top_risk"]])
