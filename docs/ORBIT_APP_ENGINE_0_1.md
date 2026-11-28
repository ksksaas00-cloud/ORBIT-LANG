# ORBIT APP ENGINE 0.1

ORBIT APP ENGINE 0.1 is a separate C++ static-library component (`ORBIT::APP_ENGINE`) that introduces the first application package format and package manager API. It is integrated into ORBIT TERMINAL; application source code is executed by the ORBIT LANG interpreter.

## Package layout

```text
apps/
└── HelloOrbit/
    ├── app.oapp
    ├── main.orb
    └── assets/
```

## Manifest (`app.oapp`)

```ini
format=ORBIT_APP
name=HelloOrbit
version=0.1.0
entry=main.orb
```

Required keys are `format`, `name`, `version`, and `entry`. The format value must be `ORBIT_APP`. The entry must be a relative `.orb` path and cannot contain a `..` path component.

## ORBIT TERMINAL commands

```text
app create HelloOrbit
app list
app info HelloOrbit
app validate HelloOrbit
app run HelloOrbit
```

Applications are discovered in the `apps/` directory relative to the current working directory. `app run` validates the package and sends its entry file through the normal ORBIT LANG lexer, parser, semantic analyzer, and interpreter. This milestone does not yet provide independent processes, GUI window ownership, permissions, or background services; those belong to later engine milestones.
