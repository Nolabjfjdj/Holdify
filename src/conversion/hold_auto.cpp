#include "hold_auto.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>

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

std::string makeOptionsTrigger(
    double x,
    double y,
    bool pressed,
    bool initial,
    bool player2,
    bool dual
) {
    std::ostringstream object;
    object << "1,2899,2," << number(x) << ",3," << number(y);

    if (initial) {
        object << ",155,1,36,1,165,1,199,1,61,0";
        return object.str();
    }

    object << ",36,1";
    const char* value = pressed ? "-1" : "1";

    if (dual) {
        object << (player2 ? ",199," : ",165,") << value;
    } else {
        object << ",165," << value << ",199," << value;
    }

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

    generated << makeOptionsTrigger(-15.0, -15.0, false, true, false, dual) << ';';

    for (const auto& transition : transitions) {
        generated << makeOptionsTrigger(
            transition.x,
            transition.y - 90.0,
            transition.pressed,
            false,
            transition.player2,
            dual
        ) << ';';
    }

    result.level = generated.str();
    result.ok = true;
    return result;
}

}
