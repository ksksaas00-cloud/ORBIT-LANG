# REV6 verification record

The following checks were run in the development container against the REV6 source:

- Core test executable: passed, including REV6 UTF-8/case/trim/classifier/search regressions.
- Core test executable under AddressSanitizer + UndefinedBehaviorSanitizer: passed.
- ORBIT APP ENGINE tests: passed.
- ORBIT ASSET ENGINE tests: passed.
- CLI `check` and `run` for `examples/strings_core_rev6.orb`: passed.
- CLI `check` and `run` for `examples/strings_collections_rev5.orb`: passed.
- CLI `version`: reports ORBIT LANG 0.7.12-dev and ORBIT LANG CORE 0.7.11.

The core tests and CLI were linked against a temporary no-render graphics stub because SDL3 was not installed in the container. A full CMake configure attempted to fetch the pinned SDL3 source but timed out. Therefore this record does not claim a real SDL3 graphics build or rendering test. The Windows/MSYS2 UCRT64 build and the user's existing graphics applications still need to be checked on the target machine.
