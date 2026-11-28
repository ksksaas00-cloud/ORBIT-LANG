# ORBIT LANG 0.7.14-dev REV9.4.2 — IR Profiling

## CLI

Run a program with opt-in profiling:

```sh
./build/orbitc run-ir examples/ir_profile_benchmark_rev9_4_2.orb --profile
```

`--profile` writes the profile to stderr so the program's normal stdout remains unchanged. It can be combined with `--max-instructions N` in either order.

## Collected data

- Total IR execution time in nanoseconds, displayed in milliseconds.
- Executed instruction count and average nanoseconds per executed instruction.
- Per-opcode execution counts, including PHI instructions.
- Per-function call count, executed instruction count, and inclusive elapsed time.

Function times are inclusive: time spent in a called function is also included in its caller's time. Do not sum function times to obtain total runtime.

## Overhead policy

Profiling is opt-in. With `collectProfile` disabled, per-opcode and per-function profile counters are not updated. The normal instruction budget and runtime semantics are unchanged. The execution timer is retained in the execution result for CLI diagnostics, but detailed counter collection is disabled by default.

## Benchmarking guidance

Use the same build type, machine, source program, and instruction budget for comparisons. Run each measurement multiple times and compare medians or means rather than relying on a single result. Profiling itself adds overhead; use unprofiled runs for final throughput comparisons and profiled runs to locate hotspots.
