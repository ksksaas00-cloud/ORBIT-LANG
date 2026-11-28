# REV5 example verification levels

Commands below describe the expected compiler stage. They do not imply that an example is executable as native machine code.

| Example | Interpreter (`run`) | ORBIT IR (`ir`) | SSA (`ssa`) | Machine IR (`machine-ir`) |
|---|---:|---:|---:|---:|
| `examples/rev5_struct_array_ir.orb` | Yes | Yes | Not guaranteed (aggregate/array values are outside scalar promotion) | No (arrays, intrinsics and calls are not supported there) |
| `examples/ir_control_flow_rev13.orb` | Yes | Yes | Yes, where scalar allocas are eligible | Depends on the scalar subset |
| `examples/backend/machine_ir_diamond_rev4.orb` | N/A | Yes | Yes | Yes (REV4 diamond fixture) |
| `examples/ir/array_set_builtin_rev4.orb` | Yes | Yes | Not a Machine IR fixture | No |
| `examples/rev5_empty_array_error.orb` | Interpreter may retain an unknown element type | Expected diagnostic failure in `ir` | Not applicable | Not applicable |

Example commands (run from the repository root):

```sh
./build/orbitc run examples/rev5_struct_array_ir.orb
./build/orbitc ir examples/rev5_struct_array_ir.orb
./build/orbitc ir examples/rev5_empty_array_error.orb
./build/orbitc machine-ir examples/backend/machine_ir_diamond_rev4.orb x86_64-windows-gnu
```

`rev5_struct_array_ir.orb` demonstrates struct field array-type inference, `set`, `for-in`, `get`, `to_string`, and `write_text`. `write_text` runs through the interpreter; its IR form is currently only a typed intrinsic representation and is not executable by an IR interpreter or Machine IR backend.
