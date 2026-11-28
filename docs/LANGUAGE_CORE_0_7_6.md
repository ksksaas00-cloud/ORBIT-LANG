# ORBIT LANG CORE 0.7.6-dev — Data Types

ORBIT LANG 0.7.6 adds first-class collection and user-defined data values.

## Arrays

Array literals use square brackets and zero-based indexing:

```orb
var values: array = [10, 20, 30];
print(values[0]);
values[1] = 25;
```

An array can contain values of different runtime types. Arrays are reference-backed values: assigning an array to another variable shares the same array object.

Built-ins:

- `array()` — create an empty array.
- `len(array)` — number of elements (also works with strings).
- `push(array, value)` — append and return the new length.
- `pop(array)` — remove and return the final element; errors on an empty array.
- `get(array, index)` — read an element.
- `set(array, index, value)` — replace an element and return `true`.
- `insert(array, index, value)` — insert before an index; index may equal the current length.
- `remove(array, index)` — remove and return an element.
- `has(array, index)` — test whether an index exists.
- `clear(array)` — remove all elements and return the previous length.
- `contains(array, value)` — test whether an array contains a value.
- `index_of(array, value)` — return the first matching index, or `-1`.

Indexes are integer-valued and bounds checked. Negative or out-of-range indexes produce runtime errors.

## Structures

Declare named fields with `struct`, then construct values with named initializers:

```orb
struct Vec2 {
    x: int,
    y: int
}

let point: Vec2 = Vec2 { x: 12, y: 24 };
print(point.x);
```

Every declared field is required exactly once. Unknown, duplicate, missing, or runtime type-incompatible fields are rejected. Fields can be read and assigned using dot notation. Nested structures are supported.

## Enumerations

Declare a finite set of named variants:

```orb
enum State { Idle, Running, Paused }
let current: State = State.Running;
if (current == State.Running) {
    print("running");
}
```

Enum values retain their enum type and variant. Equality compares enum type and variant.

## Runtime and type notes

- `type_of(value)` returns `array`, the declared structure name, or `enum` for these values.
- `print` and `str` format arrays, structures and enum values for diagnostics.
- Arrays and structures can be nested.
- Array element types are dynamic in 0.7.6; generic/static type parameters are not part of this release.
- Structure field types are checked when a structure value is constructed.
- This release does not yet include methods, inheritance, pattern matching, or tagged enum payloads.
