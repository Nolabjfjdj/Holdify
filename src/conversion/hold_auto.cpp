#include "hold_auto.hpp"

#include <charconv>
#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>
#include <string_view>

namespace holdify::conversion {
namespace {

std::string number(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(3) << value;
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

bool parseEditorLayer(const std::string& value, int& layer) {
    const auto parsed = std::from_chars(
        value.data(),
        value.data() + value.size(),
        layer
    );
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() && layer >= 0;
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
            bool foundLayer = false;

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
                    foundLayer = true;
                    break;
                }

                if (valueEnd == std::string_view::npos) {
                    break;
                }
                fieldStart = valueEnd + 1;
            }

            static_cast<void>(foundLayer);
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

std::string makeOptionsTrigger(
    double x,
    double y,
    bool pressed,
    bool initial,
    int editorLayer
) {
    std::ostringstream object;
    object << "1,2899,2," << number(x) << ",3," << number(y);

    if (initial) {
        object << ",155,1,36,1,165,1,199,1,20,"
               << editorLayer << ",61,0";
        return object.str();
    }

    object << ",36,1,20," << editorLayer;
    const char* value = pressed ? "-1" : "1";
    object << ",165," << value << ",199," << value;

    if (!pressed) {
        object << ",4,1";
    }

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

    if (dual) {
        result.error = "Dual-mode Options Trigger conversion is not enabled because the reference implementation documents a dual-mode trigger bug.";
        return result;
    }

    int editorLayer = 0;
    if (!findNextEditorLayer(originalLevel, editorLayer)) {
        result.error = "Holdify could not determine a free editor layer for its Options Triggers.";
        return result;
    }

    bool previousPressed = false;
    bool firstTransition = true;
    for (const auto& transition : transitions) {
        if (!std::isfinite(transition.x) || !std::isfinite(transition.y)) {
            result.error = "The input trace contains an invalid coordinate.";
            return result;
        }
        if (transition.player2) {
            result.error = "The current Hold Auto builder accepts only player 1 transitions.";
            return result;
        }
        if (transition.pressed == previousPressed) {
            result.error = firstTransition
                ? "The verified trace must begin with a press transition."
                : "The verified trace contains a repeated button state instead of a press/release transition.";
            return result;
        }
        previousPressed = transition.pressed;
        firstTransition = false;
    }

    std::ostringstream generated;
    generated << originalLevel;

    if (generated.tellp() > 0 && originalLevel.back() != ';') {
        generated << ';';
    }

    generated << makeOptionsTrigger(-15.0, -15.0, false, true, editorLayer) << ';';

    for (const auto& transition : transitions) {
        generated << makeOptionsTrigger(
            transition.x,
            transition.y - 90.0,
            transition.pressed,
            false,
            editorLayer
        ) << ';';
    }

    result.level = generated.str();
    result.ok = true;
    return result;
}

}
