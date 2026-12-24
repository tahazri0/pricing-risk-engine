#!/usr/bin/env bash
# Compiles the C++ library to WebAssembly. Needs Emscripten 3.1 or later.
# The output is committed, so that the site can be deployed without a C++ toolchain.
set -euo pipefail
cd "$(dirname "$0")/../.."
em++ -std=c++20 -O3 -msimd128 -fwasm-exceptions -DNDEBUG -Iinclude \
  $(find src -name '*.cpp' | sort) web/wasm/bindings.cpp \
  --bind -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,worker -sALLOW_MEMORY_GROWTH \
  -sFILESYSTEM=0 -o web/src/engine/pre.mjs
ls -l web/src/engine/pre.*
