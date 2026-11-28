# ORBIT LANG 0.7.8 — Foundation Audit

This document records the first audit pass against the 0.7.7-dev source tree. It distinguishes verified checks from items that still need testing or design work.

## Scope inspected

- Core pipeline: Lexer, Parser, Semantic Analyzer and Interpreter.
- ORBIT TERMINAL command dispatch and version reporting.
- ORBIT APP ENGINE manifest parsing, package discovery, creation and entry validation.
- ORBIT GRAPHICS runtime and ORBIT INPUT event handling.
- CMake build configuration, examples, documentation and existing tests.

## Fixed in 0.7.8-dev

### APP ENGINE package boundary validation

The previous validator rejected absolute paths and lexical `..` segments, but a package could still contain a symbolic link such as `linked.orb` pointing to a file outside the package. The validator followed that link and accepted the external file.

The validator now canonicalizes both the package directory and the resolved entry file, then checks that the entry remains beneath the package directory. A regression test covers an external-file symlink when the host supports creating symlinks.

### ORBIT INPUT multi-window edge-state preservation

The first audit found that polling any one window cleared the edge-triggered key and mouse sets for every window. This could discard events already collected for another window.

The runtime now advances only the polled window's edge state. Events for other windows are queued in their own `InputEdgeState` and transferred when that window is polled. A regression test covers key and mouse presses across two windows and verifies that polling one window does not erase the other's state.

## Audit observations requiring follow-up

### Build configuration

- CMake always requires SDL3. If no SDL3 package is installed, configuration fetches SDL3 from the network.
- This makes a fully offline or core-only build unavailable through the current top-level CMake configuration.
- The first audit attempt could not finish the pinned SDL3 download in this environment. The Windows/MSYS2 build remains a required user-side verification.

### Multi-window input polling

- The cross-window edge-state clearing bug is fixed in this audit pass.
- A deterministic `InputEdgeState` regression test is included in `tests/tests.cpp`.
- Window focus loss now clears both current and queued keyboard/mouse edge presses; mouse-leave clears mouse edge presses only. Regression coverage verifies that queued presses cannot leak across a focus change and that mouse-leave does not erase keyboard state.
- A live SDL multi-window test is still required to verify actual OS event routing and focus behavior.

### Graphics verification

- SDL3-backed window creation, rendering, keyboard focus, mouse state and close events require a real SDL3 runtime test.
- The legacy `og` renderer and namespaced `GraphicsRuntime` previously both called process-wide `SDL_Quit()`. Shutting down either subsystem could therefore invalidate the other subsystem's live windows. Both now acquire/release only the SDL video subsystem with `SDL_InitSubSystem` / `SDL_QuitSubSystem`, and the legacy renderer releases only a subsystem reference it actually acquired.
- The 3D renderer intentionally has no near-plane clipping, depth buffer, filled meshes or lighting in this release line; these are documented limitations rather than regressions.

### Semantic analysis

- The syntax documentation still states that full static return-path analysis is not implemented. Runtime checks remain necessary for missing return values on executed paths.
- This is a known limitation to retain in the 0.7.9 semantic review unless the audit finds a more urgent issue.

## Checks performed in this audit pass

- The 16 positive examples and 2 application entry files passed the available 0.7.7 syntax/semantic checker; the separate `orbit_survivor.orb` game file also passed.
- `examples/semantic_errors.orb` produced its expected intentional type-mismatch diagnostic.
- The isolated `InputEdgeState` regression scenario compiled with C++20 and passed in this environment.
- The user's Windows/MSYS2 build reported both CTest targets passing (2/2) before this latest input-state change; the complete suite must be rerun against this updated archive.
- Full SDL3 CMake configuration and live graphics execution were not completed in this environment.

## Remaining 0.7.8 work

- Run the full Windows/MSYS2 build and CTest suite with the new multi-window input regression test.
- Run a live SDL multi-window test for key/mouse edge events, focus changes and close requests.
- Verify the focus-loss cleanup against real SDL3 events on Windows.
- Verify legacy `og_*` and `og_window.*` windows can coexist and be shut down independently on Windows.
- Audit runtime error paths, object/resource lifetime and file operations.
- Review terminal command edge cases and APP ENGINE manifest validation.
- Add regression coverage for every confirmed issue.
- Run a clean MSYS2 UCRT64 build and full `ctest` on the target Windows environment.
