#include "checkpoint_plan.hpp"

#include <cassert>
#include <vector>

int main() {
    using namespace holdify::verification;

    const std::vector<InputEdge> prefix{
        {0, true},
        {10, false}
    };

    holdify::solver::Checkpoint checkpoint;
    checkpoint.call = 7;
    checkpoint.index = 2;
    checkpoint.startTick = 15;
    checkpoint.endTick = 32;
    checkpoint.edges = {{19, 1}, {27, 0}, {32, 1}};

    const auto joined = buildCheckpointReplayPlan(prefix, checkpoint);
    assert(joined.ok);
    assert(joined.edges.size() == 5);
    assert(joined.edges[0].tick == 0 && joined.edges[0].pressed);
    assert(joined.edges[1].tick == 10 && !joined.edges[1].pressed);
    assert(joined.edges[2].tick == 19 && joined.edges[2].pressed);
    assert(joined.edges[3].tick == 27 && !joined.edges[3].pressed);
    assert(joined.edges[4].tick == 32 && joined.edges[4].pressed);

    auto invalid = checkpoint;
    invalid.endTick = 14;
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    invalid = checkpoint;
    invalid.startTick = -1;
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    invalid = checkpoint;
    invalid.edges.clear();
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    invalid = checkpoint;
    invalid.edges = {{19, 2}};
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    invalid = checkpoint;
    invalid.edges = {{-1, 1}, {27, 0}};
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    auto latencyAdjusted = checkpoint;
    latencyAdjusted.edges = {{14, 1}, {27, 0}};
    const auto latencySeam = buildCheckpointReplayPlan(prefix, latencyAdjusted);
    assert(latencySeam.ok);
    assert(latencySeam.edges[2].tick == 14 && latencySeam.edges[2].pressed);

    invalid = checkpoint;
    invalid.edges = {{19, 1}, {18, 0}};
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    invalid = checkpoint;
    invalid.edges = {{19, 0}, {27, 1}};
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    invalid = checkpoint;
    invalid.edges = {{10, 1}, {27, 0}};
    assert(!buildCheckpointReplayPlan(prefix, invalid).ok);

    const std::vector<InputEdge> overlappingPrefix{
        {0, true},
        {10, false},
        {16, true}
    };
    const auto truncatedPrefix = buildCheckpointReplayPlan(overlappingPrefix, checkpoint);
    assert(truncatedPrefix.ok);
    assert(truncatedPrefix.edges.size() == 5);

    const std::vector<InputEdge> heldPrefix{
        {0, true}
    };
    auto releaseCheckpoint = checkpoint;
    releaseCheckpoint.edges = {{15, 0}, {24, 1}};
    const auto heldAcrossAnchor = buildCheckpointReplayPlan(heldPrefix, releaseCheckpoint);
    assert(heldAcrossAnchor.ok);
    assert(heldAcrossAnchor.edges.size() == 3);
    assert(heldAcrossAnchor.edges[1].tick == 15 && !heldAcrossAnchor.edges[1].pressed);

    const auto standalone = buildCheckpointReplayPlan({}, checkpoint);
    assert(standalone.ok);
    assert(standalone.edges.size() == checkpoint.edges.size());

    return 0;
}
