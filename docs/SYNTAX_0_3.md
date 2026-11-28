# ORBIT LANG 0.3 — Executable subset

## Example

```orb
import std.io;

fn main() -> int {
    let name: string = "ORBIT LANG";
    var version: int = 3;

    print("================================");
    print("       WELCOME TO ORBIT");
    print("================================");
    print("Language: " + name);
    print("Version:", version);
    print("2 + 3 * 4 =", 2 + 3 * 4);
    return 0;
}
```

Run it:

```bash
./build/orbitc.exe run examples/welcome.orb
```

## Supported in the runtime prototype

- `fn main() -> int { ... }`
- `let name: string = "text";`
- `var count: int = 10;`
- `print(expression);`
- `print(expression1, expression2, ...);`
- assignments to `var`
- integer and floating-point arithmetic: `+ - * / %`
- string concatenation with `+`
- `true` and `false`
- parentheses and unary minus
- `return expression;`

`import` statements are currently skipped by the runtime. They do not load a real standard library yet.

## Not implemented yet

Native machine-code generation, arbitrary user-defined function calls, conditionals, loops, arrays, structs, and a complete AST.
