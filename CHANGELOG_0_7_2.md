# ORBIT LANG 0.7.2-dev

## Added
- Local-only HTTP runtime bridge for Windows: `http_get` and `http_post` via WinHTTP.
- JSON helpers `json_escape` and `json_get_string`.
- String/type helpers: `str`, `type_of`, `is_number`, `is_string`, `is_bool`, `is_empty`, `trim`, `reverse`, `index_of`, `repeat`.
- Numeric helpers: `clamp` and `random_float`.
- Lexer fix: escaped quote characters are now accepted inside string literals.
- File and utility built-ins: `file_exists`, `read_text`, `write_text`, `append_text`, `current_dir`, `sleep_ms`.
- ORBIT AI CONNECT sample application in `apps/OrbitAI` and `examples/ai_chat.orb`, using LM Studio local API.
- Terminal commands and aliases: `mkdir`/`md`, `touch`, `cat`/`type`, `copy`/`cp`, `move`/`mv`, `rm`/`del`, `tree`, `find`, `stat`, `date`, `time`, `history`, `about`, `cls`, `echo`, `ver`, `cwd`, `rmdir`, `search`.

## Safety and compatibility
- HTTP built-ins are restricted to loopback addresses.
- AI-generated text is not executed.
- Existing 0.7.1 syntax and application package format are preserved.
- Non-Windows builds report that the HTTP bridge is not implemented yet.
