#pragma once

#include <string>

class LevelEditorLayer;

namespace holdify::editor {

bool applyConvertedLevel(
    const std::string& original,
    const std::string& converted,
    std::string& error
);

bool restoreConvertedLevel(std::string& error);
bool hasAppliedLevel();
void clearAppliedLevel();
void clearAppliedLevelForDifferentEditor(LevelEditorLayer* editor);

}
