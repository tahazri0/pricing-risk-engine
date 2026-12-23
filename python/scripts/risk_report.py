"""Risk report of an example SPY options book, priced on the calibrated surface.

Usage: PYTHONPATH=build/full/python python python/scripts/risk_report.py
"""

import json
import math
from pathlib import Path

import numpy as np
import pandas as pd

import pre
from build_surface import AMERICAN, CALL, PUT, build, clean, load, make_curve, surface_of

ROOT = Path(__file__).resolve().parents[2]
WINDOW = 500  # trading days in the historical simulation
# One-day moves of the S&P 500. VIX moves are the recorded ones; the VIX did not exist in 1987, so
# a doubling of volatility is assumed there.
STRESSES = {"19 Oct 1987": (-0.205, 1.00), "15 Oct 2008": (-0.090, 0.26), "16 Mar 2020": (-0.120, 0.43)}


def example_book(spot, slices):
    """Sold strangle, partly protected by longer puts, as a dealer might hold after client trades."""
    t = {s["expiry"]: s["t"] for s in slices}
    near, far = "2027-03-19", "2027-06-17"

    def strike(ratio):
        return 5.0 * round(ratio * spot / 5.0)

    rows = [(PUT, strike(0.95), near, -50), (CALL, strike(1.05), near, -30),
            (PUT, strike(0.85), far, 60)]
    options = [(pre.VanillaOption(kind, AMERICAN, k, t[e]), 100.0 * n) for kind, k, e, n in rows]
    labels = [{"type": "put" if kind == PUT else "call", "strike": k, "expiry": e, "contracts": n}
              for kind, k, e, n in rows]
    return options, labels


def historical_shocks(history):
    spot = history["spy_close"] + history["spy_dividend"]
    returns = (spot / history["spy_close"].shift(1) - 1).iloc[1:]
    vols = history["vix_close"].pct_change().iloc[1:]
    return returns, vols


def kupiec(exceptions, days, probability):
    """Likelihood-ratio test that the exception rate is the announced one. Returns the p-value."""
    def log_likelihood(p):
        a = exceptions * math.log(p) if exceptions else 0.0
        return a + (days - exceptions) * math.log(1 - p)

    lr = 2 * (log_likelihood(max(exceptions / days, 1e-300)) - log_likelihood(probability))
    return math.erfc(math.sqrt(max(lr, 0.0) / 2))  # chi-squared with one degree of freedom


def main():
    meta, raw = load()
    curve = make_curve(meta)
    _, slices = build(clean(raw)[0], curve)
    surface = surface_of(slices)
    spot = meta["spot"]
    options, labels = example_book(spot, slices)
    # One carry rate for the book: the one implied by the expiry of the sold options.
    dividend = next(s["dividend"] for s in slices if s["expiry"] == labels[0]["expiry"])

    def book(shares):
        return pre.Portfolio(options, shares, spot, dividend, curve, surface)

    unhedged = book(0.0)
    shares = -round(unhedged.greeks().delta)
    hedged = book(shares)
    g = hedged.greeks()

    history = pd.read_csv(ROOT / "data" / "history.csv", index_col="date")
    returns, vols = historical_shocks(history)
    shocks = [pre.Shock(spot_return=r, vol_return=v) for r, v in zip(returns, vols)]
    pnl = np.array([hedged.pnl(s) for s in shocks])
    pnl_unhedged = np.array([unhedged.pnl(s) for s in shocks])
    simple = np.array([pre.Portfolio.explain(g, spot, s, False) for s in shocks])
    explained = np.array([pre.Portfolio.explain(g, spot, s) for s in shocks])

    # Backtest: each day, the VaR from the previous 500 days against that day's P&L, for a book
    # assumed to be rolled back to today's composition every day.
    limits = np.array([pre.value_at_risk(pnl[i - WINDOW:i], 0.99) for i in range(WINDOW, len(pnl))])
    exceptions = int((pnl[WINDOW:] < -limits).sum())

    last, last_unhedged = pnl[-WINDOW:], pnl_unhedged[-WINDOW:]
    spot_moves = [-0.20, -0.10, -0.05, 0.0, 0.05, 0.10, 0.20]
    vol_moves = [-0.05, 0.0, 0.05, 0.10, 0.20]
    calm = np.abs(returns.to_numpy()) < 0.01

    def r2(estimate, days=slice(None)):
        return float(1 - np.sum((pnl - estimate)[days] ** 2) / np.sum(pnl[days] ** 2))

    report = {
        "book": labels, "shares": shares, "spot": spot,
        "greeks": {n: getattr(g, n) for n in ("value", "delta", "gamma", "vega", "relative_vega", "vanna",
                                                "volga", "theta", "rho")},
        "var99": pre.value_at_risk(last, 0.99), "es975": pre.expected_shortfall(last, 0.975),
        "var99_unhedged": pre.value_at_risk(last_unhedged, 0.99),
        "es975_unhedged": pre.expected_shortfall(last_unhedged, 0.975),
        "worst_day": {"date": str(returns.index[-WINDOW:][int(np.argmin(last))]),
                      "pnl": float(last.min())},
        "backtest": {"days": len(limits), "exceptions": exceptions,
                     "expected": 0.01 * len(limits),
                     "kupiec_p_value": kupiec(exceptions, len(limits), 0.01)},
        "stress": {name: hedged.pnl(pre.Shock(spot_return=s, vol_return=v))
                   for name, (s, v) in STRESSES.items()},
        "scenario_grid": {"spot": spot_moves, "vol": vol_moves,
                          "pnl": [[hedged.pnl(pre.Shock(spot_return=s, vol_shift=v))
                                   for s in spot_moves] for v in vol_moves]},
        "pnl_explain_r2": {
            "calm_days": {"delta_gamma_vega": r2(simple, calm), "with_vanna_volga": r2(explained, calm)},
            "all_days": {"delta_gamma_vega": r2(simple), "with_vanna_volga": r2(explained)}},
    }
    (ROOT / "results" / "risk_report.json").write_text(json.dumps(report, indent=2) + "\n")
    pd.DataFrame({"spot_return": returns, "vix_return": vols, "pnl": pnl, "explained": explained, "explained_simple": simple,
                  "pnl_unhedged": pnl_unhedged}).to_csv(ROOT / "results" / "historical_pnl.csv")
    print(json.dumps(report, indent=1))


if __name__ == "__main__":
    main()
