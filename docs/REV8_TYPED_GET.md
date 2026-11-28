# ORBIT LANG REV8 — Stage 3: typed array element access

## Goal

Preserve the known element type when an array element is read. `get`, `pop`, and `remove` no longer have to degrade to `any` when the analyzer can determine the array's element type.

## Examples

```orbit
fn draw_id(value: int) {
    print(value);
}

fn main() -> int {
    let ids: array = [10, 20, 30];
    let first = get(ids, 0); // inferred as int
    draw_id(first);

    var dynamic_ids: array = array();
    push(dynamic_ids, 42);
    draw_id(get(dynamic_ids, 0)); // inferred as int after push
    return 0;
}
```

## Inference rules

- Array literals infer a common element type.
- `int` and `float` elements are unified as `float`.
- `split`, `read_lines`, and `list_dir` produce arrays of `string`.
- `array_slice`, `reverse`, and `array_concat` preserve or combine known element types.
- `push`, `insert`, `set`, and direct indexed assignment (`items[0] = value`) refine the element type of a known array variable.
- `get`, `pop`, and `remove` return the inferred element type.
- `for-in` uses the same element-type inference for arrays.
- If an array is empty, heterogeneous, or its element type cannot be established, the result remains `any`. This is intentional and avoids inventing a static type.

## Compatibility

- Runtime representation and behaviour of arrays are unchanged.
- `get(array, index)` still performs the same bounds check at runtime.
- Existing arrays and functions remain valid. `any` remains the fallback for dynamically typed or unknown arrays.
- No generic-array syntax or new runtime container is introduced in this stage.

## Verification coverage

- Typed reads from integer and string literals.
- Type mismatch detection when a known string element is passed to an `int` parameter.
- Element-type refinement after `push`, `insert`, and `set`.
- Element types from `split` and `array_concat`, including numeric promotion.
- Typed results from `pop` and `remove`.
