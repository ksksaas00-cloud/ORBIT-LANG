# ORBIT LANG 0.7.8-dev

## Audit and hardening
- Started the 0.7.8 foundation audit using the 0.7.7-dev source tree.
- Hardened ORBIT APP ENGINE entry validation: a lexically safe `.orb` entry must also resolve to a real file inside its package directory. Symlinks that point outside the package are rejected.
- Added an APP ENGINE regression test for symlink-based package escape (the test skips only when the host OS cannot create symlinks).
- Updated project, executable, terminal and HTTP user-agent version identifiers to 0.7.8.

## ORBIT INPUT audit
- Fixed multi-window edge-input loss: polling one window no longer clears another window's pending key or mouse presses.
- Added per-window `InputEdgeState` with queued edge events and a regression test covering two windows.

## Verification notes
- The existing positive language examples and integrated app examples pass the 0.7.7 syntax/semantic checker.
- The negative `examples/semantic_errors.orb` example correctly reports its intentional type mismatch.
- APP ENGINE standalone tests pass after the entry-path hardening.
- The isolated `InputEdgeState` regression scenario compiled with C++20 and passed.
- The complete updated CTest suite and live SDL multi-window behavior still require verification on Windows/MSYS2.
- Full SDL3 CMake configuration could not be completed in the audit environment because the pinned SDL3 FetchContent download did not finish. SDL graphics and live-window behavior therefore remain unverified here.

### ORBIT INPUT / Graphics audit follow-up

- Clear queued and current keyboard/mouse edge presses when a window loses keyboard focus, preventing stale press events from appearing after focus changes.
- Clear mouse edge presses when the pointer leaves a window without disturbing keyboard edge state.
- Add deterministic regression coverage for focus-loss cleanup.
- Make the legacy OG renderer and namespaced graphics runtime release only their own SDL video-subsystem initialization reference, so shutting down one does not tear down the other.
