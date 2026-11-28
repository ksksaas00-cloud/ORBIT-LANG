#include "orbit/input_state.hpp"

#include <cassert>

int main() {
    orbit::detail::InputEdgeState state;
    state.pressKeyNow(4);
    state.appendTextInput("hello");
    assert(state.keyPressed(4));
    assert(state.takeTextInput() == "hello");
    assert(state.takeTextInput().empty());

    state.queueKeyPress(5);
    state.queueTextInput("next");
    state.beginPoll();
    assert(state.keyPressed(5));
    assert(state.takeTextInput() == "next");

    state.appendTextInput("discard");
    state.queueTextInput("also discard");
    state.clearKeyboard();
    state.beginPoll();
    assert(state.takeTextInput().empty());
    assert(!state.keyPressed(5));
    return 0;
}
