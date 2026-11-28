# ORBIT LANG 0.7.14-dev REV4

## Backend foundation: Machine IR 0.1

- Added a target-tagged Machine IR with virtual registers, basic blocks, scalar immediates, arithmetic/comparison operations, branches, and returns.
- Added verified ORBIT IR -> Machine IR lowering for the initial scalar/control-flow subset.
- Added PHI elimination by inserting edge blocks and parallel-copy sequences. Parallel-copy cycles are broken with fresh virtual registers.
- Added a Machine IR verifier for register references/types, operand arity, branch targets, and block terminators.
- Added CFG-based block liveness analysis and conservative linear live intervals.
- Added target-aware linear-scan register allocation for integer/pointer/bool and floating-point virtual registers, including aligned spill slots, spill-area sizing, and callee-saved register tracking. The reported spill area is not yet a complete ABI stack frame.
- Added `orbitc machine-ir <file> <triple>` and `compiler machine-ir <file> <triple>`.
- Machine IR remains an intermediate representation. This revision does not emit x86-64 instructions, COFF/ELF object files, or executables.

## Array mutation lowering

- Added the `set(array, index, value)` core intrinsic to IR lowering.
- It validates array/index/value types and emits the existing typed `array.set` IR instruction.
- This is an IR-lowering capability; it does not claim native backend support for arrays or change the interpreter/runtime implementation.

## Tests

- Added Machine IR tests for scalar lowering, PHI elimination, critical-edge-safe edge splitting, live intervals, register pressure/spilling, and unsupported types.
- Added an IR-lowering regression test for `set(array, index, value)`.
