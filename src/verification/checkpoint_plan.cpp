#include "checkpoint_plan.hpp"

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

    for (const auto& edge : verifiedPrefix) {
        if (edge.tick >= checkpoint.startTick) {
            result.error = "The verified prefix overlaps or extends beyond the checkpoint anchor.";
            return result;
        }
    }

    result.edges = verifiedPrefix;
    result.edges.reserve(verifiedPrefix.size() + checkpoint.edges.size());

    long long previousCheckpointTick = -1;
    for (const auto& edge : checkpoint.edges) {
        if (edge.second != 0 && edge.second != 1) {
            result.edges.clear();
            result.error = "The solver checkpoint contains an unsupported button mask.";
            return result;
        }
        if (edge.first < checkpoint.startTick || edge.first > checkpoint.endTick) {
            result.edges.clear();
            result.error = "The solver checkpoint contains an input outside its anchor-to-end tick range.";
            return result;
        }
        if (edge.first <= previousCheckpointTick) {
            result.edges.clear();
            result.error = "The solver checkpoint input edges are not strictly ordered.";
            return result;
        }
        previousCheckpointTick = edge.first;
        result.edges.push_back({edge.first, edge.second == 1});
    }

    if (!isValidInputSequence(result.edges)) {
        result.edges.clear();
        result.error = "The checkpoint cannot be joined to the verified prefix as a valid press/release sequence.";
        return result;
    }

    result.ok = true;
    return result;
}

}
