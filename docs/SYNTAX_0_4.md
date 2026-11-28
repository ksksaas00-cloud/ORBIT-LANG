# ORBIT LANG 0.4 — Supported Syntax

## Program structure

```rust
import std.io;

fn main() -> int {
    print("Hello, ORBIT");
    return 0;
}
```

Imports are currently parsed but do not load modules.

## Variables

```rust
let immutable_value: int = 10;
let inferred_value = 20 + 5;
var mutable_value: int = 0;
mutable_value += 1;
```

`let` is immutable and `var` is mutable. Inferred types currently cover basic literals, variables, and common arithmetic expressions.

## Conditions

```rust
if (score >= 90) {
    print("A");
} else if (score >= 70) {
    print("B");
} else {
    print("Keep practicing");
}
```

## While loop

```rust
var count = 0;
while (count < 3) {
    print(count);
    count += 1;
}
```

## For loop

```rust
for (var i: int = 0; i < 5; i += 1) {
    print(i);
}
```

## Loop control

```rust
while (true) {
    if (ready) {
        break;
    }
    continue;
}
```

`break` and `continue` are valid only inside loops.

## Input and output

```rust
print("What's your name?");
let name = input();
print("Hello", name);
```

`input()` reads one complete line and returns a string.

## Operators

- Arithmetic: `+`, `-`, `*`, `/`, `%`
- Assignment: `=`, `+=`, `-=`, `*=`, `/=`
- Comparison: `==`, `!=`, `<`, `<=`, `>`, `>=`
- Logical: `&&`, `||`, `!`

Parentheses can group expressions. `&&` and `||` use short-circuit evaluation.

## Comments

```rust
// Single-line comment
/* Multi-line
   comment */
```
