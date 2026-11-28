# ORBIT LANG 0.7.12-dev — REV8 Stage 6: Stability

Stage 6 starts from the latest Stage 5 source and preserves its language/runtime architecture.

## Fixes
- Propagate interpreter execution failure from `orbitc run <file>` to a non-zero process exit code.
- Propagate interpreter execution failure from ORBIT TERMINAL `run <file>` and `app run <id>` instead of reporting success after a failed interpreter run.
- Propagate interpreter execution failure from the shared source execution path used by terminal expression evaluation.

## Validation notes
- Full CMake build requires SDL3. The current validation environment does not have an installed SDL3 package and the pinned SDL3 FetchContent download did not complete, so a full graphics-linked build cannot be claimed here.
- SDL-independent app/asset engine tests and source-level regression checks are run separately where possible.
