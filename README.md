# pricing-risk-engine

[![CI](https://github.com/tahazri0/pricing-risk-engine/actions/workflows/ci.yml/badge.svg)](https://github.com/tahazri0/pricing-risk-engine/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

An equity-derivatives pricing and risk engine in C++20, with Python bindings. It rebuilds, at small scale, the chain a bank runs every day: market data, calibration, pricing, sensitivities, risk report.

- **Four pricing methods** that check each other: closed form, binomial tree, Monte Carlo, finite differences. European and American exercise, Asian options.
- **A volatility surface calibrated on live SPY quotes**, free of static arbitrage over the quoted range.
- **The Heston stochastic-volatility model**, priced by Fourier integration, checked by simulation, and fitted to the whole SPY surface.
- **A risk engine**: greeks, scenarios, historical VaR and Expected Shortfall with a backtest, P&L explain.
- **A delta-hedging simulator** that shows where the P&L of an option seller comes from.
- **Adjoint algorithmic differentiation (AAD)**: 130 sensitivities for 1.3 times the cost of one price, 21 times faster than bumping.
- **A web interface** in English and French, where the C++ engine runs inside the browser.

## Interface

**[Open it: pricing-risk-engine.vercel.app](https://pricing-risk-engine.vercel.app)**

![The SPY volatility surface in the web interface](docs/figures/interface.png)

The C++ library is compiled to WebAssembly, so every number on the page comes from this engine, on the visitor's device, without a server. The page works on a phone, can be installed, and then runs offline.

- **Surface**: bend the SPY volatility surface, by SVI curve or with Heston, and see when arbitrage appears.
- **Price**: one option, up to four methods, the greeks.
- **Hedge**: sell a call and follow the hedge through a simulated year, then through 3,000 of them.
- **Risk**: edit a book and drag it through spot and volatility scenarios.
- **Speed**: AAD against bumping, live. The gap is smaller than in the native build below, because WebAssembly slows the two methods differently.

```bash
cd web && npm ci && npm run dev
```

`web/scripts/build-wasm.sh` rebuilds the engine with Emscripten; its output is committed, so the page builds without a C++ toolchain. `npm test` checks the WebAssembly prices, vols, hedges and scenarios against numbers written by the native library.

## Results

### Every method is validated against another one

![Convergence of the tree, the PDE solver and Monte Carlo to the closed form](docs/figures/convergence.png)

One-year at-the-money call (S = K = 100, r = 5 %, vol 20 %). The errors fall at the theoretical rates: order 1 for the tree, order 2 for the PDE, 1/√N for Monte Carlo. An antithetic plus control-variate estimator divides the Monte Carlo error by 5, for the same number of payoff evaluations.

The Python test suite also compares prices and greeks with QuantLib on 24 contracts: European values agree to 9 significant digits, American prices to 0.003 (PDE) and 0.005 (tree) on a spot of 100. Heston prices agree with QuantLib to 1e-8 on 27 cases. QuantLib is used in tests only; the engine shares no code with it.

### Volatility surface from SPY options

![Market implied vols and SVI fits for six expiries](docs/figures/smiles.png)

Snapshot of 23 December 2026, 17:32 UTC, SPY at 730.58: 3,623 quotes, of which 2,106 pass the filters and 1,060 out-of-the-money ones enter the fit, over 10 expiries.

- SPY options are American, so implied vols are inverted on the tree, not with Black-Scholes.
- American options do not obey put-call parity. The carry of each expiry is therefore the dividend yield at which near-the-money calls and puts imply the same vol.
- Each expiry is fitted with a 5-parameter SVI curve by a hand-written Levenberg-Marquardt. The root mean square error is 0.07 to 0.20 vol points. That is wider than the median half bid-ask spread (0.02 to 0.06 points): five parameters capture the shape, not every quote.
- Two constraints keep the parameters meaningful beyond the quotes: the wings obey Lee's bound, b(1 + |ρ|) ≤ 2, and the centre m stays among the quoted strikes. Without them, five of the ten fits ran off to b = ∞ and ρ = 1 with an equally good error, a reminder that a small residual does not prove a sound fit.
- No butterfly arbitrage in any slice, and no calendar arbitrage between consecutive slices, on the quoted strikes.

### Heston: one model for the whole surface

![Market quotes, SVI and Heston for three expiries](docs/figures/heston.png)

SVI draws each expiry separately, with 50 parameters in total, and says nothing about how volatility moves. Heston describes the dynamics with five parameters for all strikes and expiries. The price of that economy is accuracy: 0.67 vol points of root mean square error, against 0.14 for SVI.

| Parameter | Fit | Meaning |
|---|---:|---|
| √v0 | 12.8 % | vol today |
| √θ | 23.5 % | long-run vol |
| κ | 4.92 | a gap to the long run halves in about 51 days |
| σ | 1.71 | vol of vol |
| ρ | -0.74 | vol rises when the index falls |

The misfit has a known shape: just above the forward the model is too low, and at two weeks its smile is too curved. A pure diffusion struggles with short expiries; jumps are the usual remedy. The Feller ratio is 0.19, far below 1, so the variance can touch zero. That is why the simulation uses Andersen's QE scheme.

### Hedging a sold option

![Hedging error against frequency, and P&L against realized vol](docs/figures/hedging.png)

A one-year at-the-money call is sold at 20 % vol for $10.45 and delta-hedged along 100,000 simulated paths.

- The error shrinks as 1/√n: a standard deviation of $1.92 with monthly hedging, $0.44 with daily hedging.
- The mean depends on the vol that is realized, not on the direction of the market: +$1.96 at 15 %, -$1.99 at 25 %.
- With costs of 0.05 % per trade, daily hedging loses $0.28 on average. Hedging four times a day loses $0.53: less risk has a price.

### Risk of an example book

The book has sold 50 puts (695) and 30 calls (765) for March 2027, bought 60 puts (620) for June 2027, and is delta-hedged with shares.

![Loss by spot and volatility scenario, in thousand dollars](docs/figures/scenario_grid.png)

| One-day measure, 500-day history | Unhedged | Delta-hedged |
|---|---:|---:|
| VaR 99 % | $13,820 | $6,886 |
| Expected Shortfall 97.5 % | $22,465 | $13,089 |

The delta hedge halves the VaR but leaves the book short gamma: its worst day in the window is a rally, 9 April 2025, with a loss of $97,188. VaR does not see it, Expected Shortfall does. A backtest over 250 days gives 3 exceptions for 2.5 expected (Kupiec p-value 0.76); a sample this short can only reject gross errors.

![P&L explained by the greeks, without and with vanna and volga](docs/figures/pnl_explain.png)

Delta, gamma and vega alone do not explain the P&L of a hedged book. Adding the cross greeks, vanna and volga, takes R² from 0.27 to 0.95 over all days, and from -0.43 to 0.80 on days when SPY moves by less than 1 %. The worst day lies outside the chart.

### AAD against bump-and-revalue

![Time to compute all sensitivities, by AAD and by bumping](docs/figures/aad_scaling.png)

Asian option with one interest rate and one volatility per period, 20,000 paths, one thread. Bumping needs two valuations per input; AAD needs one backward pass whatever their number. Both reuse the same random draws. The ratio of 1.3 to a single price is flattered by the generation of random numbers, which costs time but needs no differentiation.

The tape is rewound after each path, so memory does not depend on the number of paths. The pricing code is a template: the same source runs on `double` and on the recording type `Number`.

### Several cores

| Threads | Time | Speed-up |
|---:|---:|---:|
| 1 | 307 ms | 1.0 |
| 2 | 157 ms | 2.0 |
| 3 | 113 ms | 2.7 |
| 4 | 86 ms | 3.6 |

Asian option, 12 fixings, 1,000,000 samples, 4-core Linux virtual machine on an Apple Silicon Mac. The simulation is cut into fixed blocks of 8,192 samples, each with its own random stream, and blocks are merged in order. The result is therefore identical to the last bit for any number of threads, which a test checks.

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
| Heston price, 384-point integration | 95 µs |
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
python python/scripts/calibrate_heston.py # Heston on the same quotes
python python/scripts/risk_report.py      # greeks, scenarios, VaR, P&L explain
build/full/examples/convergence > results/convergence.csv
build/full/examples/aad_scaling > results/aad_scaling.csv
build/full/examples/hedging > results/hedging.csv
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
  engines/       closed form, tree, Monte Carlo, PDE, Heston
  vol/           implied vol, SVI, volatility surface
  risk/          portfolio, shocks, greeks, VaR, Expected Shortfall, hedging
  aad/           tape, Number, adjoint sensitivities
python/          bindings, tests, data and report scripts
web/             WebAssembly bindings and browser interface
tests/ bench/ examples/
```

Contracts, market data and pricing methods are separate, so any method can price any contract it supports. Random numbers come from `mt19937_64` and an inverse normal CDF rather than `std::normal_distribution`, whose output depends on the standard library.

## Limits

- One underlying, one currency; flat rate, carry and vol per option. Heston prices European options only and is not used by the risk engine.
- Dividends are a continuous yield, not dated cash amounts, which matters most for American calls around ex-dividend dates.
- Treasury par yields are used as zero rates at the short expiries involved.
- In the historical simulation, implied vols move in proportion to the VIX whatever their expiry, which overstates the moves of long-dated options.
- The VaR backtest assumes a constant book.

## License

MIT
