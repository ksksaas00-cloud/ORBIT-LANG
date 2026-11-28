# ORBIT IR Runtime 0.1 — REV7 graphics extension

## Purpose

The IR runtime executes the verified `orbit::ir::Module` directly. It is a separate path from `orbit::Interpreter`; it does not parse source tokens or re-evaluate source syntax.

## Execution model

- The first basic block of a function is its entry block.
- Each invocation receives a fresh value map for its parameters and SSA values.
- `alloca` creates a shared runtime cell; `load` and `store` operate on that cell.
- Arrays and structures are reference-backed runtime aggregates so mutations are visible through aliases.
- Branch instructions transfer control to a block. The predecessor block is retained for PHI selection.
- PHI nodes at the beginning of a block are evaluated against the incoming predecessor edge before ordinary instructions execute.
- Calls create a new function frame and share the global instruction budget.

## Safety and diagnostics

- The module verifier runs before execution.
- The runtime enforces a configurable instruction budget and maximum call depth.
- Integer overflow, division by zero, invalid pointers, uninitialized loads, and out-of-range array/string access produce structured failures.
- Runtime failures preserve function, block, instruction index and source location where available.

## Implemented instructions

`const`, arithmetic and comparisons, `not`, `alloca`, `load`, `store`, `call`, array create/get/set, `length`, `string.get`, enum/struct create, field get/set, `phi`, intrinsic calls, numeric casts, native graphics window/input/3D instructions, branches, conditional branches and returns.

`call.external` remains intentionally unavailable until the runtime gains a typed host-function registry and platform ABI integration.

## Native graphics instructions

REV7 adds dedicated typed instructions for `og_window.*`, `og_input.*`, `og3d.*` and legacy `gfx_*` window calls. They execute through `GraphicsDevice`, a typed platform backend contract; they are not external calls and do not use dynamic host-function registration. See `docs/ORBIT_IR_GRAPHICS_0_1.md` for the source surface, verifier contract and current exclusions.

## Intrinsics

The runtime implements `print`, `to_string`, `write_text`, `push`, `pop`, and the math intrinsic set declared by the IR verifier. `print` uses the same space-separated, newline-terminated output convention as the source interpreter.

## CLI

`orbitc run-ir <file>` runs the `main` entry point after parsing, semantic analysis, lowering and IR verification. `orbitc run <file>` continues to use the existing source interpreter.

## Not yet covered

This is the first runtime foundation, not a claim of complete IR or language parity. The legacy global `og_init` / `og_*` drawing API, `og3d_asset.*`, a final ORBIT ownership/GC model, broader source lowering, native code generation, object emission and linking remain separate work.
