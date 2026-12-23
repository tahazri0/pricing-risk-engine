find_package(Python 3.10 REQUIRED COMPONENTS Interpreter Development.Module)
set(PYBIND11_FINDPYTHON ON)
FetchContent_Declare(pybind11
  GIT_REPOSITORY https://github.com/pybind/pybind11.git
  GIT_TAG v3.0.1
  GIT_SHALLOW TRUE
  SYSTEM)
FetchContent_MakeAvailable(pybind11)

pybind11_add_module(pre_python bindings.cpp)
set_target_properties(pre_python PROPERTIES OUTPUT_NAME pre)
target_link_libraries(pre_python PRIVATE pre::core)
