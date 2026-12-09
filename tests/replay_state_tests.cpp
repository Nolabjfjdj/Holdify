#include "replay_driver.hpp"

#include <cassert>

int main() {
    using holdify::verification::ReplayState;
    using holdify::verification::isTerminalReplayState;

    assert(!isTerminalReplayState(ReplayState::Idle));
    assert(!isTerminalReplayState(ReplayState::Running));
    assert(isTerminalReplayState(ReplayState::TraceReady));
    assert(isTerminalReplayState(ReplayState::Died));
    assert(isTerminalReplayState(ReplayState::Failed));
    assert(isTerminalReplayState(ReplayState::Cancelled));
    assert(isTerminalReplayState(ReplayState::LevelChanged));
    return 0;
}
