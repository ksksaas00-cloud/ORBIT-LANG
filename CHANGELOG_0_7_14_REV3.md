# ORBIT LANG 0.7.14 DEV REV3 — Backend Foundation

## Added
- Explicit target descriptions for x86-64 Windows GNU, x86-64 Windows MSVC,
  and x86-64 Linux GNU.
- Microsoft x64 and System V AMD64 ABI metadata: argument/return registers,
  caller/callee-saved registers, stack alignment, shadow space, and red zone.
- Initial scalar data-layout contracts for bool, i64, f64, and pointers.
- Conservative backend-readiness verifier for the first scalar/control-flow IR subset.
- CLI commands `targets`, `target-info`, and `backend-check`.
- `examples/native_subset_rev3.orb` as a small end-to-end readiness fixture.
- SDL-free `orbitc` build when `ORBIT_BUILD_FULL_RUNTIME=OFF`, using graphics stubs.
- Dedicated backend target/readiness tests.

## Not implemented
- Target-independent Machine IR lowering.
- x86-64 instruction selection or machine-code encoding.
- Register allocation and stack-frame generation.
- COFF/ELF object writing, relocations, or linking.
- Native `.exe` generation.

## Validation in the development environment
- SDL-independent CMake build completed.
- CTest: 10/10 passed.
- CLI target listing and Windows ABI information were exercised.
- `backend-check examples/native_subset_rev3.orb x86_64-windows-gnu` returned
  READY for the REV3 scalar/control-flow contract. No machine code was emitted.
- Windows UCRT64 validation remains required from the project owner.
