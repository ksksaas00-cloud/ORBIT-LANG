# ORBIT Backend Architecture — REV13 design contract

Status: architecture contract. REV3 implements the initial target/ABI descriptions and a conservative readiness checker, but does **not** emit machine code, object files, executables, or link native programs. This document describes the intended stage boundaries; implemented status is recorded in `docs/ORBIT_BACKEND_REV3.md`.

## 1. Compiler pipeline

```text
source files
  -> lexer / parser
  -> semantic analysis + resolved typed AST
  -> AST-to-IR lowering
  -> verified ORBIT IR
  -> IR canonicalization / optimization
  -> target-independent machine lowering
  -> target instruction selection
  -> register allocation + frame layout
  -> object writer + relocations
  -> system linker
  -> native executable
```

The interpreter remains a separate execution path. `orbitc run` must not silently
switch to IR or native execution. A future explicit build command will select a
target and report unsupported IR operations rather than generating approximate
code.

## 2. Layer ownership and boundaries

### Frontend

Owns source syntax, source locations, name resolution, type checking, imports,
and user-facing diagnostics. The backend must not parse source text, resolve
source identifiers, or infer source types from token spelling.

### ORBIT IR

Owns typed operations, control-flow graph, function signatures, constants,
explicit memory operations, and source locations. IR verification is a mandatory
boundary: no backend pass may consume a module that failed verification.

Before the IR is considered stable, it needs explicit contracts for:

- integer widths and signedness, floating-point behavior, and conversions;
- aggregate layout and value semantics;
- pointer/address-space semantics and memory alignment;
- call effects, external declarations, and global data;
- debug/source-location metadata and deterministic serialization;
- PHI/block arguments or an equally explicit SSA merge model.

### Target-independent machine layer

Converts verified IR into a smaller machine-oriented operation set. It owns
legalization, instruction constraints, virtual registers, calling-convention
lowering, and stack-slot requests. It must not contain x86-64-specific register
names or Windows-only assumptions.

### Target backend

Owns target instruction selection, physical register descriptions, register
allocation, prologue/epilogue generation, stack alignment, relocations, and object
format details. Target-specific code is isolated behind a stable target interface.

### Link stage

Owns object ordering, symbol resolution, import libraries/system libraries,
subsystem selection, entry-point policy, and executable production. Object
emission and linking are separate stages so `.obj`/`.o` output can be tested
independently.

## 3. Initial target policy

The first native target should be **x86-64 Windows** because the primary
development/test environment is Windows + MSYS2 UCRT64. The initial ABI target
is the platform's x64 Windows ABI (Microsoft x64 calling convention), with PE/COFF
object output. The linker should initially be an external system linker from the
selected toolchain; ORBIT should own code generation and object emission, not
reimplement the platform linker prematurely.

The next target should be x86-64 Linux using the System V AMD64 ABI and ELF. ARM64
is a later architecture, not a promise for the first native release.

Target identity must be explicit and must include at least architecture, operating
system, object format, ABI/calling convention, and data layout. Host defaults may
be convenient, but builds must be reproducible when the target is specified.

## 4. ABI and data layout requirements

An ABI description must define:

- integer, floating-point, pointer, and aggregate sizes/alignments;
- argument and return-value classification;
- caller-saved and callee-saved registers;
- stack growth direction, required alignment, and shadow/home space where
  applicable;
- variadic-call policy;
- symbol decoration/mangling and external symbol naming;
- unwind/exception metadata policy;
- object relocation types and TLS/global-data conventions.

These facts belong to target descriptions, not scattered conditionals in the
frontend or IR builder. The compiler must reject an ABI feature it cannot lower.

## 5. Code-generation pass order

The planned order is:

1. verify input IR;
2. normalize/canonicalize IR and validate supported operation set;
3. lower aggregates, address calculations, and ABI-level calls;
4. select target instructions and create virtual registers;
5. compute live intervals and allocate physical registers/spill slots;
6. lay out stack frames and emit prologue/epilogue;
7. encode instructions and produce relocations/symbol tables;
8. write object file and validate it with external inspection tools;
9. invoke the selected linker and verify the produced executable.

Optimization must preserve defined language behavior. Debug builds should retain
source locations and support a low-optimization mode before aggressive passes are
introduced.

## 6. Error and compatibility policy

- Every stage returns structured diagnostics; no silent fallback to a different
  target or ABI.
- Unsupported IR opcodes/types fail before machine emission.
- The interpreter remains the semantic reference while IR execution/native
  parity tests are being developed.
- Existing `.oapp`, runtime, graphics, and module-loading behavior is outside the
  backend's ownership and must remain regression-tested.
- No mandatory LLVM dependency is introduced. A future optional external tool
  may be used for validation, but the ORBIT IR and backend interfaces remain
  project-owned.

## 7. Milestones

- **REV13:** first checked AST-to-IR subset; this architecture contract.
- **REV14:** richer typed AST/semantic annotations, complete IR semantics for the
  supported language subset, SSA merge design, and IR optimizer foundations.
- **0.7.14 DEV REV3:** initial x86-64 target descriptions, Windows/Linux ABI
  metadata, primitive data-layout contract, and scalar backend-readiness checks.
- **Next REV:** introduce target-independent Machine IR and lower the accepted
  scalar/control-flow subset into virtual registers and machine basic blocks.
- **Following revisions:** liveness, register allocation, stack-frame layout,
  x86-64 instruction selection, COFF object emission, relocations, and external
  linker integration. Only after those stages are tested may native `.exe`
  generation be advertised.

The intended future command is `orbitc build main.orb -o main.exe`. It is a
roadmap target, not a REV13 command.
