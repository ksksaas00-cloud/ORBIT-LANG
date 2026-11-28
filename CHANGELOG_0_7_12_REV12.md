# ORBIT LANG 0.7.12-dev — REV12

REV12 is a stability and IR-preparation revision. The public language line remains `0.7.12-dev`; this revision does not introduce a new language version or syntax.

## IR 0.1 verifier hardening

- Added control-flow graph reachability and dominator analysis.
- Cross-block value references now require the defining block to dominate the use block. Same-block use-before-definition remains rejected.
- Documented the first basic block as the function entry block and the current no-PHI limitation.
- Rejects empty and duplicate basic-block names.
- Requires `const` instructions to carry literal constants rather than value references.
- Rejects branch targets attached to ordinary non-terminator instructions.
- Replaced opcode ordinal comparison classification with explicit comparison-opcode checks.
- Added validation for ordered comparisons and void comparisons.
- Added overflow guards for generated value and block IDs in `Builder`.
- Expanded IR regression tests for valid dominance, invalid cross-branch use, non-literal constants, stray branch targets, and exhausted Builder IDs.
- Added `ORBIT_BUILD_FULL_RUNTIME=OFF` to configure and run all five SDL-independent test targets without fetching or installing SDL3. The normal full-runtime build remains enabled by default.
- Added an explicit AST-to-IR preparation document that records current AST/semantic limitations and future lowering gates without claiming the pass exists.

## Version and compatibility

- CMake project version and CLI version metadata are aligned with ORBIT LANG `0.7.12-dev`.
- Revision metadata advances to `REV12`.
- No language grammar changes; existing interpreter, module loader, graphics, input, and ORBIT STUDIO behavior are retained.
- AST-to-IR lowering, IR execution, native code generation, PHI nodes, ownership analysis, and call-signature verification remain future work.

## Verification

See `docs/REV12_VERIFICATION.md` for the exact tests performed and environment limitations.
