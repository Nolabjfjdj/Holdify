#pragma once

#include "../conversion/hold_auto.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace holdify::importing {

struct ApxImportResult {
    bool ok = false;
    std::vector<conversion::InputTransition> transitions;
    std::string error;
};

ApxImportResult importApxPracticePath(const std::filesystem::path& path);

}
