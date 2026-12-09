#pragma once

#include <string>

namespace holdify::editor {

bool applyConvertedLevel(
    const std::string& original,
    const std::string& converted,
    std::string& error
);

bool restoreConvertedLevel(std::string& error);
bool hasAppliedLevel();
void clearAppliedLevel();

}
