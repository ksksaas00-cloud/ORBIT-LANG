# ORBIT LANG 0.7.14-dev REV9.3

REV9.3 extends the independent IR Runtime, formalizes OLJE, and expands Machine IR call/ABI preparation.

## OLJE — ORBIT LANG JSON ENGINE

- Official JSON subsystem name: **OLJE**.
- New API prefix is `olje_`; old `json_escape` and `json_get_string` remain compatibility aliases.
- Added strict JSON parsing/validation/canonicalization, escaped strings and surrogate-pair handling, nested arrays/objects, scalar getters, array/object fragment getters, and top-level object set/remove.
- Added source Runtime and independent IR lowering/verifier/execution support for all OLJE calls.
- JSON data format and `.json` file extension are unchanged.

## IR Runtime

- Added `orbit.profiler.*` support to the IR interpreter.
- Added `orbit.resources.*` support to the IR interpreter, including asset counts, geometry counts, estimated bytes, warning threshold and warning state.
- Added typed IR lowering and execution for `http_get` and `http_post`, using the existing localhost-only HTTP policy and an 8 MiB response cap.
- Added direct OLJE parser tests for nesting, Unicode surrogate pairs, type checks and malformed JSON.
- Added a CTest parity suite comparing source `run` and `run-ir` for REV9.1, REV9.2 and OLJE regressions.

## Machine IR

- Added explicit Machine IR direct and declared external-call instructions with module-level signature verification.
- Calls participate in virtual-register liveness.
- Register allocation keeps values live across call sites in callee-saved registers or spills.
- Added scalar argument-frame planning for Microsoft x64 and System V AMD64, including stack arguments, shadow space and stack alignment.

## Verification and limits

- Headless CMake build (`ORBIT_BUILD_FULL_RUNTIME=OFF`) and CTest are required before release.
- HTTP execution is Windows-only in this build and restricted to localhost endpoints.
- IR profiler statement counts are executed IR instructions; loop counts are estimated from backward CFG edges.
- IR Resource Monitor estimates include Asset Engine allocations and optional graphics-device estimates, not the full process working set or GPU allocations.
- OLJE getters currently read top-level keys; parse/array/object results cross the language boundary as canonical JSON strings.
- Machine IR still does not emit machine code, COFF/ELF objects, PE/ELF executables, relocations, or linked binaries. The compiler is not self-hosted.
- Live SDL3 rendering is not validated by the headless build.

## Explicitly deferred

- Legacy process-global `og_*` 2D drawing API lowering; typed `og_window.*`, `og_input.*`, `og3d.*`, `og3d_asset.*` and current `gfx_*` aliases remain the supported IR graphics surface.
- Full imported-module graph composition and native structured JSON values.
- Live SDL3 rendering validation in a full Windows runtime build.
