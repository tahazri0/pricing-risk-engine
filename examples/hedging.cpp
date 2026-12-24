// Sells a one-year call, hedges it, and prints the distribution of the final P&L as CSV:
// against the hedging frequency, against the vol really observed, and with transaction costs.
#include "pre/risk/hedging.hpp"

#include <algorithm>
#include <cstdio>
#include <thread>

int main() {
  using namespace pre;
  const Market m{100.0, 0.05, 0.0, 0.20};
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  risk::HedgingConfig base;
  base.threads = std::max(1U, std::thread::hardware_concurrency());

  std::puts("experiment,x,mean,std_dev,std_error");
  const auto row = [&](const char* name, double x, const risk::HedgingConfig& c) {
    const auto r = simulate_hedging(o, m, c);
    std::printf("%s,%g,%.4f,%.4f,%.4f\n", name, x, r.mean, r.std_dev, r.std_error);
  };
  for (const int n : {1, 4, 12, 52, 252, 1008}) {
    risk::HedgingConfig c = base;
    c.rebalances = n;
    row("frequency", n, c);
    c.cost_rate = 0.0005;
    row("frequency_with_costs", n, c);
  }
  for (const double vol : {0.10, 0.15, 0.20, 0.25, 0.30}) {
    risk::HedgingConfig c = base;
    c.realized_vol = vol;
    row("realized_vol", vol, c);
  }
  for (const double drift : {-0.15, 0.05, 0.25}) {
    risk::HedgingConfig c = base;
    c.drift = drift;
    row("drift", drift, c);
  }
}
