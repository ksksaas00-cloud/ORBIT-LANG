# ORBIT IR Runtime — REV9.3 additions

- OLJE JSON built-ins are lowered, verified, and executed in the independent IR interpreter.
- `http_get` and `http_post` lower to typed intrinsic calls and execute through the ORBIT HTTP transport. The current transport is Windows/WinHTTP-only, restricted to `localhost`, `127.0.0.1`, or `::1`, uses finite timeouts, and caps responses at 8 MiB.
- Verified `ExternalCall` instructions can now be dispatched through an explicit host callback registry in `ExecutionOptions`; there is no ambient symbol lookup or automatic dynamic-library loading.
- `orbit.profiler.*` and `orbit.resources.*` are now available in the IR interpreter. IR `statements()` reports executed IR instructions, and loop iterations are estimated from backward CFG edges; these are IR diagnostics and are not numerically identical to source Runtime statement counts. IR resource estimates include Asset Engine allocations and graphics-device estimates; the default graphics interface reports zero unless a backend supplies metrics.
- A CTest parity suite compares source `run` and `run-ir` output for the REV9.1, REV9.2, and OLJE regression programs.

## Machine IR

Machine IR now represents direct and declared external calls, validates call signatures across the module, includes calls in liveness, and protects values live across calls by restricting allocation to callee-saved registers or spills. `planCallFrame` describes argument placement, stack arguments, Windows x64 shadow space, and target stack alignment for supported scalar arguments.

This remains machine-code preparation, not native code generation. There is no assembler, COFF/ELF writer, PE/ELF executable writer, relocation/linker, or self-hosted compiler in REV9.3.

## Remaining parity work

This revision does not yet lower the legacy process-global `og_*` drawing API family into IR. The typed `og_window.*`, `og_input.*`, `og3d.*`, `og3d_asset.*`, and the existing `gfx_*` aliases remain the supported IR graphics surface. Full imported-module graph composition and full Unicode/JSON value integration are also not introduced here. Live SDL3 rendering still needs a full-runtime Windows test.

## REV9.4 — configurable instruction budget

The command-line IR runner accepts an explicit positive instruction limit:

```bash
./build/orbitc run-ir app.orb --max-instructions 50000000
```

The default remains 1,000,000 instructions to retain protection against runaway programs. When the limit is reached, the runtime reports the configured limit and the number of instructions attempted; the CLI also prints the executed count. Raising the budget does not optimize execution and may allow a non-terminating program to run longer.
