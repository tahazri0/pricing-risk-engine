"""Fit one Heston model to the whole SPY surface and compare it with the SVI slices.

Reads data/implied_vols.csv, written by build_surface.py.
Usage: PYTHONPATH=build/full/python python python/scripts/calibrate_heston.py
"""

import json
from pathlib import Path

import numpy as np
import pandas as pd

import pre

ROOT = Path(__file__).resolve().parents[2]


def main():
    quotes = pd.read_csv(ROOT / "data" / "implied_vols.csv").sort_values(["t", "k"])
    # Every expiry has the same total weight, whatever its number of quotes.
    weight = 1 / quotes.groupby("t")["k"].transform("size")
    fit = pre.calibrate_heston(quotes["k"].tolist(), quotes["t"].tolist(), quotes["iv"].tolist(),
                               weight.tolist())
    p = fit.params

    rows, curves = [], []
    for t, d in quotes.groupby("t"):
        model = pre.HestonSlice(p, t)
        k = d["k"].to_numpy()
        error, svi_error = model.implied_vol(k) - d["iv"], d["svi_iv"] - d["iv"]
        rows.append({"expiry": d["expiry"].iloc[0], "days": 365 * t, "quotes": len(d),
                     "heston_rmse": float(np.sqrt((error**2).mean())),
                     "svi_rmse": float(np.sqrt((svi_error**2).mean()))})
        grid = np.linspace(k.min(), k.max(), 120)
        curves.append(pd.DataFrame({"expiry": rows[-1]["expiry"], "k": grid,
                                    "iv": model.implied_vol(grid)}))
    report = {
        "params": {n: getattr(p, n) for n in ("v0", "kappa", "theta", "sigma", "rho")},
        "vol_today": p.v0**0.5, "vol_long_run": p.theta**0.5, "feller_ratio": p.feller_ratio,
        "rmse": fit.rmse, "svi_rmse": float(np.sqrt(((quotes["svi_iv"] - quotes["iv"])**2).mean())),
        "by_expiry": rows}
    (ROOT / "results" / "heston_fit.json").write_text(json.dumps(report, indent=2) + "\n")
    pd.concat(curves).to_csv(ROOT / "results" / "heston_curves.csv", index=False,
                             float_format="%.6f")
    print(json.dumps(report, indent=1))


if __name__ == "__main__":
    main()
