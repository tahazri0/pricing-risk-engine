// Time to get every sensitivity of an Asian option, by AAD and by bumping, as the number of market
// inputs grows. Prints CSV. "price" is the time of one plain valuation.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>

#include "pre/aad/greeks.hpp"

namespace {

template <class F>
double best_ms(int repeats, F&& run) {
  double best = std::numeric_limits<double>::infinity();
  for (int i = 0; i < repeats; ++i) {
    const auto start = std::chrono::steady_clock::now();
    run();
    const std::chrono::duration<double, std::milli> elapsed =
        std::chrono::steady_clock::now() - start;
    best = std::min(best, elapsed.count());
  }
  return best;
}

}  // namespace

int main() {
  using namespace pre;
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  const aad::AsianMcConfig c{.paths = 20'000};
  std::puts("inputs,price_ms,aad_ms,bump_ms,max_difference");
  for (const std::size_t n : {1U, 2U, 4U, 8U, 16U, 32U, 64U}) {
    aad::TermStructureModel m{100.0, 0.01, {}, {}};
    for (std::size_t i = 0; i < n; ++i) {
      const double x = static_cast<double>(i) / static_cast<double>(n);
      m.rates.push_back(0.03 + 0.01 * x);
      m.vols.push_back(0.18 + 0.05 * x);
    }
    aad::AsianSensitivities a, b;
    double price = 0.0;
    const double t_price = best_ms(7, [&] { price += aad::asian_price(o, m, c); });
    const double t_aad = best_ms(7, [&] { a = aad::asian_aad(o, m, c); });
    const double t_bump = best_ms(1, [&] { b = aad::asian_bump(o, m, c); });
    double gap = std::max(std::abs(a.d_spot - b.d_spot), std::abs(a.d_dividend - b.d_dividend));
    for (std::size_t i = 0; i < n; ++i)
      gap = std::max(
          {gap, std::abs(a.d_rates[i] - b.d_rates[i]), std::abs(a.d_vols[i] - b.d_vols[i])});
    std::printf("%zu,%.3f,%.3f,%.3f,%.2e\n", 2 * n + 2, t_price, t_aad, t_bump, gap);
    if (!(price > 0.0)) return 1;  // keeps the timed valuations from being optimised away
  }
}
