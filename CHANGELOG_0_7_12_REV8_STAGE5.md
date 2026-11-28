# ORBIT LANG 0.7.12-dev — REV8 Stage 5

- Added `array_map(array, "function_name")` for callback-based element transformation.
- Added `array_filter(array, "predicate_name")` for callback-based filtering.
- Added runtime validation for callback existence, arity, and non-void return type.
- Added a one-million-element input limit and regression coverage.
- Preserved source arrays; callback functions execute through the normal interpreter call path.
- Callback result element typing remains `any` until function return-type inference is extended.
