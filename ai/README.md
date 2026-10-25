# سَبْق | SABQ — جزء الذكاء الاصطناعي (أريام)

## التشغيل (4 أوامر)
```bash
pip install -r requirements.txt
python generate_data.py     # يولّد data/synthetic_site_data.csv (بيانات محاكاة)
python train_model.py       # يدرّب ويحفظ model/sabq_model.joblib + رسوم العرض
uvicorn app:app --host 0.0.0.0 --port 8000
```
التوثيق التفاعلي: http://localhost:8000/docs

## الملفات
| الملف | وظيفته | الموعد |
|---|---|---|
| schema.json | شكل المدخلات/المخرجات (اعتمديه مع سطام) | 27 أكتوبر |
| generate_data.py | توليد بيانات التدريب الاصطناعية | 1 نوفمبر |
| train_model.py | النموذج الأول + التقييم + Feature Importance | 4 نوفمبر |
| predictor.py / app.py | الـ API (/predict و /heatmap) | 5–9 نوفمبر |
| demo_scenarios.py / demo_heatmap.py | أمثلة العرض | قبل 13 نوفمبر |

## ربط سطام (الجهاز)
```bash
curl -X POST http://IP:8000/predict -H "Content-Type: application/json" -d @example.json
```
`/heatmap` يستقبل **قائمة** مناطق (كل منطقة بنفس شكل /predict) ويرجع شبكة 5x5 + أعلى 3 مناطق خطورة.
خلي سطام يرسل بيانات الحساس + الطقس، والـ API يرجّع المستوى والدرجة والأسباب.

## ملاحظات للعرض (بصدق)
- البيانات **محاكاة** مبنية على قواعد سلامة منطقية + ضوضاء عشوائية؛ الخطوة التالية: ربطها بسجلات حوادث حقيقية من الشركاء.
- عتبة التنبيه "عالي" مخفّضة عمداً (احتمال ≥ 30%) — نهج السلامة أولاً: نفضّل إنذاراً زائداً على حادث فائت.
- الدقة تقيس مدى تعلّم النموذج للقواعد، وليست دقة على حوادث واقعية.
