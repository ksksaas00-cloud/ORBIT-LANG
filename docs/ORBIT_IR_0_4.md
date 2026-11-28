# ORBIT IR 0.4 — DEV REV1–REV2

ORBIT IR 0.4 begins the 0.7.14 IR architecture work. It remains independent of LLVM.

## DEV REV1
- Explicit `phi` nodes with predecessor-associated incoming values.
- PHI verification for leading placement, unique and complete CFG predecessor coverage, incoming type equality, and edge dominance.
- Typed external declarations in `Module::externalFunctions` and `call.external` verification.
- `intrinsic.call` for `print`, scalar math, and array `push` / `pop`.
- Numeric `int_to_float` and `float_to_int` instructions.
- AST lowering for `print`, `array()`, `push`, `pop`, common math functions, and numeric casts.
- Optimizer folding for casts, scalar math, and PHIs whose incoming values are the same literal.
- PHI incoming values participate in use counts; effectful intrinsics and external calls are not removed as pure operations.

## Current intrinsic contracts
- `print(...) -> void`, variadic.
- `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `log`, `log10`, `exp`, `sqrt`, `abs`, `degrees`, `radians`: one numeric argument, `f64` result.
- `floor`, `ceil`, `round`: one numeric argument, `i64` result.
- `pow`, `min`, `max`, `atan2`, `hypot`: two numeric arguments of matching numeric types, `f64` result.
- `push(array, value) -> i64`; `pop(array) -> element` (or `any` for `array<any>`).
- `array() -> array<any>`.

External calls require a typed module declaration. DEV REV1 verifies their signatures but does not link symbols or implement a platform ABI.

## DEV REV2 — SSA promotion
- CFG reachability, predecessor/successor lists, dominators, immediate dominators, dominator tree, and dominance frontiers.
- Conservative promotion of safe entry-block scalar allocas (`i64`, `f64`, `bool`, `string`) into SSA values.
- Iterated dominance-frontier PHI placement and dominator-tree renaming, including loop-carried values.
- Escaping pointers and unsupported allocas are left in memory form; possibly uninitialized reads are rejected.
- `orbitc ssa <file>` exposes the transformation as a separate inspection command.

## Limitations
General pointer/alias-aware memory SSA, aggregate promotion, IR execution, ABI call lowering, object emission, and native code generation remain future work. The REV2 scalar pass does not automatically rewrite every memory operation or every source-language type.

## Tests
Configure the SDL-independent suite with `cmake -S . -B build -DORBIT_BUILD_FULL_RUNTIME=OFF -DCMAKE_BUILD_TYPE=Debug`, then build and run CTest.
