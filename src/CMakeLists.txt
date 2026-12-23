add_library(pre_core
  math/normal.cpp
  math/root_finding.cpp
  math/linear_algebra.cpp
  market/yield_curve.cpp
  engines/black_scholes.cpp
  engines/binomial.cpp
  vol/implied_vol.cpp
  engines/monte_carlo.cpp
  engines/pde.cpp
  vol/svi.cpp
  risk/portfolio.cpp
  risk/var.cpp
  aad/tape.cpp
  aad/greeks.cpp)
add_library(pre::core ALIAS pre_core)

target_include_directories(pre_core PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>)
target_compile_features(pre_core PUBLIC cxx_std_20)
pre_set_warnings(pre_core)
