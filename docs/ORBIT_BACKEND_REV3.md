# ORBIT LANG 0.7.14 DEV REV3 — Native Backend Foundation

REV3 introduces the first executable backend-facing target model. It does not
emit assembly, machine code, object files, or executables.

## Target descriptions

Explicit target triples:

- `x86_64-windows-gnu` — x86-64, Windows, PE/COFF, Microsoft x64 ABI.
- `x86_64-windows-msvc` — x86-64, Windows, PE/COFF, Microsoft x64 ABI.
- `x86_64-linux-gnu` — x86-64, Linux, ELF, System V AMD64 ABI.

Each description records pointer size/alignment, stack alignment, Windows shadow
space, System V red-zone size, argument/return register classes, caller/callee
saved register sets, and object-file extension. Windows GNU and MSVC use the
same platform x64 calling convention; their toolchain/linker integration remains
a separate concern.

The current primitive layout contract is `bool = 1 byte`, `i64 = 8 bytes`,
`f64 = 8 bytes`, and pointer = 8 bytes for the supported x86-64 targets. String,
array, aggregate, enum, and `any` layouts remain intentionally unspecified until
the runtime representation and aggregate ABI are frozen.

## Backend readiness contract

`checkReadiness` verifies the module and accepts only the current first-pass
scalar/control-flow subset:

- scalar constants (`bool`, `i64`, `f64`);
- integer/floating arithmetic represented by the current IR arithmetic opcodes;
- comparisons and boolean not;
- verified PHI nodes;
- branches, conditional branches, and returns.

It rejects calls, intrinsics, memory operations that remain after SSA, pointers,
strings, arrays, structs, enums, external declarations, and other operations
that do not yet have machine lowering. This is deliberately conservative.

The `backend-check` command performs AST-to-IR lowering, eligible alloca-to-SSA
promotion, optimization, IR verification, and readiness checking for an explicit
target. A `READY` result means only that the module fits this REV3 contract. It
does not mean native code can be emitted.

## CLI

```text
orbitc targets
orbitc target-info x86_64-windows-gnu
orbitc backend-check examples/native_subset_rev3.orb x86_64-windows-gnu
```

## Next implementation milestone

REV4 should introduce the target-independent Machine IR and lower this accepted
scalar/control-flow subset into virtual registers and machine basic blocks.
Then implement liveness, register allocation, stack-frame layout, x86-64
instruction selection, and COFF object emission. The system linker is a later,
separate stage. No LLVM dependency is required.
