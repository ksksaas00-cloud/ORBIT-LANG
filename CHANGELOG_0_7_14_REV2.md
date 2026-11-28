# ORBIT LANG 0.7.14 DEV REV2 — SSA ENGINE foundation

## Added
- Public CFG analysis API: reachability, predecessor/successor lists, dominator sets, immediate dominators, dominator tree, and dominance frontiers.
- Conservative scalar `alloca` promotion for entry-block `i64`, `f64`, `bool`, and `string` slots.
- Cytron-style iterated dominance-frontier PHI placement.
- Dominator-tree SSA renaming, including loop-carried values and edge-specific PHI inputs.
- `orbitc ssa <file>` and `compiler ssa <file>` commands to inspect SSA-converted IR.
- Dedicated `orbit_ir_ssa_tests` covering diamond CFGs and loop-carried PHIs.

## Safety and scope
- Escaping pointers, unsupported pointee types, and non-entry allocas are left untouched.
- Promotion rejects paths that would read an uninitialized local rather than inventing an undefined value.
- The pass verifies the input and output IR and commits each transformed function only after verification.
- This revision does not yet implement a native backend, full general-purpose mem2reg for arbitrary pointer use, or automatic SSA conversion in every compiler pipeline. Use the explicit `ssa` command to inspect the current pass.

## Validation in the development environment
- `orbit_ir_ssa_tests`: passed (diamond and loop tests).
- Compiler-core CTest suite: 9/9 passed with `ORBIT_BUILD_FULL_RUNTIME=OFF`.
- Windows UCRT64 validation remains to be run by the project owner for this revision.
