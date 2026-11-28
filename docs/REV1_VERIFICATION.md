# ORBIT LANG 0.7.14-dev REV1 — Verification

## Automated results

- SDL-independent Debug CTest suite: **8/8 passed**.
- Release IR-focused CTest targets: **3/3 passed** (`orbit_ir_tests`, `orbit_ir_optimizer_tests`, `orbit_ir_lowering_tests`).
- AddressSanitizer + UndefinedBehaviorSanitizer IR core targets: **2/2 passed** (`orbit_ir_tests`, `orbit_ir_optimizer_tests`).
- Compiler warnings: the final incremental Debug build emitted no warnings.

## Added regression coverage

- PHI incoming edge validation and predecessor coverage.
- Typed external declaration and `call.external` signature validation.
- AST lowering for `print`, `array()`, `push`, `pop`, `sin`, `cos`, `floor`, and numeric casts.
- Optimizer folding for scalar math and identical-literal PHI values.
- Optimizer preservation of effectful `print`, `push`, and `pop` intrinsics.

## Environment limits

The full SDL3-linked `orbitc` executable was not built in this environment, and the GUI was not launched. Windows UCRT64 validation is pending. External calls are represented and verified, not linked or executed. PHI nodes are supported by the IR and verifier, but automatic alloca-to-SSA promotion is not implemented yet.
