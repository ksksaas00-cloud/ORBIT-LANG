# ORBIT OPTIMIZATION 0.1 — ORBIT LANG 0.7.12-dev REV4

REV4 adds practical array-capacity controls and optimized native-runtime build settings. It does not yet compile ORBIT source into native machine code and does not automatically rewrite or optimize arbitrary application logic. Use the profiler to find expensive code first, then apply data-structure and algorithm improvements.

## Array capacity API

| API | Return | Meaning |
|---|---:|---|
| `array_reserve(values, count)` | `int` | Ensure capacity is at least `count`; returns actual capacity |
| `array_capacity(values)` | `int` | Read current vector capacity |
| `array_shrink_to_fit(values)` | `int` | Request capacity reduction; returns actual capacity after the request |

`array_reserve` accepts integer capacities from 0 through 1,000,000. It can fail if memory is unavailable. `array_shrink_to_fit` is a request to the C++ allocator; the returned capacity is authoritative and may remain unchanged.

Use `array_reserve` when the approximate number of elements is known in advance, to reduce repeated reallocations. Use `array_shrink_to_fit` after a temporary large workload if retaining the old capacity is undesirable. `clear(array)` removes elements but intentionally retains capacity for reuse.

## Native runtime build optimization

CMake now defaults single-configuration builds to `Release` if no build type was specified. Developers can still request `Debug` explicitly.

Optional interprocedural/link-time optimization:

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DORBIT_ENABLE_IPO=ON
cmake --build build -j4
```

IPO/LTO is toolchain-dependent. CMake checks support and warns rather than failing the project if the toolchain does not support it.
