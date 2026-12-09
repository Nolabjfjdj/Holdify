#pragma once

#include <string>
#include <vector>

namespace holdify::verification {

struct InputEdge {
    long long tick = 0;
    bool pressed = false;
};

struct InputPlan {
    bool ok = false;
    std::vector<InputEdge> edges;
    std::string error;
};

InputPlan parseInputPlan(const std::string& plan);

}
