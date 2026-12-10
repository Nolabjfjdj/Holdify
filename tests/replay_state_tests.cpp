#include "replay_driver.hpp"

#include <cassert>
#include <limits>
#include <vector>

int main() {
    using namespace holdify::verification;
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
    const std::vector<InputEdge> edges{{0, true}, {12, false}, {19, true}};
    assert(!isValidReplayEdgeSequence({}));
    assert(isValidReplayEdgeSequence(edges));
    assert(!isValidReplayEdgeSequence({{-1, true}}));
    assert(!isValidReplayEdgeSequence({{4, true}, {4, false}}));
    assert(!isValidReplayEdgeSequence({{4, true}, {8, true}}));
    assert(!isValidReplayEdgeSequence({{4, false}}));

    const std::vector<ReplayTransition> matching{
        {0, 10.0f, 20.0f, true},
        {12, 11.0f, 21.0f, false},
        {19, 12.0f, 22.0f, true}
    };
    assert(isValidRecordedReplayTrace(edges, matching));
    assert(!isValidRecordedReplayTrace(edges, {}));

    auto wrongTick = matching;
    wrongTick[1].tick = 13;
    assert(!isValidRecordedReplayTrace(edges, wrongTick));

    auto wrongState = matching;
    wrongState[2].pressed = false;
    assert(!isValidRecordedReplayTrace(edges, wrongState));

    auto invalidPosition = matching;
    invalidPosition[0].x = std::numeric_limits<float>::quiet_NaN();
    assert(!isValidRecordedReplayTrace(edges, invalidPosition));

    invalidPosition = matching;
    invalidPosition[1].y = std::numeric_limits<float>::infinity();
    assert(!isValidRecordedReplayTrace(edges, invalidPosition));

    return 0;
}
