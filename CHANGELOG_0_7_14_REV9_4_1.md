# ORBIT LANG 0.7.14-dev REV9.4.1

## IR Instruction Budget Control

- Added `orbitc run-ir <file> --max-instructions N` for setting a per-execution positive instruction budget.
- Kept the default at 1,000,000 instructions as protection against runaway programs.
- Budget-exceeded diagnostics now include the configured limit and attempted instruction count.
- The CLI prints the IR instruction count when execution fails.
- Added a regression test for the configured instruction-budget failure path.

## Verification

- Debug `orbit_ir_runtime_tests` built and passed with assertions enabled.
- CLI smoke tests verified: a deliberately low budget fails with detailed diagnostics; a larger budget completes the OLJE example; zero is rejected.
- Headless build only: live SDL3 rendering and NovaWorld are not included in this archive and have not been re-tested here.
