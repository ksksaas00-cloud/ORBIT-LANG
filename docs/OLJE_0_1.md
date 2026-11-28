# OLJE 0.1 — ORBIT LANG JSON ENGINE

OLJE is ORBIT LANG's JSON subsystem. JSON remains the data format and `.json` remains the file extension; `OLJE` is the engine name and all new public built-ins use the `olje_` prefix.

## API (REV9.3)

| Function | Result | Meaning |
|---|---|---|
| `olje_parse(json)` | `string` | Strictly parse and return canonical JSON text |
| `olje_valid(json)` | `bool` | Validate a JSON document |
| `olje_stringify(json)` | `string` | Validate and canonicalize JSON text |
| `olje_get_string(json, key)` | `string` | Read a top-level string property |
| `olje_get_number(json, key)` | `float` | Read a top-level number property |
| `olje_get_bool(json, key)` | `bool` | Read a top-level boolean property |
| `olje_get_array(json, key)` | `string` | Return a canonical JSON array fragment |
| `olje_get_object(json, key)` | `string` | Return a canonical JSON object fragment |
| `olje_set(json, key, json_value)` | `string` | Insert/replace a top-level object property; value is JSON text |
| `olje_remove(json, key)` | `string` | Remove a top-level object property |

The parser validates JSON grammar, rejects duplicate object keys, handles escaped strings and UTF-16 surrogate pairs, supports nested arrays/objects and all JSON scalar types, and emits compact canonical JSON. Property getters currently address top-level object keys. Array/object getters and parse results cross the language boundary as JSON strings in this revision; native structured JSON values are a later extension. `olje_set` and `olje_remove` require a top-level object.

Old `json_escape` and `json_get_string` built-ins remain for source compatibility. New code should use OLJE names; no new `json_` API is being added.
