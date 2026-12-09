#include "replay_driver.hpp"

#include "../conversion/hold_auto.hpp"

#include <Geode/binding/GJBaseGameLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include <algorithm>
#include <utility>

namespace holdify::verification {
namespace {

ReplaySnapshot g_replay;
std::vector<InputEdge> g_edges;
bool g_suppressCompletion = false;

bool isActiveLayer(GJBaseGameLayer* layer) {
    auto* playLayer = PlayLayer::get();
    return playLayer && static_cast<GJBaseGameLayer*>(playLayer) == layer;
}

void fail(const char* message) {
    g_replay.state = ReplayState::Failed;
    g_replay.error = message;
}

void inspectEndState(GJBaseGameLayer* layer) {
    if (!isActiveLayer(layer)) {
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "The active PlayLayer changed during replay.";
        return;
    }

    auto* playLayer = PlayLayer::get();
    if (!layer->m_player1) {
        fail("Player 1 is unavailable during replay.");
        return;
    }

    if (layer->m_player1->m_isDead) {
        g_replay.state = ReplayState::Died;
        g_replay.error = "The candidate input plan killed the player.";
        return;
    }

    if (playLayer->m_hasCompletedLevel) {
        fail("The game completion flag was raised during conversion; the result was rejected.");
    }
}

}

bool ReplayDriver::armAfterReset(const std::vector<InputEdge>& edges) {
    if (g_replay.state == ReplayState::Running) {
        return false;
    }

    g_suppressCompletion = false;

    if (edges.empty()) {
        g_replay = ReplaySnapshot{};
        g_replay.state = ReplayState::Failed;
        g_replay.error = "The candidate input plan contains no edges.";
        g_edges.clear();
        return false;
    }

    long long previousTick = -1;
    bool previousPressed = false;
    for (const auto& edge : edges) {
        if (edge.tick < 0 || edge.tick <= previousTick || edge.pressed == previousPressed) {
            g_replay = ReplaySnapshot{};
            g_replay.state = ReplayState::Failed;
            g_replay.error = "The candidate input plan contains a duplicate tick or a button state that does not represent a new transition.";
            g_edges.clear();
            return false;
        }
        previousTick = edge.tick;
        previousPressed = edge.pressed;
    }

    g_edges = edges;
    g_suppressCompletion = true;
    g_replay = ReplaySnapshot{};
    g_replay.state = ReplayState::Running;
    return true;
}

void ReplayDriver::cancel() {
    if (g_replay.state == ReplayState::Running) {
        g_replay.state = ReplayState::Cancelled;
        g_replay.error = "Replay cancelled.";
    }
}

ReplaySnapshot ReplayDriver::snapshot() {
    return g_replay;
}

conversion::BuildResult ReplayDriver::buildVerifiedHoldAuto(
    const std::string& originalLevel,
    bool dual
) {
    conversion::BuildResult result;
    if (g_replay.state != ReplayState::TraceReady) {
        result.error = "The conversion trace is not ready. The level must not be completed to build Hold Auto.";
        return result;
    }

    if (g_replay.transitions.size() != g_edges.size()) {
        result.error = "The recorded trace does not contain every planned input edge.";
        return result;
    }

    std::vector<conversion::InputTransition> transitions;
    transitions.reserve(g_replay.transitions.size());
    for (const auto& edge : g_replay.transitions) {
        transitions.push_back({
            static_cast<double>(edge.x),
            static_cast<double>(edge.y),
            edge.pressed,
            false
        });
    }

    return conversion::buildHoldAuto(originalLevel, transitions, dual);
}

void ReplayDriver::beforeStep(GJBaseGameLayer* layer) {
    if (g_replay.state != ReplayState::Running) {
        return;
    }

    if (!isActiveLayer(layer)) {
        if (!PlayLayer::get()) {
            return;
        }
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "The active PlayLayer changed before replay finished.";
        return;
    }

    auto* playLayer = PlayLayer::get();
    if (!layer->m_player1) {
        fail("Player 1 is unavailable during replay.");
        return;
    }

    if (layer->m_player1->m_isDead) {
        g_replay.state = ReplayState::Died;
        g_replay.error = "The candidate input plan killed the player.";
        return;
    }

    if (playLayer->m_hasCompletedLevel) {
        fail("The game completion flag was raised during conversion; the result was rejected.");
        return;
    }

    if (g_replay.nextEdge < g_edges.size() &&
        g_edges[g_replay.nextEdge].tick < g_replay.tick) {
        fail("The replay driver missed an input tick.");
        return;
    }

    while (g_replay.nextEdge < g_edges.size() &&
           g_edges[g_replay.nextEdge].tick == g_replay.tick) {
        const auto& edge = g_edges[g_replay.nextEdge];
        auto* player = layer->m_player1;

        g_replay.transitions.push_back({
            g_replay.tick,
            player->getPositionX(),
            player->getPositionY(),
            edge.pressed
        });

        layer->handleButton(edge.pressed, 1, true);
        ++g_replay.nextEdge;
    }

}

void ReplayDriver::afterStep(GJBaseGameLayer* layer) {
    if (g_replay.state != ReplayState::Running) {
        return;
    }

    if (!isActiveLayer(layer) && !PlayLayer::get()) {
        return;
    }

    inspectEndState(layer);
    if (g_replay.state != ReplayState::Running) {
        return;
    }

    if (g_replay.nextEdge == g_edges.size() &&
        g_replay.transitions.size() == g_edges.size()) {
        g_replay.state = ReplayState::TraceReady;
        g_replay.error.clear();
        return;
    }

    ++g_replay.tick;
}

bool ReplayDriver::interceptLevelComplete() {
    if (!g_suppressCompletion) {
        return false;
    }

    if (g_replay.state == ReplayState::Running) {
        fail("The game reached its end before the complete input trace was recorded.");
    }

    return true;
}

bool ReplayDriver::shouldSkipPhysicsStep(GJBaseGameLayer* layer) {
    const bool terminal = g_replay.state == ReplayState::TraceReady ||
        g_replay.state == ReplayState::Died ||
        g_replay.state == ReplayState::Failed ||
        g_replay.state == ReplayState::Cancelled ||
        g_replay.state == ReplayState::LevelChanged;

    return g_suppressCompletion && terminal && isActiveLayer(layer);
}

void ReplayDriver::disarmAfterPlayLayerExit() {
    if (g_replay.state == ReplayState::Running) {
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "The temporary PlayLayer exited before replay verification finished.";
    }
    g_suppressCompletion = false;
}

}

class $modify(GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        holdify::verification::ReplayDriver::beforeStep(this);
        if (holdify::verification::ReplayDriver::shouldSkipPhysicsStep(this)) {
            return;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        holdify::verification::ReplayDriver::afterStep(this);
    }
};


class $modify(HoldifyReplayPlayLayer, PlayLayer) {
    void levelComplete() {
        if (holdify::verification::ReplayDriver::interceptLevelComplete()) {
            return;
        }
        PlayLayer::levelComplete();
    }
};


class $modify(HoldifyReplayPlayLayerQuit, PlayLayer) {
    void onQuit() {
        holdify::verification::ReplayDriver::disarmAfterPlayLayerExit();
        PlayLayer::onQuit();
    }
};

class $modify(HoldifyReplayPlayLayerExit, PlayLayer) {
    void onExit() {
        holdify::verification::ReplayDriver::disarmAfterPlayLayerExit();
        PlayLayer::onExit();
    }
};
