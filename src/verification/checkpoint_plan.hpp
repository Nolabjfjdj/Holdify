#pragma once

#include "../solver/solver_service.hpp"
#include "input_plan.hpp"

#include <string>
#include <vector>

namespace holdify::verification {

struct CheckpointPlanResult {
    bool ok = false;
    std::vector<InputEdge> edges;
    std::string error;
};

CheckpointPlanResult buildCheckpointReplayPlan(
    const std::vector<InputEdge>& verifiedPrefix,
    const solver::Checkpoint& checkpoint
);

}
