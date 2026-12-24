"""Collect the published results the web page needs into web/src/data/spy.json."""

import json
from pathlib import Path

import numpy as np
import pandas as pd

ROOT = Path(__file__).resolve().parents[2]


def main():
    snapshot = json.loads((ROOT / "data" / "snapshot.json").read_text())
    risk = json.loads((ROOT / "results" / "risk_report.json").read_text())
    heston = json.loads((ROOT / "results" / "heston_fit.json").read_text())
    slices = pd.read_csv(ROOT / "data" / "svi_slices.csv")
    out = {
        "date": snapshot["timestamp_utc"], "spot": snapshot["spot"],
        "slices": [{"expiry": s.expiry, "t": s.t, "rate": s.rate, "dividend": s.dividend,
                    "forward": s.forward, "kMin": s.k_min, "kMax": s.k_max,
                    "svi": [s.a, s.b, s.rho, s.m, s.s]} for s in slices.itertuples()],
        "curve": {"times": [float(t) for t in snapshot["par_yields"]],
                  "rates": [2 * float(np.log1p(r / 2)) for r in snapshot["par_yields"].values()]},
        "heston": list(heston["params"].values()),
        "book": risk["book"],
        "risk": {k: risk[k] for k in ("var99", "es975", "worst_day")},
    }
    path = ROOT / "web" / "src" / "data" / "spy.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(out, indent=1) + "\n")


if __name__ == "__main__":
    main()
