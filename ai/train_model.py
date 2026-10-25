"""تدريب النموذج - تشغيل: python train_model.py"""
import json, joblib, numpy as np, pandas as pd
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from sklearn.ensemble import RandomForestClassifier, RandomForestRegressor
from sklearn.model_selection import train_test_split
from sklearn.metrics import accuracy_score, confusion_matrix, classification_report, mean_absolute_error
from common import *

df = pd.read_csv("data/synthetic_site_data.csv")
X = pd.concat([df[NUM_FEATURES], pd.get_dummies(df["work_type"]).reindex(columns=WORK_TYPES, fill_value=0)
               .astype(int).add_prefix("work_")], axis=1)[FEATURES]
y_cls, y_reg = df["risk_level"], df["risk_score"]
Xtr, Xte, ytr, yte, rtr, rte = train_test_split(X, y_cls, y_reg, test_size=0.2, random_state=42, stratify=y_cls)

clf = RandomForestClassifier(n_estimators=150, max_depth=12, min_samples_leaf=3, class_weight="balanced", random_state=42, n_jobs=-1).fit(Xtr, ytr)
reg = RandomForestRegressor(n_estimators=150, max_depth=12, min_samples_leaf=3, random_state=42, n_jobs=-1).fit(Xtr, rtr)

pred = clf.predict(Xte)
acc = accuracy_score(yte, pred)
mae = mean_absolute_error(rte, reg.predict(Xte))
cm = confusion_matrix(yte, pred, labels=LEVELS)
print(f"Accuracy: {acc:.3f}   |   MAE (score): {mae:.2f}")
print(classification_report(yte, pred, labels=LEVELS))
print("Confusion matrix (low, medium, high):\n", cm)

joblib.dump({"clf": clf, "reg": reg, "features": FEATURES}, "model/sabq_model.joblib", compress=3)
json.dump({"accuracy": round(acc, 3), "mae_score": round(mae, 2), "n_train": len(Xtr), "n_test": len(Xte)},
          open("model/metrics.json", "w"), indent=2)

# رسوم جاهزة للعرض
imp = pd.Series(clf.feature_importances_, index=FEATURES).sort_values()
plt.figure(figsize=(7, 5)); imp.plot.barh(color="#2f6f5e"); plt.title("Feature Importance")
plt.tight_layout(); plt.savefig("model/feature_importance.png", dpi=150); plt.close()
plt.figure(figsize=(4.5, 4)); plt.imshow(cm, cmap="Greens")
plt.xticks(range(3), LEVELS); plt.yticks(range(3), LEVELS); plt.xlabel("Predicted"); plt.ylabel("Actual")
for i in range(3):
    for j in range(3): plt.text(j, i, cm[i, j], ha="center", va="center")
plt.title("Confusion Matrix"); plt.tight_layout(); plt.savefig("model/confusion_matrix.png", dpi=150)
print("\nTop factors:\n", imp.sort_values(ascending=False).head(5).round(3))
