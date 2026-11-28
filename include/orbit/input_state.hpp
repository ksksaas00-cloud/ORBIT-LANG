#pragma once

#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace orbit::detail {

// Per-window edge-triggered input state. Events received while another window
// is being polled are queued until this window's next poll() call.
class InputEdgeState {
public:
    void beginPoll() {
        pressedKeys_.clear();
        pressedMouseButtons_.clear();
        pressedKeys_.swap(pendingKeys_);
        pressedMouseButtons_.swap(pendingMouseButtons_);
        pendingKeys_.clear();
        pendingMouseButtons_.clear();
        textInput_.clear();
        textInput_.swap(pendingTextInput_);
        pendingTextInput_.clear();
    }

    void pressKeyNow(int scancode) { pressedKeys_.insert(scancode); }
    void pressMouseButtonNow(int button) { pressedMouseButtons_.insert(button); }
    void queueKeyPress(int scancode) { pendingKeys_.insert(scancode); }
    void queueMousePress(int button) { pendingMouseButtons_.insert(button); }
    void appendTextInput(std::string_view text) { textInput_.append(text); }
    void queueTextInput(std::string_view text) { pendingTextInput_.append(text); }
    std::string takeTextInput() { return std::exchange(textInput_, {}); }

    // Focus loss invalidates both current and queued edge events. Otherwise a
    // press received just before focus changed could be reported after focus
    // returns, even though the user is no longer holding that input.
    void clearKeyboard() {
        pressedKeys_.clear();
        pendingKeys_.clear();
        textInput_.clear();
        pendingTextInput_.clear();
    }

    void clearMouse() {
        pressedMouseButtons_.clear();
        pendingMouseButtons_.clear();
    }

    void clearAll() {
        clearKeyboard();
        clearMouse();
    }

    bool keyPressed(int scancode) const { return pressedKeys_.contains(scancode); }
    bool mousePressed(int button) const { return pressedMouseButtons_.contains(button); }

private:
    std::unordered_set<int> pressedKeys_;
    std::unordered_set<int> pressedMouseButtons_;
    std::unordered_set<int> pendingKeys_;
    std::unordered_set<int> pendingMouseButtons_;
    std::string textInput_;
    std::string pendingTextInput_;
};

} // namespace orbit::detail
