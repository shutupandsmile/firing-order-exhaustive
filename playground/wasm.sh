# Builds engine.wasm with zig's clang (pip install ziglang). Engines from pack/ are included when that folder exists.
${PY:-python} -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O3 -s -fno-exceptions -DNOMINMAX -Wno-everything engine/web.cpp -o engine.wasm
