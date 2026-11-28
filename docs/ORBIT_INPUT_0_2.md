# ORBIT INPUT 0.2

ORBIT INPUT 0.2 adds event-based UTF-8 text input for applications that edit text.

## API

`og_input.text_input(window) -> string`

The function returns the UTF-8 text-input events accumulated for the specified window since its most recent `og_window.poll(window)` call. Reading the value consumes the current buffer, so applications should call it once per frame and retain the returned string if needed.

The graphics runtime starts SDL text input when a window is created and stops it when the window is closed or the runtime shuts down. Text events received while another ORBIT window is being polled are queued for the owning window's next poll.

Existing keyboard and mouse functions remain unchanged. Key-down events are still edge-triggered and auto-repeat is ignored.

## Limits

This revision does not yet expose IME composition/pre-edit text, clipboard operations, key modifiers, key-release events, or mouse-wheel input. Text rendering still uses the existing SDL debug-text primitive and is not a full Unicode font renderer.
