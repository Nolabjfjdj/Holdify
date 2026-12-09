#include "replay_driver.hpp"

#include <Geode/binding/GJBaseGameLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include <algorithm>
#include <utility>

namespace holdify::verification {
namespace {

ReplaySnapshot g_replay;
std::vector<InputEdge> g_edges;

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
        if (g_replay.nextEdge != g_edges.size()) {
            fail("The level completed before every planned input edge was replayed.");
            return;
        }
        g_replay.state = ReplayState::Completed;
        g_replay.error.clear();
    }
}

}

bool ReplayDriver::armAfterReset(const std::vector<InputEdge>& edges) {
    if (g_replay.state == ReplayState::Running) {
        return false;
    }

    if (edges.empty()) {
        g_replay = ReplaySnapshot{};
        g_replay.state = ReplayState::Failed;
        g_replay.error = "The candidate input plan contains no edges.";
        g_edges.clear();
        return false;
    }

    long long previousTick = -1;
    for (const auto& edge : edges) {
        if (edge.tick < 0 || edge.tick < previousTick) {
            g_replay = ReplaySnapshot{};
            g_replay.state = ReplayState::Failed;
            g_replay.error = "The candidate input plan has invalid or unordered ticks.";
            g_edges.clear();
            return false;
        }
        previousTick = edge.tick;
    }

    g_edges = edges;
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

void ReplayDriver::beforeStep(GJBaseGameLayer* layer) {
    if (g_replay.state != ReplayState::Running) {
        return;
    }

    if (!isActiveLayer(layer)) {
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
        if (g_replay.nextEdge != g_edges.size()) {
            fail("The level completed before every planned input edge was replayed.");
        } else {
            g_replay.state = ReplayState::Completed;
        }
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

    inspectEndState(layer);
    if (g_replay.state == ReplayState::Running) {
        ++g_replay.tick;
    }
}

}

class $modify(HoldifyReplayGameLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        holdify::verification::ReplayDriver::beforeStep(this);
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        holdify::verification::ReplayDriver::afterStep(this);
    }
};
