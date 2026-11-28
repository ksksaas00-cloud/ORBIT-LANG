# ORBIT PROFILER 0.1 — ORBIT LANG 0.7.12-dev REV4

The profiler is interpreter-local. Each `Interpreter` instance starts with fresh counters.

## API

All calls take zero arguments:

| API | Return | Meaning |
|---|---:|---|
| `orbit.profiler.statements()` | `int` | Executed language statements |
| `orbit.profiler.function_calls()` | `int` | User-defined function calls, including `main`; built-ins are excluded |
| `orbit.profiler.loop_iterations()` | `int` | Executed `while`, `loop` and `for` body iterations |
| `orbit.profiler.max_call_depth()` | `int` | Maximum simultaneous user-function call depth |
| `orbit.profiler.elapsed_ms()` | `int` | Milliseconds since program start or last profiler reset |
| `orbit.profiler.reset()` | `int` | Reset counters and restart elapsed-time measurement |
| `orbit.profiler.report()` | `int` | Print a profiler summary to program output |

Counters are diagnostic estimates of interpreter work. They do not count native instructions, built-in calls, skipped branches, or time spent by the operating system separately.

## Example

```orb
fn work(value: int) -> int {
    return value * 2;
}

fn main() -> int {
    var total: int = 0;
    for (var i: int = 0; i < 100; i += 1) {
        total += work(i);
    }

    print("total:", total);
    orbit.profiler.report();
    return 0;
}
```
