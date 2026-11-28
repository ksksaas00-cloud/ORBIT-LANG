# REV13 verification record

## Build and test scope

The compiler-core suite was configured without SDL3:

```sh
cmake -S . -B build-rev13 -DORBIT_BUILD_FULL_RUNTIME=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build-rev13 -j4
ctest --test-dir build-rev13 --output-on-failure
```

Result: **6/6 CTest targets passed**:

- `orbit_rev10_tests`
- `orbit_app_engine_tests`
- `orbit_asset_engine_tests`
- `orbit_ir_tests`
- `orbit_input_state_tests`
- `orbit_ir_lowering_tests`

The lowering target is compiled with `-Wall -Wextra -Wpedantic` (or
`/W4 /permissive-` on MSVC). The current lowering tests include calls, mutable
storage, string constants, unary logical not, branch mutation, `while` and
C-style `for` control flow, `loop`/`break`/`continue`, integer/string `match`,
short-circuit logical expressions, unique block naming, and a parser-to-lowering
integration test for `examples/ir_control_flow_rev13.orb`.

## Release

A separate Release configuration completed and reported **6/6 CTest targets
passed**.

## Sanitizers

A separate Debug build used AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
cmake -S . -B build-rev13-asan -DORBIT_BUILD_FULL_RUNTIME=OFF -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-rev13-asan -j4
ctest --test-dir build-rev13-asan --output-on-failure
```

Result: **6/6 CTest targets passed** under ASan/UBSan.

## Additional checks

- `src/main.cpp` and `src/terminal/terminal.cpp` pass a C++20 syntax-only
  compile with `-Wall -Wextra -Wpedantic`.
- Existing interpreter/runtime source files were not modified for execution
  semantics; `orbitc run` remains routed to the interpreter.
- `orbitc ir` still requires an end-to-end smoke test in the full SDL3-linked
  executable; the current environment built and tested the SDL-independent
  compiler core rather than launching that executable.

## Recheck for the completed REV13 package

The source archive was reconfigured and rebuilt in this work session after the
backend architecture document was added:

- Debug compiler-core build: passed; CTest **6/6**.
- Release compiler-core build: passed; CTest **6/6**.
- AddressSanitizer + UndefinedBehaviorSanitizer compiler-core build: passed;
  CTest **6/6**.

These are SDL-independent core results. They do not replace the Windows/MSYS2
full-runtime build or a graphical Studio launch.

## Environment limitations

The full SDL3-linked `orbitc` executable and graphical ORBIT STUDIO were not
built or launched in this environment. Therefore the new CLI command and Studio
revision label still require the user's Windows/MSYS2 UCRT64 build and smoke
test. The tests above verify the compiler/IR core, not SDL integration or GUI
behavior.
