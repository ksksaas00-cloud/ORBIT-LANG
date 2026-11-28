# ORBIT IR 0.3 — REV14.2

REV14.2 extends the typed IR with module-level structure and enumeration metadata.

## Type definitions

A module carries ordered struct fields and enum variants. Struct values use `struct.create`; field reads use `field.get`; field mutation uses `field.set`. The verifier resolves every field operation against the module's declared structure and checks the field type. Enum values are constructed with `enum.create` and a validated variant symbol.

## Strings and for-in

`string.get` takes a string and an i64 code-point index and returns a one-code-point string. For-in lowering accepts arrays and strings. String loops use `length` and `string.get`, where string length is defined as the number of UTF-8 code points, matching the interpreter's iteration contract rather than counting bytes.

## Optimizer

The optimizer may remove unused pure `string.get`, `enum.create`, `struct.create`, and `field.get` results. `field.set` is a side effect and is preserved.

## Scope

The IR is verified and dumpable. There is still no IR interpreter or native backend in this revision. Enum associated payloads and enum-pattern `match` lowering remain future work.
