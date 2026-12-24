#include <benchmark/benchmark.h>

#include "pre/aad/greeks.hpp"
#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/engines/heston.hpp"
#include "pre/engines/monte_carlo.hpp"
#include "pre/engines/pde.hpp"
#include "pre/vol/implied_vol.hpp"

namespace {

using namespace pre;

const Market kMarket{100.0, 0.05, 0.01, 0.20};
const VanillaOption kCall{OptionType::Call, Exercise::European, 105.0, 1.0};
const VanillaOption kPut{OptionType::Put, Exercise::American, 105.0, 1.0};

void BM_BlackScholesPrice(benchmark::State& state) {
  for (auto _ : state) benchmark::DoNotOptimize(black_scholes_price(kCall, kMarket));
}
BENCHMARK(BM_BlackScholesPrice);

void BM_BlackScholesGreeks(benchmark::State& state) {
  for (auto _ : state) benchmark::DoNotOptimize(black_scholes_greeks(kCall, kMarket));
}
BENCHMARK(BM_BlackScholesGreeks);

void BM_BlackScholesAad(benchmark::State& state) {
  for (auto _ : state) benchmark::DoNotOptimize(aad::black_scholes(kCall, kMarket));
}
BENCHMARK(BM_BlackScholesAad);

void BM_ImpliedVolEuropean(benchmark::State& state) {
  const double price = black_scholes_price(kCall, kMarket);
  for (auto _ : state) benchmark::DoNotOptimize(implied_vol(price, kCall, kMarket));
}
BENCHMARK(BM_ImpliedVolEuropean);

void BM_ImpliedVolAmerican(benchmark::State& state) {
  const double price = binomial_price(kPut, kMarket, 201);
  for (auto _ : state) benchmark::DoNotOptimize(implied_vol(price, kPut, kMarket));
}
BENCHMARK(BM_ImpliedVolAmerican)->Unit(benchmark::kMicrosecond);

void BM_AmericanTree(benchmark::State& state) {
  const auto steps = static_cast<int>(state.range(0));
  for (auto _ : state) benchmark::DoNotOptimize(binomial_price(kPut, kMarket, steps));
}
BENCHMARK(BM_AmericanTree)->Arg(200)->Arg(1000)->Unit(benchmark::kMicrosecond);

void BM_AmericanPde(benchmark::State& state) {
  const auto n = static_cast<int>(state.range(0));
  for (auto _ : state) benchmark::DoNotOptimize(pde_price(kPut, kMarket, {n, n}));
}
BENCHMARK(BM_AmericanPde)->Arg(200)->Arg(400)->Unit(benchmark::kMicrosecond);

void BM_MonteCarloEuropean(benchmark::State& state) {
  for (auto _ : state) benchmark::DoNotOptimize(mc_european(kCall, kMarket, {.samples = 100'000}));
}
BENCHMARK(BM_MonteCarloEuropean)->Unit(benchmark::kMillisecond);

void BM_HestonPrice(benchmark::State& state) {
  const HestonParams p{0.04, 1.5, 0.05, 0.6, -0.7};
  for (auto _ : state) benchmark::DoNotOptimize(heston_price(kCall, kMarket, p));
}
BENCHMARK(BM_HestonPrice)->Unit(benchmark::kMicrosecond);

}  // namespace
