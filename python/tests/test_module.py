"""Checks of the Python module, with QuantLib as an outside reference when it is installed."""

import math

import pytest

import pre

CALL, PUT = pre.OptionType.Call, pre.OptionType.Put
EURO, AMER = pre.Exercise.European, pre.Exercise.American


def test_reference_price_and_aad():
    option, market = pre.VanillaOption(CALL, EURO, 100, 1), pre.Market(100, 0.05, 0.0, 0.2)
    assert pre.black_scholes_price(option, market) == pytest.approx(10.450583572185565)
    assert pre.aad_black_scholes(option, market).delta == pytest.approx(
        pre.black_scholes_greeks(option, market).delta)


def test_implied_vol_returns_none_on_bad_price():
    assert pre.implied_vol(500, pre.VanillaOption(CALL, EURO, 100, 1), pre.Market(100, 0.05)) is None


def quantlib_option(ql, kind, exercise, strike, days, market):
    today = ql.Date(15, 1, 2026)
    ql.Settings.instance().evaluationDate = today
    dc, spot, r, q, vol = ql.Actual365Fixed(), *market
    process = ql.BlackScholesMertonProcess(
        ql.QuoteHandle(ql.SimpleQuote(spot)),
        ql.YieldTermStructureHandle(ql.FlatForward(today, q, dc)),
        ql.YieldTermStructureHandle(ql.FlatForward(today, r, dc)),
        ql.BlackVolTermStructureHandle(ql.BlackConstantVol(today, ql.NullCalendar(), vol, dc)))
    end = today + days
    ex = ql.EuropeanExercise(end) if exercise == EURO else ql.AmericanExercise(today, end)
    side = ql.Option.Call if kind == CALL else ql.Option.Put
    return ql.VanillaOption(ql.PlainVanillaPayoff(side, strike), ex), process


CASES = [(k, strike, days, (100.0, r, q, vol))
         for k in (CALL, PUT) for strike in (80.0, 100.0, 125.0) for days in (30, 365)
         for r, q, vol in ((0.05, 0.0, 0.2), (0.03, 0.06, 0.45))]


@pytest.mark.parametrize("kind,strike,days,market", CASES)
def test_against_quantlib(kind, strike, days, market):
    ql = pytest.importorskip("QuantLib")
    mine, t = pre.Market(*market), days / 365

    option, process = quantlib_option(ql, kind, EURO, strike, days, market)
    option.setPricingEngine(ql.AnalyticEuropeanEngine(process))
    g = pre.black_scholes_greeks(pre.VanillaOption(kind, EURO, strike, t), mine)
    for ours, theirs in ((g.price, option.NPV()), (g.delta, option.delta()),
                         (g.gamma, option.gamma()), (g.vega, option.vega()),
                         (g.theta, option.theta()), (g.rho, option.rho())):
        assert math.isclose(ours, theirs, rel_tol=1e-9, abs_tol=1e-9)

    option, process = quantlib_option(ql, kind, AMER, strike, days, market)
    option.setPricingEngine(ql.QdFpAmericanEngine(process, ql.QdFpAmericanEngine.highPrecisionScheme()))
    american = pre.VanillaOption(kind, AMER, strike, t)
    assert pre.pde_price(american, mine, 800, 800).price == pytest.approx(option.NPV(), abs=3e-3)
    assert pre.binomial_price(american, mine, 2000) == pytest.approx(option.NPV(), abs=5e-3)


@pytest.mark.parametrize("params", [(0.04, 1.5, 0.05, 0.6, -0.7), (0.02, 3.0, 0.04, 1.2, -0.8),
                                    (0.09, 0.5, 0.03, 0.3, 0.2)])
@pytest.mark.parametrize("days", [7, 90, 730])
def test_heston_against_quantlib(params, days):
    ql = pytest.importorskip("QuantLib")
    today = ql.Date(15, 1, 2026)
    ql.Settings.instance().evaluationDate = today
    dc, (v0, kappa, theta, sigma, rho) = ql.Actual365Fixed(), params
    process = ql.HestonProcess(
        ql.YieldTermStructureHandle(ql.FlatForward(today, 0.03, dc)),
        ql.YieldTermStructureHandle(ql.FlatForward(today, 0.01, dc)),
        ql.QuoteHandle(ql.SimpleQuote(100.0)), v0, kappa, theta, sigma, rho)
    engine = ql.AnalyticHestonEngine(ql.HestonModel(process), 1e-12, 1_000_000)
    for ratio in (-1.0, 0.0, 1.0):
        strike = 100 * math.exp(ratio * 0.3 * math.sqrt(days / 365))
        option = ql.VanillaOption(ql.PlainVanillaPayoff(ql.Option.Put, strike),
                                  ql.EuropeanExercise(today + days))
        option.setPricingEngine(engine)
        ours = pre.heston_price(pre.VanillaOption(PUT, EURO, strike, days / 365),
                                pre.Market(100, 0.03, 0.01), pre.HestonParams(*params))
        assert ours == pytest.approx(option.NPV(), abs=1e-8)
