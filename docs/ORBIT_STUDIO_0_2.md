# ORBIT STUDIO 0.2

ORBIT STUDIO 0.2 is an editable source workspace written in ORBIT LANG.

## Launch

Run from the ORBIT LANG project root:

```powershell
.\build\orbitc.exe run apps/OrbitStudio/main.orb
```

## Implemented

- Explorer filters the `examples/` directory to `.orb` source files.
- Clicking a file loads it into the editor buffer.
- UTF-8 text input is accepted through `og_input.text_input`.
- Basic editing: character insertion, Backspace, Delete, Enter, Tab, Left/Right/Up/Down, Home/End, PageUp/PageDown.
- F9 / Save writes the buffer using `write_lines`; the tab/status indicate unsaved changes.
- F7 / Reload restores the on-disk version.
- The editor scroll follows the caret vertically and horizontally; clicking the editor places the caret.
- Switching files or reloading is blocked while there are unsaved changes, preventing accidental loss.
- The bottom panel has Terminal, Problems, and Output views.

## Current limits

This is an early editor, not yet a full IDE. There is no selection, undo/redo, syntax highlighting, diagnostic navigation, integrated process execution, or project-wide recursive Explorer. Run and Check display the exact command for use in the external project terminal; they do not spawn a child compiler process. Text rendering remains based on SDL debug text, so full Unicode glyph rendering is not guaranteed.

## Next steps

ORBIT TEXT, editor selection/undo, process capture, parser-backed diagnostics, and a language-service interface are future work.
