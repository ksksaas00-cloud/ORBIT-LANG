# ORBIT IR Runtime — REV9.4.1

## Configurable instruction budget

The command-line runner accepts a positive per-execution instruction limit:

```bash
./build/orbitc run-ir app.orb --max-instructions 50000000
```

The default remains 1,000,000 instructions. This is a safety limit against runaway or non-terminating programs. Increasing it permits larger workloads but does not itself make execution faster.

When the budget is exceeded, the runtime reports both the configured limit and the attempted instruction count. The CLI also prints the final instruction count on failure.

The budget is global to the entire IR execution, including nested function calls and loop iterations. It is not a per-frame budget.
