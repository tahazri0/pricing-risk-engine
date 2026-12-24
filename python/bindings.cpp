#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "pre/aad/greeks.hpp"
#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/engines/heston.hpp"
#include "pre/engines/monte_carlo.hpp"
#include "pre/engines/pde.hpp"
#include "pre/risk/hedging.hpp"
#include "pre/risk/portfolio.hpp"
#include "pre/risk/var.hpp"
#include "pre/vol/implied_vol.hpp"
#include "pre/vol/svi.hpp"

namespace py = pybind11;
using namespace pybind11::literals;
using namespace pre;

PYBIND11_MODULE(pre, m) {
  m.doc() = "C++20 derivatives pricing and risk engine";

  py::enum_<OptionType>(m, "OptionType")
      .value("Call", OptionType::Call)
      .value("Put", OptionType::Put);
  py::enum_<Exercise>(m, "Exercise")
      .value("European", Exercise::European)
      .value("American", Exercise::American);

  py::class_<VanillaOption>(m, "VanillaOption")
      .def(py::init<OptionType, Exercise, double, double>(), "type"_a, "exercise"_a, "strike"_a,
           "maturity"_a)
      .def_readonly("type", &VanillaOption::type)
      .def_readonly("exercise", &VanillaOption::exercise)
      .def_readonly("strike", &VanillaOption::strike)
      .def_readonly("maturity", &VanillaOption::maturity);
  py::class_<Market>(m, "Market")
      .def(py::init<double, double, double, double>(), "spot"_a, "rate"_a, "dividend"_a = 0.0,
           "vol"_a = 0.0);

  py::class_<Greeks>(m, "Greeks")
      .def_readonly("price", &Greeks::price)
      .def_readonly("delta", &Greeks::delta)
      .def_readonly("gamma", &Greeks::gamma)
      .def_readonly("vega", &Greeks::vega)
      .def_readonly("theta", &Greeks::theta)
      .def_readonly("rho", &Greeks::rho);
  m.def("black_scholes_price", &black_scholes_price, "option"_a, "market"_a);
  m.def("black_scholes_greeks", &black_scholes_greeks, "option"_a, "market"_a);
  m.def("binomial_price", &binomial_price, "option"_a, "market"_a, "steps"_a);

  py::class_<PdeResult>(m, "PdeResult")
      .def_readonly("price", &PdeResult::price)
      .def_readonly("delta", &PdeResult::delta)
      .def_readonly("gamma", &PdeResult::gamma);
  m.def(
      "pde_price",
      [](const VanillaOption& o, const Market& k, int space, int time) {
        return pde_price(o, k, {space, time});
      },
      "option"_a, "market"_a, "space_steps"_a = 400, "time_steps"_a = 400);

  py::class_<McResult>(m, "McResult")
      .def_readonly("price", &McResult::price)
      .def_readonly("std_error", &McResult::std_error);
  py::class_<McConfig>(m, "McConfig")
      .def(py::init([](std::size_t n, std::uint64_t seed, bool anti, bool control,
                       unsigned threads) { return McConfig{n, seed, anti, control, threads}; }),
           "samples"_a = 100'000, "seed"_a = 42, "antithetic"_a = false,
           "control_variate"_a = false, "threads"_a = 1);
  m.def("mc_european", &mc_european, "option"_a, "market"_a, "config"_a = McConfig{},
        py::call_guard<py::gil_scoped_release>());
  m.def("mc_asian", &mc_asian, "option"_a, "market"_a, "fixings"_a, "config"_a = McConfig{},
        py::call_guard<py::gil_scoped_release>());

  m.def("implied_vol", &implied_vol, "price"_a, "option"_a, "market"_a, "tree_steps"_a = 201,
        "Returns None when the price breaks the no-arbitrage bounds.");

  py::class_<SviParams>(m, "SviParams")
      .def(py::init<double, double, double, double, double>(), "a"_a, "b"_a, "rho"_a, "m"_a, "s"_a)
      .def_readonly("a", &SviParams::a)
      .def_readonly("b", &SviParams::b)
      .def_readonly("rho", &SviParams::rho)
      .def_readonly("m", &SviParams::m)
      .def_readonly("s", &SviParams::s)
      .def("total_variance", py::vectorize(&SviParams::total_variance))
      .def("butterfly_g", py::vectorize(&SviParams::butterfly_g));
  py::class_<SviFit>(m, "SviFit")
      .def_readonly("params", &SviFit::params)
      .def_readonly("rmse", &SviFit::rmse)
      .def_readonly("converged", &SviFit::converged);
  m.def(
      "calibrate_svi",
      [](const std::vector<double>& k, const std::vector<double>& v, double t,
         const std::vector<double>& w) { return calibrate_svi(k, v, t, w); },
      "log_moneyness"_a, "implied_vols"_a, "maturity"_a, "weights"_a = std::vector<double>{});
  py::class_<VolSurface>(m, "VolSurface")
      .def(py::init<double>(), "flat_vol"_a)
      .def(py::init<std::vector<double>, std::vector<SviParams>>(), "maturities"_a, "slices"_a)
      .def("vol", py::vectorize(&VolSurface::vol), "log_moneyness"_a, "maturity"_a)
      .def("min_butterfly", &VolSurface::min_butterfly, "k_min"_a, "k_max"_a, "points"_a = 201)
      .def("min_calendar", &VolSurface::min_calendar, "k_min"_a, "k_max"_a, "points"_a = 201);

  py::class_<HestonParams>(m, "HestonParams")
      .def(py::init<double, double, double, double, double>(), "v0"_a, "kappa"_a, "theta"_a,
           "sigma"_a, "rho"_a)
      .def_readonly("v0", &HestonParams::v0)
      .def_readonly("kappa", &HestonParams::kappa)
      .def_readonly("theta", &HestonParams::theta)
      .def_readonly("sigma", &HestonParams::sigma)
      .def_readonly("rho", &HestonParams::rho)
      .def_property_readonly("feller_ratio", &HestonParams::feller_ratio);
  py::class_<HestonSlice>(m, "HestonSlice")
      .def(py::init<const HestonParams&, double>(), "params"_a, "maturity"_a)
      .def("implied_vol", py::vectorize(&HestonSlice::implied_vol), "log_moneyness"_a);
  m.def("heston_price", &heston_price, "option"_a, "market"_a, "params"_a);
  m.def("mc_heston", &mc_heston, "option"_a, "market"_a, "params"_a, "steps"_a,
        "config"_a = McConfig{}, py::call_guard<py::gil_scoped_release>());
  py::class_<HestonFit>(m, "HestonFit")
      .def_readonly("params", &HestonFit::params)
      .def_readonly("rmse", &HestonFit::rmse)
      .def_readonly("iterations", &HestonFit::iterations)
      .def_readonly("converged", &HestonFit::converged);
  m.def(
      "calibrate_heston",
      [](const std::vector<double>& k, const std::vector<double>& t, const std::vector<double>& vol,
         const std::vector<double>& weight) {
        if (k.size() != t.size() || k.size() != vol.size() || k.size() != weight.size())
          throw std::invalid_argument("calibrate_heston: sizes must match");
        std::vector<VolQuote> quotes;
        for (std::size_t i = 0; i < k.size(); ++i)
          quotes.push_back({k[i], t[i], vol[i], weight[i]});
        return calibrate_heston(quotes);
      },
      "log_moneyness"_a, "maturities"_a, "implied_vols"_a, "weights"_a);

  py::class_<YieldCurve>(m, "YieldCurve")
      .def(py::init<double>(), "flat_rate"_a)
      .def(py::init<std::vector<double>, std::vector<double>>(), "times"_a, "zero_rates"_a)
      .def("zero_rate", &YieldCurve::zero_rate)
      .def("discount", &YieldCurve::discount);

  using namespace pre::risk;
  py::class_<Shock>(m, "Shock")
      .def(py::init([](double s, double v, double vr, double r, double d) {
             return Shock{s, v, vr, r, d};
           }),
           "spot_return"_a = 0.0, "vol_shift"_a = 0.0, "vol_return"_a = 0.0, "rate_shift"_a = 0.0,
           "days"_a = 0.0);
  py::class_<RiskGreeks>(m, "RiskGreeks")
      .def_readonly("value", &RiskGreeks::value)
      .def_readonly("delta", &RiskGreeks::delta)
      .def_readonly("gamma", &RiskGreeks::gamma)
      .def_readonly("vega", &RiskGreeks::vega)
      .def_readonly("relative_vega", &RiskGreeks::relative_vega)
      .def_readonly("vanna", &RiskGreeks::vanna)
      .def_readonly("volga", &RiskGreeks::volga)
      .def_readonly("theta", &RiskGreeks::theta)
      .def_readonly("rho", &RiskGreeks::rho);
  py::class_<Portfolio>(m, "Portfolio")
      .def(py::init([](const std::vector<std::pair<VanillaOption, double>>& options, double shares,
                       double spot, double dividend, const YieldCurve& curve,
                       const VolSurface& surface, int tree_steps) {
             std::vector<Position> positions;
             for (const auto& [option, quantity] : options) positions.push_back({option, quantity});
             return Portfolio(std::move(positions), shares, {spot, dividend, curve, surface},
                              tree_steps);
           }),
           "options"_a, "shares"_a, "spot"_a, "dividend"_a, "curve"_a, "surface"_a,
           "tree_steps"_a = 400)
      .def("value", &Portfolio::value, "shock"_a = Shock{})
      .def("pnl", &Portfolio::pnl, "shock"_a)
      .def("greeks", &Portfolio::greeks)
      .def_static("explain", &Portfolio::explain, "greeks"_a, "spot"_a, "shock"_a,
                  "cross_terms"_a = true);
  py::class_<HedgingResult>(m, "HedgingResult")
      .def_readonly("mean", &HedgingResult::mean)
      .def_readonly("std_dev", &HedgingResult::std_dev)
      .def_readonly("std_error", &HedgingResult::std_error);
  m.def(
      "hedge_pnl",
      [](const std::vector<double>& path, const VanillaOption& o, const Market& k, double cost) {
        return hedge_pnl(path, o, k, cost);
      },
      "path"_a, "option"_a, "market"_a, "cost_rate"_a = 0.0);
  m.def(
      "simulate_hedging",
      [](const VanillaOption& o, const Market& k, int rebalances, double realized_vol, double drift,
         double cost_rate, std::size_t paths, std::uint64_t seed, unsigned threads) {
        return simulate_hedging(o, k,
                                {rebalances, realized_vol, drift, cost_rate, paths, seed, threads});
      },
      "option"_a, "market"_a, "rebalances"_a = 252, "realized_vol"_a = 0.2, "drift"_a = 0.05,
      "cost_rate"_a = 0.0, "paths"_a = 100'000, "seed"_a = 42, "threads"_a = 1,
      py::call_guard<py::gil_scoped_release>());
  m.def("value_at_risk", &value_at_risk, "pnl"_a, "level"_a);
  m.def("expected_shortfall", &expected_shortfall, "pnl"_a, "level"_a);

  py::class_<aad::BsSensitivities>(m, "BsSensitivities")
      .def_readonly("price", &aad::BsSensitivities::price)
      .def_readonly("delta", &aad::BsSensitivities::delta)
      .def_readonly("vega", &aad::BsSensitivities::vega)
      .def_readonly("rho", &aad::BsSensitivities::rho)
      .def_readonly("dividend_rho", &aad::BsSensitivities::dividend_rho)
      .def_readonly("theta", &aad::BsSensitivities::theta);
  m.def("aad_black_scholes", &aad::black_scholes, "option"_a, "market"_a);
}
