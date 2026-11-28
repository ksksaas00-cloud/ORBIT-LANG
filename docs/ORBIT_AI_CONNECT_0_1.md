# ORBIT AI CONNECT 0.1

A sample ORBIT application that talks to an LM Studio local server. The `.orb` program owns the chat loop, request construction, model selection, and conversation history. Native runtime functions provide a small local HTTP/JSON bridge.

## Setup

1. Start a model in LM Studio.
2. Start the local server on port `1234`.
3. From ORBIT TERMINAL, run `app validate OrbitAI` and then `app run OrbitAI` (or simply `ai`).
4. Copy the exact model `id` from the displayed `/v1/models` response and paste it into the app.
5. Type messages; use `/exit` to close the session.

The built-in HTTP client is restricted to `localhost`, `127.0.0.1`, and `::1`, and only supports plain local HTTP in this release. It does not send requests to remote hosts. Model output is displayed as text and is never executed as ORBIT code or shell commands.

## New runtime functions

- `http_get(url) -> string`
- `http_post(url, json_body) -> string`
- `json_escape(text) -> string`
- `json_get_string(json, key) -> string`
- `file_exists(path) -> bool`
- `read_text(path) -> string`
- `write_text(path, text) -> bool`
- `append_text(path, text) -> bool`
- `current_dir() -> string`
- `sleep_ms(milliseconds) -> int`

`json_get_string` is intentionally a small helper for simple API response fields, not a full general-purpose JSON parser.
