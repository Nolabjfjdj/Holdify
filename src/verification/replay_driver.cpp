#include "replay_driver.hpp"

#include "../editor/conversion_controller.hpp"
#include "../conversion/hold_auto.hpp"

#include <Geode/binding/GJBaseGameLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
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
PlayLayer* g_activePlayLayer = nullptr;

bool isActiveLayer(GJBaseGameLayer* layer) {
    return g_activePlayLayer &&
        static_cast<GJBaseGameLayer*>(g_activePlayLayer) == layer;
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

    auto* playLayer = g_activePlayLayer;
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

    if (!isValidReplayEdgeSequence(edges)) {
        g_replay = ReplaySnapshot{};
        g_replay.state = ReplayState::Failed;
        g_replay.error = "The candidate input plan contains a duplicate tick or a button state that does not represent a new transition.";
        g_edges.clear();
        return false;
    }

    if (!g_activePlayLayer) {
        g_replay = ReplaySnapshot{};
        g_replay.state = ReplayState::Failed;
        g_replay.error = "The temporary PlayLayer was not initialized.";
        g_edges.clear();
        return false;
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
        result.error = "The temporary level must reach its finish with every planned input recorded before Hold Auto can be built.";
        return result;
    }

    if (!isValidRecordedReplayTrace(g_edges, g_replay.transitions)) {
        result.error = "The recorded in-game trace does not exactly match the solver input plan or contains invalid player coordinates.";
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
        if (!g_activePlayLayer) {
            return;
        }
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "The active PlayLayer changed before replay finished.";
        return;
    }

    auto* playLayer = g_activePlayLayer;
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

    if (!isActiveLayer(layer)) {
        if (!g_activePlayLayer) {
            return;
        }
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "The active PlayLayer changed during replay.";
        return;
    }

    inspectEndState(layer);
    if (g_replay.state != ReplayState::Running) {
        return;
    }

    ++g_replay.tick;
}

bool ReplayDriver::interceptLevelComplete(GJBaseGameLayer* layer) {
    if (!g_suppressCompletion || !isActiveLayer(layer)) {
        return false;
    }

    if (g_replay.state == ReplayState::Running) {
        if (isCompleteReplayTrace(
            g_replay.nextEdge,
            g_edges.size(),
            g_replay.transitions.size()
        )) {
            g_replay.state = ReplayState::TraceReady;
            g_replay.error.clear();
        } else {
            fail("The temporary level reached its finish before every planned input edge was replayed.");
        }
    }

    return true;
}

bool ReplayDriver::shouldSkipPhysicsStep(GJBaseGameLayer* layer) {
    return g_suppressCompletion &&
        isTerminalReplayState(g_replay.state) &&
        isActiveLayer(layer);
}

void ReplayDriver::setActivePlayLayer(PlayLayer* layer) {
    if (g_replay.state == ReplayState::Running &&
        g_activePlayLayer && g_activePlayLayer != layer) {
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "A different PlayLayer was initialized during replay.";
        return;
    }
    g_activePlayLayer = layer;
}

PlayLayer* ReplayDriver::activePlayLayer() {
    return g_activePlayLayer;
}

void ReplayDriver::disarmAfterPlayLayerExit(PlayLayer* layer) {
    if (g_activePlayLayer && g_activePlayLayer != layer) {
        return;
    }

    if (g_replay.state == ReplayState::Running) {
        g_replay.state = ReplayState::LevelChanged;
        g_replay.error = "The temporary PlayLayer exited before replay verification finished.";
    }

    g_suppressCompletion = false;
    if (g_activePlayLayer == layer) {
        g_activePlayLayer = nullptr;
    }
}

}

class $modify(HoldifyReplayPlayLayerInit, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }
        holdify::verification::ReplayDriver::setActivePlayLayer(this);
        return true;
    }
};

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
        if (holdify::verification::ReplayDriver::interceptLevelComplete(this)) {
            return;
        }
        PlayLayer::levelComplete();
    }
};

class $modify(HoldifyReplayPlayLayerQuit, PlayLayer) {
    void onQuit() {
        PlayLayer::onQuit();
    }
};

class $modify(HoldifyReplayPlayLayerExit, PlayLayer) {
    void onExit() {
        holdify::verification::ReplayDriver::disarmAfterPlayLayerExit(this);
        PlayLayer::onExit();
    }
};

class $modify(HoldifyReplayPlayLayerUpdate, PlayLayer) {
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (holdify::verification::ReplayDriver::activePlayLayer() != this) {
            return;
        }
        const auto replay = holdify::verification::ReplayDriver::snapshot();
        if (holdify::verification::isTerminalReplayState(replay.state)) {
            holdify::editor::ConversionController::finishReplay();
        }
    }
};
