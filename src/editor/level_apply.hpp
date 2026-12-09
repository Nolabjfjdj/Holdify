#pragma once

#include <string>

class LevelEditorLayer;

namespace holdify::editor {

bool replaceEditorObjects(
    LevelEditorLayer* editor,
    const std::string& level,
    std::string& error
);

}
