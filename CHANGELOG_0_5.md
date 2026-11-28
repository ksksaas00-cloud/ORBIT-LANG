# ORBIT LANG 0.5.0

## Added
- User-defined functions with typed parameters.
- Function return types and `return` values.
- Nested and recursive function calls.
- Forward function references.
- Runtime validation for argument types, return types, and missing return values.
- Function call-depth limit of 256.
- Semantic validation for unknown functions, argument counts, and basic argument types.
- Function runtime tests and `examples/functions.orb`.

## Preserved
- ORBIT 0.4 variables, arithmetic, conditions, loops, input, output, and logical operators.

## Not yet implemented
- Arrays, structs, enums, generics, classes, module loading, and native code generation.


# ORBIT LANG 0.5.1

## Fixed
- Duplicate function declarations are now diagnosed instead of silently replacing earlier signatures.
- Unsupported types (including `void` variables/parameters and `char` in this runtime) are rejected by semantic analysis.
- Straightforward return-value presence and return-type mismatches are checked before execution.
- Calls to `void` functions are rejected when used as expression values.
- Runtime errors inside a function no longer trigger a misleading secondary missing-brace diagnostic while unwinding the block.

## Tests
- Added regression tests for duplicate functions, unsupported types, invalid `void` use, return mismatches, and runtime error unwinding.
