"""SPY snapshot -> implied vols -> SVI surface, with no-arbitrage checks.

Usage: PYTHONPATH=build/full/python python python/scripts/build_surface.py
"""

import json
from pathlib import Path

import numpy as np
import pandas as pd

import pre

ROOT = Path(__file__).resolve().parents[2]
CALL, PUT = pre.OptionType.Call, pre.OptionType.Put
AMERICAN = pre.Exercise.American
TREE_STEPS = 201
MAX_RELATIVE_SPREAD = 0.25
MIN_BID = 0.10


def load(folder=ROOT / "data"):
    meta = json.loads((folder / "snapshot.json").read_text())
    quotes = pd.read_csv(folder / "spy_options.csv")
    now = pd.Timestamp(meta["timestamp_utc"])
    close = pd.to_datetime(quotes["expiry"]).dt.tz_localize("America/New_York") + pd.Timedelta(hours=16)
    quotes["t"] = (close - now).dt.total_seconds() / (365 * 86400)
    return meta, quotes


def make_curve(meta):
    """Semi-annual yields to continuous compounding. The option expiries lie between the 3-month
    and 5-year points, where the difference between par and zero yields is a few basis points."""
    times = sorted(float(t) for t in meta["par_yields"])
    return pre.YieldCurve(times, [2 * np.log1p(meta["par_yields"][str(t)] / 2) for t in times])


def clean(quotes):
    """Drops quotes that carry no usable price. Returns the survivors and a count per reason."""
    q, reasons = quotes.copy(), {}
    q["mid"] = 0.5 * (q["bid"] + q["ask"])

    def drop(name, bad):
        nonlocal q
        reasons[name] = int(bad.sum())
        q = q[~bad]

    drop("no usable bid", ~(q["bid"] >= MIN_BID))
    drop("crossed or missing ask", ~(q["ask"] > q["bid"]))
    drop("spread above 25 % of mid", (q["ask"] - q["bid"]) / q["mid"] > MAX_RELATIVE_SPREAD)
    drop("no open interest", ~(q["openInterest"].fillna(0) > 0))
    drop("strike outside 60 %-140 % of spot", ~(q["strike"] / q["spot"]).between(0.6, 1.4))
    return q, reasons


def vol_of(row, rate, dividend):
    option = pre.VanillaOption(CALL if row.type == "call" else PUT, AMERICAN, row.strike, row.t)
    vol = pre.implied_vol(row.mid, option, pre.Market(row.spot, rate, dividend), TREE_STEPS)
    return np.nan if vol is None else vol


def implied_dividend(group, rate):
    """Dividend yield at which calls and puts of the same near-the-money strikes agree in vol.

    American options do not obey put-call parity, so parity cannot be used directly."""
    pairs = group.pivot_table(index="strike", columns="type", values="mid").dropna()
    spot, t = group["spot"].iloc[0], group["t"].iloc[0]
    strikes = pairs.index[np.argsort(np.abs(pairs.index.to_numpy() - spot))[:8]]

    def vol(kind, strike, q):
        row = pd.Series({"type": kind, "strike": strike, "t": t, "spot": spot,
                         "mid": pairs.loc[strike, kind]})
        # A price below the model's lower bound means the vol is pushed to its floor.
        return np.nan_to_num(vol_of(row, rate, q), nan=0.0)

    def gap(q):
        return np.median([vol("call", k, q) - vol("put", k, q) for k in strikes])

    lo, hi = -0.10, 0.15  # call vol rises with q, put vol falls: the gap is increasing
    if not gap(lo) < 0 < gap(hi):
        raise ValueError(f"no implied dividend for {group['expiry'].iloc[0]}")
    for _ in range(40):
        mid = 0.5 * (lo + hi)
        lo, hi = (mid, hi) if gap(mid) < 0 else (lo, mid)
    return 0.5 * (lo + hi)


def build(quotes, curve):
    points, slices = [], []
    for expiry, group in quotes.groupby("expiry"):
        group = group.copy()
        t, spot = group["t"].iloc[0], group["spot"].iloc[0]
        rate = curve.zero_rate(t)
        q = implied_dividend(group, rate)
        forward = spot * np.exp((rate - q) * t)
        # Out-of-the-money options only: most liquid, and least affected by early exercise.
        otm = group[(group["type"] == "call") == (group["strike"] >= forward)].copy()
        otm["iv"] = [vol_of(r, rate, q) for r in otm.itertuples()]
        otm = otm.dropna(subset=["iv"])
        otm["k"] = np.log(otm["strike"] / forward)
        # Far wings, beyond five standard deviations, are mostly bid-ask noise.
        atm = otm.loc[otm["k"].abs().idxmin(), "iv"]
        otm = otm[otm["k"].abs() < 5 * atm * np.sqrt(t)]
        # Weight = vega^2 / spread^2: how precisely each price pins down its vol.
        vega = np.array([pre.black_scholes_greeks(
            pre.VanillaOption(CALL, pre.Exercise.European, r.strike, t),
            pre.Market(spot, rate, q, r.iv)).vega for r in otm.itertuples()])
        otm["iv_half_spread"] = 0.5 * (otm["ask"] - otm["bid"]) / vega
        weight = 1 / np.maximum(otm["iv_half_spread"], 0.001) ** 2
        fit = pre.calibrate_svi(otm["k"].tolist(), otm["iv"].tolist(), t,
                                (weight / weight.mean()).tolist())
        otm["svi_iv"] = np.sqrt(fit.params.total_variance(otm["k"].to_numpy()) / t)
        points.append(otm)
        slices.append({"expiry": expiry, "t": t, "rate": rate, "dividend": q, "forward": forward,
                       "atm_vol": float(np.sqrt(fit.params.total_variance(0.0) / t)),
                       "quotes": len(otm), "rmse": fit.rmse,
                       "median_half_spread": float(otm["iv_half_spread"].median()),
                       "k_min": otm["k"].min(), "k_max": otm["k"].max(), "params": fit.params})
    return pd.concat(points), slices


def surface_of(slices):
    return pre.VolSurface([s["t"] for s in slices], [s["params"] for s in slices])


def arbitrage_report(slices):
    """Butterfly on each quoted range; calendar on the range shared by consecutive expiries."""
    for s in slices:
        s["min_g"] = float(np.min(s["params"].butterfly_g(np.linspace(s["k_min"], s["k_max"], 401))))
    for a, b in zip(slices, slices[1:]):
        k = np.linspace(max(a["k_min"], b["k_min"]), min(a["k_max"], b["k_max"]), 401)
        b["min_calendar"] = float(np.min(b["params"].total_variance(k) - a["params"].total_variance(k)))


def main():
    meta, raw = load()
    quotes, reasons = clean(raw)
    print(f"Snapshot {meta['timestamp_utc']}, spot {meta['spot']}")
    print(f"{len(raw)} quotes, {len(quotes)} kept. Dropped: {reasons}")
    points, slices = build(quotes, make_curve(meta))
    arbitrage_report(slices)
    table = pd.DataFrame(slices)
    for name in ("a", "b", "rho", "m", "s"):
        table[name] = [getattr(p, name) for p in table["params"]]
    table = table.drop(columns="params")
    table.to_csv(ROOT / "data" / "svi_slices.csv", index=False)
    points.to_csv(ROOT / "data" / "implied_vols.csv", index=False)
    print(table[["expiry", "quotes", "rate", "dividend", "atm_vol", "rmse", "median_half_spread",
                 "min_g", "min_calendar"]].to_string(index=False, float_format="%.5f"))


if __name__ == "__main__":
    main()
