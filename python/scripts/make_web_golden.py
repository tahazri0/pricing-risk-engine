"""Write web/tests/golden.json: numbers of the native library that the WebAssembly build must match.

Usage: PYTHONPATH=build/full/python python python/scripts/make_web_golden.py
"""

import json
from pathlib import Path

import numpy as np

import pre

TESTS = Path(__file__).resolve().parents[2] / "web" / "tests"
CALL, PUT = pre.OptionType.Call, pre.OptionType.Put
EURO, AMER = pre.Exercise.European, pre.Exercise.American


def prices():
    rows = []
    for call in (True, False):
        for american in (True, False):
            for strike, t, r, q, vol in ((100, 1.0, 0.05, 0.0, 0.2), (80, 0.1, 0.03, 0.02, 0.45),
                                         (130, 2.5, 0.04, 0.06, 0.3)):
                o = pre.VanillaOption(CALL if call else PUT, AMER if american else EURO, strike, t)
                m = pre.Market(100, r, q, vol)
                row = {"call": call, "american": american, "spot": 100, "strike": strike,
                       "maturity": t, "rate": r, "dividend": q, "vol": vol,
                       "tree": pre.binomial_price(o, m, 500), "pde": pre.pde_price(o, m, 200, 200).price}
                if not american:
                    config = pre.McConfig(20000, antithetic=True, control_variate=True)
                    row["closed"] = pre.black_scholes_price(o, m)
                    row["mc"] = pre.mc_european(o, m, config).price
                rows.append(row)
    return rows


def vols():
    k, t = np.linspace(-0.3, 0.15, 10), 0.4
    svi, heston = [-0.05, 0.18, 0.2, 0.18, 0.31], [0.0165, 4.9, 0.055, 1.7, -0.735]
    return {"k": k.tolist(), "t": t, "svi": svi, "heston": heston,
            "sviVols": np.sqrt(pre.SviParams(*svi).total_variance(k) / t).tolist(),
            "hestonVols": pre.HestonSlice(pre.HestonParams(*heston), t).implied_vol(k).tolist()}


def hedge():
    path = json.loads((TESTS / "path.json").read_text())
    pnl = pre.hedge_pnl(path, pre.VanillaOption(CALL, EURO, 100, 1), pre.Market(100, 0.05, 0.0, 0.2), 0.001)
    return {"path": path, "pnl": pnl}


def book():
    svi = [[-0.035, 0.148, 0.22, 0.153, 0.263], [-0.092, 0.237, 0.227, 0.252, 0.428]]
    times, rates, maturities = [0.25, 5.0], [0.043, 0.048], [0.24, 0.48]
    lines = [[0, 1, 695, 0.24, -5000], [1, 0, 765, 0.24, -3000], [0, 1, 620, 0.48, 6000]]
    options = [(pre.VanillaOption(CALL if c else PUT, AMER if a else EURO, k, t), q) for c, a, k, t, q in lines]
    p = pre.Portfolio(options, 410, 730.0, 0.002, pre.YieldCurve(times, rates),
                      pre.VolSurface(maturities, [pre.SviParams(*s) for s in svi]), 200)
    shocks = [(-0.1, 0.05, 0), (0.07, -0.02, 3), (0.0, 0.1, 10)]
    return {"args": [sum(lines, []), 410, 730.0, 0.002, times, rates, maturities, sum(svi, [])],
            "shocks": [x for s in shocks for x in s],
            "pnl": [p.pnl(pre.Shock(spot_return=s, vol_shift=v, days=d)) for s, v, d in shocks]}


if __name__ == "__main__":
    out = {"prices": prices(), "vols": vols(), "hedge": hedge(), "book": book()}
    (TESTS / "golden.json").write_text(json.dumps(out) + "\n")
