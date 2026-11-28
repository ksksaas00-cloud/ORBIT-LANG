# Building REV9.4.1

## MSYS2 UCRT64

```bash
cmake -S . -B build -DORBIT_BUILD_FULL_RUNTIME=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

## Run with a larger instruction budget

```bash
./build/orbitc run-ir examples/olje_rev9_3.orb --max-instructions 50000000
```

The default remains 1,000,000. The override is per invocation.

## Full graphics runtime (for OG-3D / NovaWorld)

If SDL3 is already available to CMake, configure the full runtime instead:

```bash
cmake -S . -B build-full -DORBIT_BUILD_FULL_RUNTIME=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-full -j2
./build-full/orbitc run-ir path/to/main.orb --max-instructions 50000000
```

When SDL3 is not installed, CMake uses the pinned SDL3 FetchContent dependency. The `ORBIT_BUILD_FULL_RUNTIME=OFF` configuration uses graphics stubs and cannot validate a live 3D window.
