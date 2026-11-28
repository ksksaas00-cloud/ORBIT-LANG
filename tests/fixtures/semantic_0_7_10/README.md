# Semantic Analyzer 0.7.10 regression fixtures

Run each fixture from the ORBIT TERMINAL with `check <path>`.

- `test_insert_struct.orb`: a two-field structure literal must remain one argument to `insert`.
- `test_struct_arg2.orb`: same regression in the original reproduction shape.
- `test_return_fn.orb`: checks `-> int` on an ordinary function and on `main`; `run` should print `1`.
- `test_return_main.orb`: checks `-> int` on `main` without structures or other expressions.

All four fixtures are expected to pass `check`.
