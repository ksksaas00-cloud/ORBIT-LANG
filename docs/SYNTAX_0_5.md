# ORBIT LANG 0.5.1 — Functions

ORBIT LANG 0.5 adds user-defined function calls to the 0.4 runtime.

## Function declarations

```orb
fn add(a: int, b: int) -> int {
    return a + b;
}

fn announce(message: string) {
    print(message);
}
```

- Parameters use `name: type`.
- A return type is written after `->`.
- A function without `->` is treated as `void`.
- `return expression;` returns a value.
- `return;` exits a void function.
- Functions may call functions declared before or after them.
- Recursive calls are supported, with a runtime call-depth limit of 256.
- `main()` remains the program entry point and currently takes no parameters.

## Calling functions

```orb
fn multiply(a: int, b: int) -> int {
    return a * b;
}

fn main() -> int {
    let result: int = multiply(6, 7);
    print(result);
    return 0;
}
```

## Current limitations

- Supported parameter and return types are `int`, `float`, `bool`, and `string` (plus `void` for no return value).
- Function overloads are not supported.
- The semantic analyzer checks function existence, duplicate declarations, argument count, basic argument types, supported parameter/return types, straightforward return-type mismatches, and whether `return` has or omits a value as required. Runtime checks still enforce the declared return type and detect a missing return value on the executed path; full static return-path analysis is not implemented yet.
- `char` is reserved in the lexer/parser but is not a supported variable, parameter, or return type in this runtime version.
- Arrays, structs, enums, and native machine-code generation are not part of this incremental 0.5 build yet.
