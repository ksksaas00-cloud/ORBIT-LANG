# ORBIT LANG 0.7.12-dev — REV11

## Compiler foundation

- Added ORBIT IR 0.1 core types, values, operands, instructions, functions, basic blocks, module model, builder, verifier, and deterministic text dump.
- Added independent IR tests.
- IR remains separate from the existing interpreter; AST lowering and native code generation are not claimed in this revision.
- Hardened AST token matching for malformed token streams.

## Input and IDE

- Added `og_input.text_input(window)` with per-window UTF-8 event buffering (ORBIT INPUT 0.2).
- Added semantic signature and runtime dispatch for `og_input.text_input`.
- Upgraded ORBIT STUDIO to 0.2 with a basic editable line buffer, cursor movement, insertion/deletion, Enter/Tab, vertical/horizontal scrolling, Save, Reload, unsaved-state indicator, and bottom panel tabs. File switching/reload is blocked while edits are unsaved.

## Compatibility

- Existing `run`, module loading, and runtime execution paths are retained.
- The previous keyboard/mouse input functions remain unchanged.
