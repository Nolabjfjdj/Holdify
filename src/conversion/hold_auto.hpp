#pragma once

#include <string>
#include <vector>

namespace holdify::conversion {

struct InputTransition {
    double x = 0.0;
    double y = 0.0;
    bool pressed = false;
    bool player2 = false;
    double time = 0.0;
};

struct BuildResult {
    bool ok = false;
    std::string level;
    std::string error;
};

class LevelSnapshot {
public:
    bool capture(const std::string& level);
    bool isCaptured() const;
    bool isConverted() const;
    const std::string& original() const;
    bool markConverted(const std::string& converted);
    const std::string& converted() const;
    bool restore(std::string& level);
    void clear();

private:
    std::string m_original;
    std::string m_converted;
    bool m_captured = false;
    bool m_isConverted = false;
};

BuildResult buildHoldAuto(
    const std::string& originalLevel,
    const std::vector<InputTransition>& transitions,
    bool dual
);

}
