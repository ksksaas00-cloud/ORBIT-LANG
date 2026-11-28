# ORBIT LANG REV9 — Module System

REV9 implements the first source-module loader for ORBIT LANG. It keeps the existing lexer, parser, semantic analyzer and interpreter pipeline: imported source files are tokenized and combined in dependency-first order, then validated and executed by the same compiler/runtime stages as the entry file.

## Syntax

```orbit
import helpers.text;

fn main() -> int {
    print(make_greeting("ORBIT"));
    return 0;
}
```

The module path is a dotted sequence of identifiers. Each dot maps to a directory separator. The resolver accepts these file layouts:

- `helpers/text.orb`
- `helpers/text/mod.orb`
- `helpers/text/main.orb`

## Search order

For each import, the loader searches:

1. The directory containing the importing file.
2. The project root (the entry file's directory; when the entry directory is `src/` or `source/`, its parent is used as the project root).
3. `modules/` under the project root.
4. `stdlib/` under the project root.

Imports are loaded once even when multiple modules depend on the same file. Dependencies are appended before the module that imports them. Cyclic imports, missing modules and graphs larger than 256 source modules are rejected.

## Standard imports

These existing standard imports are recognized as virtual modules and do not require source files:

- `std.io`
- `std.math`
- `std.string`
- `std.json`
- `std.net`
- `std.time`
- `std.system`

Their functions remain the existing runtime built-ins.

## Current model and limitations

- Imported declarations share one global declaration namespace.
- Functions, structures and enums from imported files are available to the entry file.
- Import declarations are top-level only.
- Namespace-qualified calls (`module.function`), aliases, selective imports, binary modules and package manifests are deferred to later revisions.
- Token source locations retain the originating file path, so syntax and semantic diagnostics can identify the imported file.

## Example

Run `orbitc run examples/module_demo/main.orb` from the project root.
