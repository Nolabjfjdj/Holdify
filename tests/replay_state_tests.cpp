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

    using holdify::verification::isCompleteReplayTrace;
    assert(!isCompleteReplayTrace(0, 0, 0));
    assert(!isCompleteReplayTrace(2, 3, 2));
    assert(!isCompleteReplayTrace(3, 3, 2));
    assert(isCompleteReplayTrace(3, 3, 3));

    using holdify::verification::InputEdge;
    using holdify::verification::isValidReplayEdgeSequence;
    assert(!isValidReplayEdgeSequence({}));
    assert(isValidReplayEdgeSequence({{0, true}, {12, false}, {19, true}}));
    assert(!isValidReplayEdgeSequence({{-1, true}}));
    assert(!isValidReplayEdgeSequence({{4, true}, {4, false}}));
    assert(!isValidReplayEdgeSequence({{4, true}, {8, true}}));
    assert(!isValidReplayEdgeSequence({{4, false}}));
    return 0;
}
