#include "checkpoint_plan.hpp"

#include <algorithm>

namespace holdify::verification {
namespace {

bool isValidInputSequence(const std::vector<InputEdge>& edges) {
    if (edges.empty()) {
        return false;
    }

    long long previousTick = -1;
    bool previousPressed = false;
    for (const auto& edge : edges) {
        if (edge.tick < 0 || edge.tick <= previousTick ||
            edge.pressed == previousPressed) {
            return false;
        }
        previousTick = edge.tick;
        previousPressed = edge.pressed;
    }
    return true;
}

}

CheckpointPlanResult buildCheckpointReplayPlan(
    const std::vector<InputEdge>& verifiedPrefix,
    const solver::Checkpoint& checkpoint
) {
    CheckpointPlanResult result;

    if (checkpoint.startTick < 0 || checkpoint.endTick < checkpoint.startTick) {
        result.error = "The solver checkpoint has an invalid tick range.";
        return result;
    }

    if (checkpoint.edges.empty()) {
        result.error = "The solver checkpoint contains no physical input edges.";
        return result;
    }

    if (!verifiedPrefix.empty() && !isValidInputSequence(verifiedPrefix)) {
        result.error = "The previously verified input prefix is invalid.";
        return result;
    }

    result.edges.reserve(verifiedPrefix.size() + checkpoint.edges.size());
    for (const auto& edge : verifiedPrefix) {
        if (edge.tick < checkpoint.startTick) {
            result.edges.push_back(edge);
        }
    }

    for (const auto& edge : checkpoint.edges) {
        if (edge.second != 0 && edge.second != 1) {
            result.edges.clear();
            result.error = "The solver checkpoint contains an unsupported button mask.";
            return result;
        }
        if (edge.first < 0 || edge.first > checkpoint.endTick) {
            result.edges.clear();
            result.error = "The solver checkpoint contains an input outside its valid tick range.";
            return result;
        }
        result.edges.push_back({edge.first, edge.second == 1});
    }

    // gdsolver converts input latency before publishing checkpoint edges. The first
    // checkpoint edge may therefore precede t0; sort the seam exactly as its in-game
    // checkpoint flight does instead of rejecting a valid latency-adjusted transition.
    std::stable_sort(
        result.edges.begin(),
        result.edges.end(),
        [](const InputEdge& left, const InputEdge& right) {
            return left.tick < right.tick;
        }
    );

    if (!isValidInputSequence(result.edges)) {
        result.edges.clear();
        result.error = "The checkpoint cannot be joined to the verified prefix as a valid press/release sequence.";
        return result;
    }

    result.ok = true;
    return result;
}

}
