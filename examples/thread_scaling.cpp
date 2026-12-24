// Time of one Monte Carlo valuation against the number of threads, as CSV.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <limits>
#include <thread>

#include "pre/engines/monte_carlo.hpp"

int main() {
  using namespace pre;
  const Market m{100.0, 0.05, 0.01, 0.20};
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  const unsigned cores = std::max(1U, std::thread::hardware_concurrency());
  std::puts("threads,ms,price");
  for (unsigned threads = 1; threads <= cores; ++threads) {
    const McConfig c{.samples = 1'000'000, .control_variate = true, .threads = threads};
    double best = std::numeric_limits<double>::infinity(), price = 0.0;
    for (int i = 0; i < 7; ++i) {
      const auto start = std::chrono::steady_clock::now();
      price = mc_asian(o, m, 12, c).price;
      const std::chrono::duration<double, std::milli> ms = std::chrono::steady_clock::now() - start;
      best = std::min(best, ms.count());
    }
    std::printf("%u,%.1f,%.12f\n", threads, best, price);
  }
}
