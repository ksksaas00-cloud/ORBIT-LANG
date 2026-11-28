# ORBIT LANG 0.2 — Current prototype rules

```orb
import std.io;

fn main() -> int {
    let name: string = "ORBIT LANG";
    var count: int = 1;
    print(name);
    count = 2;
    return 0;
}
```

- `let` declares an immutable local variable.
- `var` declares a mutable local variable.
- A type may be written after `:`. A basic type may be inferred from a literal initializer.
- Supported literal inference: integer → `int`, decimal → `float`, `true`/`false` → `bool`, quoted text → `string`.
- `int` initializers are accepted for `float` variables.
- A name may be declared only once in the same scope.
- A local name is visible in its own scope and nested scopes, but not outside its declaring scope.
- Parameters are immutable names in the function body scope.

The analyzer is a prototype over tokens, not a full AST-based type checker. It does not yet infer expression result types or validate every language construct.
