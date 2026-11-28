# ORBIT LANG 0.7.14-dev REV1

- Added PHI instruction model, Builder API, textual dump, and CFG-edge verifier rules.
- Added typed external declarations and `call.external` signature verification.
- Added IR intrinsics and AST lowering for `print`, `array()`, array `push` / `pop`, scalar math functions, and numeric casts.
- Added `int_to_float` and `float_to_int` operations.
- Extended optimizer for safe scalar math/cast folding and identical-literal PHI folding; PHI inputs now count as uses.
- Preserved effectful intrinsic and external calls from dead-code elimination.
- Updated component versions: language 0.7.14-dev REV1, Terminal 0.5, IR 0.4, optimizer 0.2.

Limitations: no automatic alloca-to-SSA promotion yet; external declarations are verified but not linked; no IR execution or native backend.
