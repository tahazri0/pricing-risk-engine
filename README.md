# pricing-risk-engine

[![CI](https://github.com/tahazri0/pricing-risk-engine/actions/workflows/ci.yml/badge.svg)](https://github.com/tahazri0/pricing-risk-engine/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

An equity-derivatives pricing and risk engine in C++20, with Python bindings. It rebuilds, at small scale, the chain a bank runs every day: market data, calibration, pricing, sensitivities, risk report.

- **Four pricing methods** that check each other: closed form, binomial tree, Monte Carlo, finite differences. European and American exercise, Asian options.
- **A volatility surface calibrated on live SPY quotes**, free of static arbitrage over the quoted range.
- **A risk engine**: greeks, scenarios, historical VaR and Expected Shortfall with a backtest, P&L explain.
- **Adjoint algorithmic differentiation (AAD)**: 130 sensitivities for 1.3 times the cost of one price, 21 times faster than bumping.

## Results

### Every method is validated against another one

![Convergence of the tree, the PDE solver and Monte Carlo to the closed form](docs/figures/convergence.png)

One-year at-the-money call (S = K = 100, r = 5 %, vol 20 %). The errors fall at the theoretical rates: order 1 for the tree, order 2 for the PDE, 1/√N for Monte Carlo. An antithetic plus control-variate estimator divides the Monte Carlo error by 5, for the same number of payoff evaluations.

The Python test suite also compares prices and greeks with QuantLib on 24 contracts: European values agree to 9 significant digits, American prices to 0.003 (PDE) and 0.005 (tree) on a spot of 100. QuantLib is used in tests only; the engine shares no code with it.

### Volatility surface from SPY options

![Market implied vols and SVI fits for six expiries](docs/figures/smiles.png)

Snapshot of 23 December 2026, 17:32 UTC, SPY at 730.58: 3,623 quotes, of which 2,106 pass the filters and 1,060 out-of-the-money ones enter the fit, over 10 expiries.

- SPY options are American, so implied vols are inverted on the tree, not with Black-Scholes.
- American options do not obey put-call parity. The carry of each expiry is therefore the dividend yield at which near-the-money calls and puts imply the same vol.
- Each expiry is fitted with a 5-parameter SVI curve by a hand-written Levenberg-Marquardt. The root mean square error is 0.06 to 0.19 vol points. That is wider than the median half bid-ask spread (0.02 to 0.06 points): five parameters capture the shape, not every quote.
- No butterfly arbitrage in any slice, and no calendar arbitrage between consecutive slices, on the quoted strikes.

### Risk of an example book

The book has sold 50 puts (695) and 30 calls (765) for March 2027, bought 60 puts (620) for June 2027, and is delta-hedged with shares.

![Loss by spot and volatility scenario, in thousand dollars](docs/figures/scenario_grid.png)

| One-day measure, 500-day history | Unhedged | Delta-hedged |
|---|---:|---:|
| VaR 99 % | $13,689 | $6,951 |
| Expected Shortfall 97.5 % | $22,347 | $13,057 |

The delta hedge halves the VaR but leaves the book short gamma: its worst day in the window is a rally, 9 April 2025, with a loss of $97,144. VaR does not see it, Expected Shortfall does. A backtest over 250 days gives 3 exceptions for 2.5 expected (Kupiec p-value 0.76); a sample this short can only reject gross errors.

![P&L explained by the greeks, without and with vanna and volga](docs/figures/pnl_explain.png)

Delta, gamma and vega alone do not explain the P&L of a hedged book. Adding the cross greeks, vanna and volga, takes R² from 0.27 to 0.96 over all days, and from -0.50 to 0.82 on days when SPY moves by less than 1 %. The worst day lies outside the chart.

### AAD against bump-and-revalue

![Time to compute all sensitivities, by AAD and by bumping](docs/figures/aad_scaling.png)

Asian option with one interest rate and one volatility per period, 20,000 paths, one thread. Bumping needs two valuations per input; AAD needs one backward pass whatever their number. Both reuse the same random draws. The ratio of 1.3 to a single price is flattered by the generation of random numbers, which costs time but needs no differentiation.

The tape is rewound after each path, so memory does not depend on the number of paths. The pricing code is a template: the same source runs on `double` and on the recording type `Number`.

### Speed

One core of a cloud machine, GCC 13, `-O3`:

| Operation | Time |
|---|---:|
| Black-Scholes price | 28 ns |
| Price and 5 closed-form greeks | 43 ns |
| European implied vol | 0.58 µs |
| American implied vol, 201-step tree | 96 µs |
| American option, 1,000-step tree | 0.19 ms |
| American option, 400 × 400 PDE grid | 0.91 ms |
| Monte Carlo, 100,000 samples | 5.8 ms |

## Build

CMake 3.25 or later and a C++20 compiler. GoogleTest, Google Benchmark and pybind11 are downloaded by CMake.

```bash
cmake --preset dev && cmake --build --preset dev --parallel && ctest --preset dev      # sanitizers on
cmake --preset release && cmake --build --preset release --parallel && ctest --preset release
```

Python module, data and reports:

```bash
pip install -r python/requirements.txt
cmake --preset full && cmake --build --preset full --parallel
export PYTHONPATH=build/full/python
python python/scripts/fetch_data.py       # SPY snapshot, during US market hours
python python/scripts/build_surface.py    # implied vols, SVI, arbitrage checks
python python/scripts/risk_report.py      # greeks, scenarios, VaR, P&L explain
build/full/examples/convergence > results/convergence.csv
build/full/examples/aad_scaling > results/aad_scaling.csv
python python/scripts/make_figures.py
```

Raw Yahoo Finance quotes are not redistributed here: the repository holds the fitted parameters and the reports, and the example book is written for expiries of the December 2026 snapshot.

```python
import pre

option = pre.VanillaOption(pre.OptionType.Put, pre.Exercise.American, strike=100, maturity=1.0)
market = pre.Market(spot=100, rate=0.05, dividend=0.01, vol=0.2)
pre.pde_price(option, market).price
```

## Design

```
include/pre/, src/
  math/          normal distribution, root finding, linear algebra, least squares, random numbers
  market/        yield curve
  instruments/   contracts and payoffs
  engines/       closed form, tree, Monte Carlo, PDE
  vol/           implied vol, SVI, volatility surface
  risk/          portfolio, shocks, greeks, VaR, Expected Shortfall
  aad/           tape, Number, adjoint sensitivities
python/          bindings, tests, data and report scripts
tests/ bench/ examples/
```

Contracts, market data and pricing methods are separate, so any method can price any contract it supports. Random numbers come from `mt19937_64` and an inverse normal CDF rather than `std::normal_distribution`, whose output depends on the standard library.

## Limits

- One underlying, one currency; flat rate, carry and vol per option (no local or stochastic volatility).
- Dividends are a continuous yield, not dated cash amounts, which matters most for American calls around ex-dividend dates.
- Treasury par yields are used as zero rates at the short expiries involved.
- In the historical simulation, implied vols move in proportion to the VIX whatever their expiry, which overstates the moves of long-dated options.
- The VaR backtest assumes a constant book.

## License

MIT
