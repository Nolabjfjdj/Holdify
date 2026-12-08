#pragma once

#include <cstddef>
#include <string>

namespace holdify::editor {

struct LevelSource {
    bool ok = false;
    std::string raw;
    std::size_t objectCount = 0;
    std::string error;
};

LevelSource captureCurrentLevel();

}
