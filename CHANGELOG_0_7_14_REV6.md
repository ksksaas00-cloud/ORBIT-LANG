# ORBIT LANG 0.7.14-dev REV6

## ORBIT IR Runtime foundation

REV6 introduces an independent interpreter for verified ORBIT IR and exposes it through `orbitc run-ir <file>`.

### Runtime coverage

- CFG execution with unconditional and conditional branches.
- Edge-selected PHI evaluation at basic-block entry.
- Integer and floating-point arithmetic, comparisons, logical negation and checked integer overflow/division errors.
- Function calls with independent local value maps and bounded call depth.
- `alloca`, `load` and `store` using runtime cells; uninitialized loads are diagnosed.
- Arrays, indexed reads/writes, `push`, `pop`, and length.
- UTF-8 code-point string length and indexed reads.
- Struct construction, field reads and field mutation.
- Enum construction and scalar/math intrinsics.
- `print`, scalar `to_string`, `write_text`, and numeric casts.
- A configurable instruction budget and structured runtime failure information.

The runtime verifies the complete module before execution. The existing source interpreter and `orbitc run` path remain unchanged.

### CLI

```text
orbitc run-ir <file>
```

The command lowers the source file to ORBIT IR, verifies it, then executes the IR entry function `main`. It does not invoke the old source Interpreter.

### Current limitations

- `call.external` is verified by IR but execution currently reports an explicit error because no host-function registry/ABI bridge exists.
- The source-to-IR lowering subset is still narrower than the full source language; unsupported source constructs remain lowering diagnostics.
- The runtime is an IR interpreter, not native compilation. Machine IR still does not emit assembly, COFF/ELF objects, or `.exe` files.
- The runtime currently uses managed C++ storage for arrays, structs and pointer cells; this is not yet the final ORBIT memory-management model.
- File writes through `write_text` follow the requested path and return `false` if the file cannot be opened or written.

### Verification

- Added direct IR runtime tests for arithmetic, CFG/PHI selection, arrays, function calls, memory cells, and runtime bounds errors.
- SDL-independent CMake build completed with GCC 14.2.0.
- All 12 CTest targets passed in the Linux core build.
- Source-level smoke execution verified function calls, array `for-in`, accumulation and multi-argument `print` through `orbitc run-ir`.
- Windows MSYS2 UCRT64 verification remains required before treating this revision as release-verified.
