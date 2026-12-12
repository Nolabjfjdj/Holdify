#include "hold_auto.hpp"

#include <charconv>
#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>
#include <string_view>
#include <system_error>

namespace holdify::conversion {
namespace {

std::string number(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(6) << value;
    std::string result = stream.str();

    while (!result.empty() && result.back() == '0') {
        result.pop_back();
    }
    if (!result.empty() && result.back() == '.') {
        result.pop_back();
    }
    if (result == "-0") {
        result = "0";
    }
    return result;
}

bool findNextEditorLayer(const std::string& level, int& nextLayer) {
    const auto headerEnd = level.find(';');
    if (headerEnd == std::string::npos) {
        return false;
    }

    std::set<int> usedLayers;
    std::size_t start = headerEnd + 1;

    while (start < level.size()) {
        const auto end = level.find(';', start);
        const auto objectEnd = end == std::string::npos ? level.size() : end;
        if (objectEnd > start) {
            std::string_view object(level.data() + start, objectEnd - start);
            std::size_t fieldStart = 0;
            while (fieldStart < object.size()) {
                const auto keyEnd = object.find(',', fieldStart);
                if (keyEnd == std::string_view::npos) {
                    break;
                }

                const auto valueStart = keyEnd + 1;
                const auto valueEnd = object.find(',', valueStart);
                const auto key = object.substr(fieldStart, keyEnd - fieldStart);
                const auto value = object.substr(
                    valueStart,
                    valueEnd == std::string_view::npos
                        ? object.size() - valueStart
                        : valueEnd - valueStart
                );

                if (key == "20") {
                    int layer = 0;
                    const auto parsed = std::from_chars(
                        value.data(),
                        value.data() + value.size(),
                        layer
                    );
                    if (value.empty() || parsed.ec != std::errc{} ||
                        parsed.ptr != value.data() + value.size() || layer < 0) {
                        return false;
                    }
                    usedLayers.insert(layer);
                    break;
                }

                if (valueEnd == std::string_view::npos) {
                    break;
                }
                fieldStart = valueEnd + 1;
            }

        }

        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    nextLayer = 1;
    while (usedLayers.contains(nextLayer) && nextLayer < 1000) {
        ++nextLayer;
    }
    return nextLayer < 1000;
}

bool findAvailableGroupIds(
    const std::string& level,
    size_t count,
    std::vector<int>& groupIds
) {
    std::set<int> used;
    const auto headerEnd = level.find(';');
    if (headerEnd == std::string::npos) return false;

    size_t start = headerEnd + 1;
    while (start < level.size()) {
        const auto end = level.find(';', start);
        const auto objectEnd = end == std::string::npos ? level.size() : end;
        std::string_view object(level.data() + start, objectEnd - start);
        size_t fieldStart = 0;

        while (fieldStart < object.size()) {
            const auto keyEnd = object.find(',', fieldStart);
            if (keyEnd == std::string_view::npos) break;
            const auto valueStart = keyEnd + 1;
            const auto valueEnd = object.find(',', valueStart);
            const auto key = object.substr(fieldStart, keyEnd - fieldStart);
            const auto value = object.substr(
                valueStart,
                valueEnd == std::string_view::npos
                    ? object.size() - valueStart
                    : valueEnd - valueStart
            );

            if (key == "57") {
                size_t idStart = 0;
                while (idStart < value.size()) {
                    const auto idEnd = value.find('.', idStart);
                    const auto idText = value.substr(
                        idStart,
                        idEnd == std::string_view::npos ? value.size() - idStart : idEnd - idStart
                    );
                    int id = 0;
                    const auto parsed = std::from_chars(
                        idText.data(), idText.data() + idText.size(), id
                    );
                    if (idText.empty() || parsed.ec != std::errc{} ||
                        parsed.ptr != idText.data() + idText.size() || id < 0 || id > 9999) {
                        return false;
                    }
                    if (id > 0) used.insert(id);
                    if (idEnd == std::string_view::npos) break;
                    idStart = idEnd + 1;
                }
            } else if (key == "33" || key == "51" || key == "71" || key == "108") {
                int id = 0;
                const auto parsed = std::from_chars(
                    value.data(), value.data() + value.size(), id
                );
                if (value.empty() || parsed.ec != std::errc{} ||
                    parsed.ptr != value.data() + value.size() || id < 0 || id > 9999) {
                    return false;
                }
                if (id > 0) used.insert(id);
            }

            if (valueEnd == std::string_view::npos) break;
            fieldStart = valueEnd + 1;
        }

        if (end == std::string::npos) break;
        start = end + 1;
    }

    groupIds.clear();
    for (int id = 1; id <= 9999 && groupIds.size() < count; ++id) {
        if (!used.contains(id)) groupIds.push_back(id);
    }
    return groupIds.size() == count;
}

std::string delayNumber(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(4) << value;
    std::string result = stream.str();
    while (!result.empty() && result.back() == '0') result.pop_back();
    if (!result.empty() && result.back() == '.') result.pop_back();
    if (result == "-0") result = "0";
    return result;
}

std::string makeOptionsTrigger(
    double x,
    double y,
    bool pressed,
    bool initial,
    int editorLayer,
    bool player2,
    int groupId,
    bool spawnTriggered
) {
    std::ostringstream object;
    object << "1,2899,2," << number(x) << ",3," << number(y);

    if (initial) {
        object << ",155,1,36,1,165,1,199,1,20,"
               << editorLayer << ",61,0";
        return object.str();
    }

    object << ",36,1,20," << editorLayer;
    if (spawnTriggered && groupId > 0) {
        object << ",57," << groupId << ",62,1";
    }
    const char* value = pressed ? "-1" : "1";
    object << (player2 ? ",199," : ",165,") << value;

    if (!pressed) {
        object << ",4,1";
    }

    return object.str();
}

std::string makeSpawnTrigger(
    double x,
    double y,
    int groupId,
    double delay,
    int editorLayer
) {
    std::ostringstream object;
    object << "1,1268,2," << number(x) << ",3," << number(y)
           << ",20," << editorLayer
           << ",51," << groupId
           << ",63," << delayNumber(delay);
    return object.str();
}

}

bool LevelSnapshot::capture(const std::string& level) {
    if (level.empty() || m_isConverted) {
        return false;
    }

    m_original = level;
    m_converted.clear();
    m_captured = true;
    m_isConverted = false;
    return true;
}

bool LevelSnapshot::isCaptured() const {
    return m_captured;
}

bool LevelSnapshot::isConverted() const {
    return m_isConverted;
}

const std::string& LevelSnapshot::original() const {
    return m_original;
}

bool LevelSnapshot::markConverted(const std::string& converted) {
    if (!m_captured || converted.empty()) {
        return false;
    }

    m_converted = converted;
    m_isConverted = true;
    return true;
}

const std::string& LevelSnapshot::converted() const {
    return m_converted;
}

bool LevelSnapshot::restore(std::string& level) {
    if (!m_captured || !m_isConverted) {
        return false;
    }

    level = m_original;
    m_converted.clear();
    m_isConverted = false;
    return true;
}

void LevelSnapshot::clear() {
    m_original.clear();
    m_converted.clear();
    m_captured = false;
    m_isConverted = false;
}

BuildResult buildHoldAuto(
    const std::string& originalLevel,
    const std::vector<InputTransition>& transitions,
    bool dual
) {
    BuildResult result;

    if (originalLevel.empty()) {
        result.error = "The editor level is empty.";
        return result;
    }

    if (transitions.empty()) {
        result.error = "The verified input trace contains no transitions.";
        return result;
    }

    int editorLayer = 0;
    if (!findNextEditorLayer(originalLevel, editorLayer)) {
        result.error = "Holdify could not determine a free editor layer for its Options Triggers.";
        return result;
    }

    std::vector<int> scheduledGroup(transitions.size(), 0);
    std::vector<double> scheduledDelay(transitions.size(), 0.0);
    struct PositionState {
        bool initialized = false;
        double x = 0.0;
        double firstTime = 0.0;
    };
    PositionState lastPositionP1;
    PositionState lastPositionP2;
    size_t scheduledCount = 0;

    for (size_t i = 0; i < transitions.size(); ++i) {
        const auto& transition = transitions[i];
        auto& position = transition.player2 ? lastPositionP2 : lastPositionP1;
        if (!position.initialized || transition.x != position.x) {
            position.initialized = true;
            position.x = transition.x;
            position.firstTime = transition.time;
            continue;
        }

        const double delta = transition.time - position.firstTime;
        if (delta <= 0.0) continue;
        const double delay = std::round(delta * 10000.0) / 10000.0;
        constexpr double apxTimeQuantum = 1.0 / 48000.0;
        if (delay <= 0.0 || std::abs(delay - delta) > apxTimeQuantum) {
            result.error = "Deux changements de clic au même endroit sont trop rapprochés pour être reproduits précisément par les déclencheurs du jeu.";
            return result;
        }
        scheduledDelay[i] = delay;
        ++scheduledCount;
    }

    std::vector<int> groupIds;
    if (!findAvailableGroupIds(originalLevel, scheduledCount, groupIds)) {
        result.error = "Holdify n'a pas trouvé assez de groupes libres pour séparer les changements de clic frame par frame.";
        return result;
    }
    for (size_t i = 0, group = 0; i < transitions.size(); ++i) {
        if (scheduledDelay[i] > 0.0) scheduledGroup[i] = groupIds[group++];
    }

    bool previousPressedP1 = false;
    bool previousPressedP2 = false;
    bool seenP1 = false;
    bool seenP2 = false;
    for (const auto& transition : transitions) {
        if (!std::isfinite(transition.x) || !std::isfinite(transition.y) ||
            !std::isfinite(transition.time) || transition.time < 0.0) {
            result.error = "The input trace contains an invalid coordinate or timestamp.";
            return result;
        }
        if (transition.player2 && !dual) {
            result.error = "The input trace contains Player 2 transitions, but the level is not in 2-player mode.";
            return result;
        }

        bool& previousPressed = transition.player2 ? previousPressedP2 : previousPressedP1;
        bool& seen = transition.player2 ? seenP2 : seenP1;
        if (transition.pressed == previousPressed) {
            result.error = !seen
                ? "Each player's verified trace must begin with a press transition."
                : "The verified trace contains a repeated button state instead of a press/release transition.";
            return result;
        }
        previousPressed = transition.pressed;
        seen = true;
    }

    std::ostringstream generated;
    generated << originalLevel;

    if (generated.tellp() > 0 && originalLevel.back() != ';') {
        generated << ';';
    }

    generated << makeOptionsTrigger(-15.0, -15.0, false, true, editorLayer, false, 0, false) << ';';

    for (size_t i = 0; i < transitions.size(); ++i) {
        const auto& transition = transitions[i];
        const int groupId = scheduledGroup[i];
        generated << makeOptionsTrigger(
            transition.x,
            transition.y - 90.0,
            transition.pressed,
            false,
            editorLayer,
            transition.player2,
            groupId,
            groupId > 0
        ) << ';';
        if (groupId > 0) {
            generated << makeSpawnTrigger(
                transition.x,
                transition.y - 90.0,
                groupId,
                scheduledDelay[i],
                editorLayer
            ) << ';';
        }
    }

    result.level = generated.str();
    result.ok = true;
    return result;
}

}
