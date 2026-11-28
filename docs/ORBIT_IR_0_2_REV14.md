# ORBIT IR 0.2 — REV14

REV14 builds on the verified IR representation introduced in REV12/REV13.
The current IR remains an explicit control-flow graph with typed values,
operands, basic blocks, instructions, and terminators.

## Optimizer 0.1

`orbit::ir::optimize(Module&, OptimizationReport&)` is a conservative,
transactional optimization entry point:

1. Verify the input module. Invalid input is rejected without mutation.
2. Propagate known scalar constants through dominated uses encountered by the
   current block traversal.
3. Fold integer and floating-point arithmetic when the operation is defined;
   integer overflow, integer division by zero, floating-point division by zero,
   and non-finite floating-point results are deliberately not folded.
4. Fold boolean and ordered/equality comparisons, boolean `not`, and string
   concatenation/comparisons.
5. Replace conditional branches with unconditional branches when the condition
   is a known boolean constant.
6. Remove unused pure value-producing instructions. Calls, stores, loads,
   branches, conditional branches, and returns are preserved.
7. Verify the candidate module again. If verification fails, the original
   module remains unchanged.

The report records folded instructions, simplified branches, removed
instructions, and verifier errors.

## Current limits

This is an initial optimizer, not a complete SSA optimizer. It does not yet
perform CFG reachability cleanup, dominator-tree construction, PHI insertion,
loop analysis, alias analysis, inlining, register allocation, or target-specific
optimization. Constant propagation follows the current function block order;
future IR revisions will introduce explicit data-flow and dominance analyses.

The optimizer does not execute IR and does not generate machine code. The
existing interpreter remains the runtime execution path in REV14.
