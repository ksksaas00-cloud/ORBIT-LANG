# Building and checking REV9.3

## MSYS2 UCRT64 (headless compiler/IR/backend validation)

```bash
cmake -S . -B build -DORBIT_BUILD_FULL_RUNTIME=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

## Quick checks

```bash
./build/orbitc run examples/olje_rev9_3.orb
./build/orbitc run-ir examples/olje_rev9_3.orb
./build/orbitc run-ir examples/ir_profiler_resources_rev9_3.orb
./build/orbitc ir examples/http_ir_contract_rev9_3.orb
./build/orbitc machine-ir examples/machine_calls_rev9_3.orb x86_64-windows-gnu
```

For the full SDL3 runtime, configure with `-DORBIT_BUILD_FULL_RUNTIME=ON` and an available SDL3 CMake package. The headless configuration intentionally links graphics stubs and does not validate live window rendering. HTTP execution is Windows-only and restricted to localhost services.
