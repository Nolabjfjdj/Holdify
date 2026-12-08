#pragma once

#include <cstddef>
#include <string>

namespace holdify::editor {

struct LevelSource {
    bool ok = false;
    bool solverReady = false;
    std::string raw;
    std::string solverCsv;
    std::size_t objectCount = 0;
    std::string error;
};

LevelSource captureCurrentLevel();

}
