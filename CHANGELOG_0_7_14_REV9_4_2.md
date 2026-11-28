# ORBIT LANG 0.7.14-dev REV9.4.2

## IR Profiler 0.2

- Added opt-in CLI profiling with `orbitc run-ir <file> --profile`.
- Added per-opcode execution counters, including PHI instructions.
- Added per-function call counts, executed instruction counts, and inclusive elapsed time.
- Added total elapsed time and average nanoseconds per executed IR instruction.
- Profile output is written to stderr to preserve program stdout.
- Added profiler regression coverage and a repeatable IR loop benchmark example.
- Added profiling and benchmark methodology documentation.

## Compatibility

- Existing `run-ir` behavior and default instruction budget remain unchanged.
- Detailed profile collection is opt-in and does not change IR semantics.
- `--profile` can be combined with `--max-instructions N`.

## Verification

- GNU C++ 14.2.0 Debug headless build: `orbitc` and `orbit_ir_runtime_tests` compiled successfully.
- IR runtime regression executable passed, including new opcode/function profiling assertions.
- CLI smoke test passed: benchmark program returned `49995000` and emitted profile data to stderr.
- Instruction-budget + profiling smoke test correctly stopped at the configured limit and still emitted a partial profile.
- Windows MSYS2 UCRT64 and SDL3-backed live graphics verification remain to be run on the target PC.
