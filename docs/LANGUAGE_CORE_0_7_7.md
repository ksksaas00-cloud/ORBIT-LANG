# ORBIT LANG CORE 0.7.7

## Arrays

Arrays are dynamic and zero-indexed. Literals use square brackets; `array()` creates an empty array.

```orb
var values: array = [10, 20, 30];
values[1] = 25;
print(values[0]);
print(values[1]);
```

Nested reads and writes are supported, including `matrix[1][2]` and `matrix[1][2] = 99`.

| Function | Signature | Behavior |
|---|---|---|
| `array` | `array()` | Creates an empty array |
| `len` | `len(array)` | Returns the number of elements |
| `push` | `push(array, value)` | Appends a value and returns the new length |
| `pop` | `pop(array)` | Removes and returns the last value; errors on an empty array |
| `get` | `get(array, index)` | Returns the element at an index |
| `set` | `set(array, index, value)` | Replaces an element and returns `true` |
| `insert` | `insert(array, index, value)` | Inserts before an index; index may equal the array length; returns the new length |
| `remove` | `remove(array, index)` | Removes and returns the removed element |
| `has` | `has(array, index)` | Checks whether an index exists (not whether a value is present) |
| `has_index` | `has_index(array, index)` | Explicitly named alias for `has` |
| `clear` | `clear(array)` | Empties the array and returns its previous length |
| `contains` | `contains(array, value)` | Checks whether a value is present |
| `index_of` | `index_of(array, value)` | Returns the first matching index, or `-1` |
| `is_empty` | `is_empty(array)` | Checks whether the array has no elements |

Arrays may contain nested arrays and structures. Values are dynamically typed; the array itself is annotated as `array`.

## Structures

```orb
struct Item {
    id: int,
    name: string,
    active: bool
}

let item: Item = Item { id: 1, name: "Nova", active: true };
print(item.name);
item.active = false;
```

Structure fields are validated against their declared types. For deterministic debug output, `str` and `print` list fields alphabetically by field name; declaration and initialization order do not change that output order.

## Enumerations

```orb
enum Status {
    Ready,
    Working,
    Finished
}

let status: Status = Status.Working;
print(status == Status.Working);
print(type_of(status));
```

`type_of` returns the declared enum name (`"Status"`), matching the behavior for structures. `str` and `print` display enum values as `Status.Working`.

## Runtime validation

Array indexes are zero-based and bounds-checked. Invalid indexes, invalid struct fields, missing struct fields, duplicate fields, incompatible values, and unknown enum variants produce runtime diagnostics.
