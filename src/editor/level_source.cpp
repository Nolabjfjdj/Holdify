#include "level_source.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>

#include <algorithm>
#include <utility>

namespace holdify::editor {

LevelSource captureCurrentLevel() {
    auto* editor = LevelEditorLayer::get();
    if (!editor) {
        return {false, {}, 0, "The level editor is not currently open."};
    }

    std::string raw = editor->getLevelString();
    if (raw.empty()) {
        return {false, {}, 0, "The editor returned an empty level string."};
    }

    const auto headerEnd = raw.find(';');
    if (headerEnd == std::string::npos) {
        return {false, {}, 0, "The level string has no settings/object separator."};
    }

    const auto objectCount = static_cast<std::size_t>(
        std::count(raw.begin() + static_cast<std::ptrdiff_t>(headerEnd + 1), raw.end(), ';')
    );

    return {true, std::move(raw), objectCount, {}};
}

}
