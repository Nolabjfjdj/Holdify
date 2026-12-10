#pragma once

#include "input_plan.hpp"
#include "../conversion/hold_auto.hpp"

#include <cstddef>
#include <string>
#include <vector>

class GJBaseGameLayer;
class PlayLayer;

namespace holdify::verification {

enum class ReplayState {
    Idle,
    Running,
    TraceReady,
    Died,
    Failed,
    Cancelled,
    LevelChanged
};

constexpr bool isValidReplayEdgeSequence(const std::vector<InputEdge>& edges) {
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

constexpr bool isCompleteReplayTrace(std::size_t nextEdge, std::size_t edgeCount, std::size_t recordedCount) {
    return edgeCount > 0 && nextEdge == edgeCount && recordedCount == edgeCount;
}

constexpr bool isTerminalReplayState(ReplayState state) {
    return state == ReplayState::TraceReady ||
        state == ReplayState::Died ||
        state == ReplayState::Failed ||
        state == ReplayState::Cancelled ||
        state == ReplayState::LevelChanged;
}

struct ReplayTransition {
    long long tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    bool pressed = false;
};

struct ReplaySnapshot {
    ReplayState state = ReplayState::Idle;
    long long tick = 0;
    std::size_t nextEdge = 0;
    std::vector<ReplayTransition> transitions;
    std::string error;
};

class ReplayDriver {
public:
    // Call on the game thread immediately after resetting the target PlayLayer.
    // The first following processCommands call is treated as physics tick zero.
    static bool armAfterReset(const std::vector<InputEdge>& edges);
    static void cancel();
    static ReplaySnapshot snapshot();
    static conversion::BuildResult buildVerifiedHoldAuto(const std::string& originalLevel, bool dual);

    // Called only by the GJBaseGameLayer processCommands hook.
    static void beforeStep(GJBaseGameLayer* layer);
    static void afterStep(GJBaseGameLayer* layer);
    static bool interceptLevelComplete(GJBaseGameLayer* layer);
    static bool shouldSkipPhysicsStep(GJBaseGameLayer* layer);
    static void setActivePlayLayer(PlayLayer* layer);
    static void disarmAfterPlayLayerExit(PlayLayer* layer);
    static PlayLayer* activePlayLayer();
};

}
