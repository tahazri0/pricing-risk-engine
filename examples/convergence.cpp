// Prices one European call with every engine and prints errors against the closed form, as CSV.
#include <cmath>
#include <cstdio>

#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/engines/monte_carlo.hpp"
#include "pre/engines/pde.hpp"

int main() {
  using namespace pre;
  const Market m{100.0, 0.05, 0.0, 0.20};
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  const double exact = black_scholes_price(o, m);

  std::puts("method,size,price,error");
  const auto row = [](const char* method, std::size_t size, double price, double error) {
    std::printf("%s,%zu,%.10f,%.3e\n", method, size, price, error);
  };
  row("closed_form", 1, exact, 0.0);
  for (int n = 10; n <= 2560; n *= 2) {
    const double p = binomial_price(o, m, n);
    row("tree", static_cast<std::size_t>(n), p, std::abs(p - exact));
  }
  for (int n = 20; n <= 2560; n *= 2) {
    const double p = pde_price(o, m, {n, n}).price;
    row("pde", static_cast<std::size_t>(n), p, std::abs(p - exact));
  }
  // For Monte Carlo the standard error is reported: a single realised error is itself random.
  for (std::size_t n = 1'000; n <= 4'096'000; n *= 4) {
    const McResult plain = mc_european(o, m, {.samples = n});
    row("mc_plain", n, plain.price, plain.std_error);
    const McResult both =
        mc_european(o, m, {.samples = n / 2, .antithetic = true, .control_variate = true});
    row("mc_reduced", n, both.price, both.std_error);
  }
}
