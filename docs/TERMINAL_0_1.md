# ORBIT TERMINAL 0.1

ORBIT TERMINAL is the command environment shipped with ORBIT LANG 0.7.6-dev. Start it by running `orbitc` without arguments or `orbitc shell`.

## Commands

- `help`, `version`, `clear`
- `pwd`, `dir` / `ls`, `cd <folder>`
- `new file <name>` — create or open the simple line editor
- `new project <name>` — create `main.orb`, `README.md`, `src/`, and `assets/`
- `edit <file>` — load a file into the editor and add lines
- `append <file>` — append lines to an existing file
- `run <file>`, `check <file>`, `tokens <file>`
- `eval <expression>` — evaluate one expression by wrapping it in a temporary `main`
- `exit` / `quit`

## Editor controls

Enter source code line by line. A line containing `.save` writes the file. `.cancel` exits without writing. `.clear` clears the current buffer so the file can be re-entered from scratch. This is a basic line editor, not a full-screen text editor.

## REPL limitation

`eval` is currently stateless: each expression runs in a fresh interpreter instance. A persistent environment with variables and function definitions surviving between prompts is a planned follow-up feature.


ORBIT TERMINAL 0.3 adds filesystem helpers, history, date/time, tree/find/stat, and the `ai` shortcut for the ORBIT AI `.orb` application.
