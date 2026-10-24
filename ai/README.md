# AI Brain (Aryam)

Predicts daily risk per zone. Input/output: see `docs/data-format.md`.

Plan:
1. **Baseline (always works):** rule-based score from heat index + risk-factor weights (from Layan).
2. **ML model:** trained on the collected data, improves the baseline.

`data/` training data · `notebooks/` experiments.
