"""Download a SPY snapshot from Yahoo Finance and store it as CSV files.

Everything else in the project reads the files. Raw quotes stay out of the repository: Yahoo's
terms allow personal use, not redistribution.
Run it while the US market is open: outside trading hours many quotes are stale or zero.
"""

import argparse
import json
import time
from datetime import datetime, timezone
from pathlib import Path

import pandas as pd
import yfinance as yf

ROOT = Path(__file__).resolve().parents[2]
# Yahoo tickers of US Treasury yields, and their maturity in years.
RATE_TICKERS = {"^IRX": 0.25, "^FVX": 5.0, "^TNX": 10.0, "^TYX": 30.0}
TARGET_DAYS = [14, 30, 45, 60, 90, 120, 180, 270, 365, 540]


def pick_expiries(expiries, today):
    """The listed expiry closest to each target, without duplicates."""
    days = {e: (pd.Timestamp(e) - today).days for e in expiries}
    chosen = {min(days, key=lambda e: abs(days[e] - target)) for target in TARGET_DAYS}
    return sorted(e for e in chosen if days[e] >= 7)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "data")
    out = parser.parse_args().out
    out.mkdir(parents=True, exist_ok=True)

    spy = yf.Ticker("SPY")
    expiries = spy.options
    if not expiries:
        raise SystemExit("Yahoo returned no option expiry (rate limit?). Try again later.")
    now = datetime.now(timezone.utc)
    frames, spots = [], []
    for expiry in pick_expiries(expiries, pd.Timestamp(now.date())):
        chain = spy.option_chain(expiry)
        spots.append(chain.underlying["regularMarketPrice"])
        for kind, table in (("call", chain.calls), ("put", chain.puts)):
            keep = table[["strike", "bid", "ask", "lastPrice", "volume", "openInterest"]].copy()
            keep.insert(0, "type", kind)
            keep.insert(0, "expiry", expiry)
            keep["spot"] = spots[-1]
            frames.append(keep)
        time.sleep(1.0)
    pd.concat(frames).to_csv(out / "spy_options.csv", index=False)

    history = spy.history(period="3y", auto_adjust=False)
    vix = yf.Ticker("^VIX").history(period="3y", auto_adjust=False)
    history.index, vix.index = history.index.date, vix.index.date
    daily = pd.DataFrame({"spy_close": history["Close"], "spy_dividend": history["Dividends"],
                          "vix_close": vix["Close"]}).dropna()
    daily.index.name = "date"
    daily.to_csv(out / "history.csv")

    rates = {t: float(yf.Ticker(k).history(period="5d")["Close"].iloc[-1]) / 100
             for k, t in RATE_TICKERS.items()}
    trailing = history["Dividends"].iloc[-252:].sum()
    meta = {"timestamp_utc": now.isoformat(timespec="seconds"), "spot": spots[len(spots) // 2],
            "dividend_yield": float(trailing / spots[-1]),
            "par_yields": {str(t): r for t, r in rates.items()}}
    (out / "snapshot.json").write_text(json.dumps(meta, indent=2) + "\n")
    print(json.dumps(meta, indent=2))
    print(f"{sum(map(len, frames))} option quotes, {len(daily)} trading days -> {out}")


if __name__ == "__main__":
    main()
