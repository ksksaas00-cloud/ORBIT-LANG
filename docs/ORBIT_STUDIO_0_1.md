# ORBIT STUDIO 0.1 — first IDE shell

ORBIT STUDIO is an application written in ORBIT LANG. The first build uses the existing ORBIT APP ENGINE window API, ORBIT INPUT polling, ORBIT UI widgets, and REV7 filesystem functions.

## Launch

From the ORBIT LANG project root:

```sh
./build/orbitc run apps/OrbitStudio/main.orb
```

On Windows MSYS2 UCRT64:

```sh
./build/orbitc.exe run apps/OrbitStudio/main.orb
```

## Implemented in ORBIT LANG

- Dark desktop IDE layout with application bar, activity rail, Explorer, source preview, terminal panel, and status bar.
- Explorer reads `examples/` from disk and lists `.orb` files.
- Clicking a source file loads its contents with `read_lines` and displays up to 25 lines.
- Reload action refreshes the selected file from disk.
- Run and Check actions show the exact compiler commands for the selected source file.
- Terminal panel can be toggled with its toolbar button or F8.
- F5 / F6 / F7 shortcuts mirror Run / Check / Reload; Up and Down adjust the Explorer list offset.

## Current platform limits

ORBIT STUDIO 0.1 is a functional shell and read-only source browser, not yet a full editor. ORBIT INPUT 0.1 does not expose text-input/IME events, key release events, clipboard access, or mouse-wheel events. The REV10 text primitive uses SDL's fixed 8x8 debug font, is ASCII-oriented, and does not wrap. The current interpreter also has no safe process-spawn API, so Run and Check show commands rather than launching a second compiler process from the GUI.

## Next implementation targets

1. ORBIT INPUT 0.2: text input, IME composition, key modifiers, wheel and clipboard.
2. ORBIT TEXT 0.1: font selection, Unicode glyphs, text measurement, wrapping, clipping and scrollable text layout.
3. ORBIT EDITOR 0.1: editable buffer, cursor, selection, undo/redo, save and dirty-state tracking.
4. ORBIT PROCESS 0.1: safe process launch and captured stdout/stderr for the integrated terminal.
5. ORBIT LANGUAGE SERVER API: diagnostics and AST requests exposed in a stable machine-readable protocol.
