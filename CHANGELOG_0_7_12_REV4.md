# ORBIT LANG 0.7.12-dev — REV4

## Runtime profiler 0.1

- Added per-interpreter counters for executed statements, user function calls, loop iterations and maximum call depth.
- Added elapsed runtime measurement and reset/report APIs.
- Added regression coverage for profiler counters and report output.

## Resource monitor 0.1

- Added counts for loaded assets, instances, mesh vertices, triangles and live graphics windows.
- Added estimated memory accounting for interpreter values, asset-engine allocations and CPU-side 3D frame buffers.
- Added a per-application soft memory-warning threshold, queryable and configurable from ORBIT source; setting it to zero disables the warning.
- Memory values are explicitly estimates and do not include SDL/GPU allocations or all native process overhead.

## Optimization 0.1

- Added `array_reserve`, `array_capacity` and `array_shrink_to_fit` to reduce avoidable array reallocations and release excess capacity when possible.
- Added a 1,000,000 element upper bound for explicit array reserve requests and graceful allocation-failure diagnostics.
- Added Release as the default single-configuration CMake build when no build type is selected.
- Added optional toolchain-checked IPO/LTO through `ORBIT_ENABLE_IPO`.
- Kept `assert()`-based regression checks enabled in Release test targets so optimized builds do not silently disable test assertions.

## Runtime safety and audit fixes

- Prevented direct and indirect array/structure reference cycles through array push, insert, set and nested container assignment. Such cycles could otherwise retain shared ownership indefinitely and make recursive value formatting unsafe.
- Added checked integer conversion for resource handles, array indices, window dimensions and graphics color channels; fractional, non-finite and out-of-range values now produce runtime diagnostics instead of unsafe casts.
- Added signed integer overflow checks for addition, subtraction, multiplication, division, modulo and unary negation; guarded `abs`, `floor`, `ceil`, `round` and `to_int` conversion boundaries.
- Extended semantic checking to recognise complete multi-part namespace calls such as `orbit.profiler.report()` and validate their argument counts.

## Tests

- Added tests for array capacity controls, profiler metrics, resource estimates, invalid capacity values and cycle rejection.
- Existing app-relative working-directory integration test remains in the suite.
