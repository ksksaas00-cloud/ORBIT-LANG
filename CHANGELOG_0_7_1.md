# ORBIT LANG 0.7.1-dev

## First development milestone

- Added ORBIT APP ENGINE 0.1 package discovery and manifest validation.
- Added the `app.oapp` package manifest (`format`, `name`, `version`, `entry`).
- Added ORBIT TERMINAL commands: `app create`, `app list`, `app info`, `app validate`, and `app run`.
- Applications are executed through the existing ORBIT LANG interpreter pipeline.
- Added SDL-independent tests for application package creation, discovery, validation, and unsafe entry rejection.
- Preserved the existing `.orb` language and ORBIT GRAPHICS 0.2 API.

## Current limitations

- App packages are directories under `apps/`; there is no installer or archive format yet.
- Apps currently run in-process through the interpreter.
- Independent processes, window management, app permissions, resource APIs, and background services are not implemented yet.
- The 0.7.1 parser and language improvements remain in development.
