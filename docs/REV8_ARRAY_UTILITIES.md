# ORBIT LANG REV8 — Stage 4: array search and sorting

## Goal

Add predictable standard-library operations that make collection handling in ORBIT applications and future IDE code shorter and clearer, while preserving the Stage 3 array element-type inference.

## `array_find(array, value) -> int`

Returns the zero-based index of the first matching element, or `-1` when no element matches. Numeric values compare by numeric value, so `2` matches `2.0`. Other values use the runtime's normal value equality. The source array is not modified.

## `array_sort(array) -> array`

Returns a sorted copy and leaves the source array unchanged. Supports arrays containing only numbers (ascending numeric order, including mixed `int`/`float`) or only strings (ascending bytewise UTF-8 order). Empty arrays are valid. Mixed or unsupported element types produce a runtime diagnostic instead of an arbitrary ordering.

## Stage 3 integration

`array_sort` preserves the statically inferred element type of its input. `array_find` has the static return type `int`. Runtime array representation and the behaviour of existing collection functions are unchanged.

## Verification

Regression coverage includes numeric sorting, string sorting, unchanged source arrays, first-match lookup, missing values (`-1`), rejection of mixed-type sorting, and static typing of `array_find`.


# Stage 5 — callback-based array transforms

## `array_map(array, "function_name") -> array`

Calls the named user function once for each element and returns a new array containing each callback result. The callback must exist, accept exactly one parameter, and return a value. The input array is not modified.

## `array_filter(array, "predicate_name") -> array`

Calls the named user function once for each element and returns a new array containing the original elements for which the callback result is truthy. The callback must exist, accept exactly one parameter, and return a value. The input array is not modified.

Callbacks are passed by their function name as a string because ORBIT LANG does not yet expose first-class function values or lambda expressions. Both operations are limited to one million input elements and use the interpreter's normal function-call depth and type checks. The result element type is conservatively `any` until callback return-type inference is added.

Example:

```orb
fn double_value(value: int) -> int { return value * 2; }
fn keep_even(value: int) -> bool { return value % 2 == 0; }

fn main() -> int {
    let values: array = [1, 2, 3, 4];
    print(join(array_map(values, "double_value"), ","));
    print(join(array_filter(values, "keep_even"), ","));
    return 0;
}
```
