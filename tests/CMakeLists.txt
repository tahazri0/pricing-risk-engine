FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
  GIT_SHALLOW TRUE
  SYSTEM)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(pre_tests
  test_math.cpp
  test_pricers.cpp
  test_implied_vol.cpp
  test_numerical_methods.cpp
  test_svi.cpp
  test_risk.cpp
  test_hedging.cpp
  test_heston.cpp
  test_aad.cpp)
target_link_libraries(pre_tests PRIVATE pre::core GTest::gtest_main)
pre_set_warnings(pre_tests)

include(GoogleTest)
gtest_discover_tests(pre_tests)
