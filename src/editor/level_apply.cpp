#include "level_apply.hpp"

#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace holdify::editor {
namespace {

bool splitLevel(
    const std::string& level,
    std::string& header,
    std::string& objects,
    std::size_t& objectCount
) {
    const auto separator = level.find(';');
    if (separator == std::string::npos) {
        return false;
    }

    header = level.substr(0, separator + 1);
    objects = level.substr(separator + 1);
    objectCount = 0;

    std::size_t start = 0;
    while (start < objects.size()) {
        const auto end = objects.find(';', start);
        const auto length = (end == std::string::npos)
            ? objects.size() - start
            : end - start;

        if (length != 0) {
            ++objectCount;
        }

        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    return true;
}

void removeCreatedObjects(
    LevelEditorLayer* editor,
    cocos2d::CCArray* objects
) {
    if (!editor || !objects) {
        return;
    }

    for (unsigned int index = 0; index < objects->count(); ++index) {
        auto* object = static_cast<GameObject*>(objects->objectAtIndex(index));
        if (object) {
            editor->removeObject(object, true);
        }
    }
}

}

bool replaceEditorObjects(
    LevelEditorLayer* editor,
    const std::string& level,
    std::string& error
) {
    error.clear();

    if (!editor || level.empty()) {
        error = "The editor or replacement level is unavailable.";
        return false;
    }

    std::string targetHeader;
    std::string targetObjects;
    std::size_t expectedCount = 0;
    if (!splitLevel(level, targetHeader, targetObjects, expectedCount)) {
        error = "The replacement level has no settings/object separator.";
        return false;
    }

    const auto currentLevel = editor->getLevelString();
    const auto currentSeparator = currentLevel.find(';');
    if (currentSeparator == std::string::npos ||
        currentLevel.substr(0, currentSeparator + 1) != targetHeader) {
        error = "The replacement level settings do not match the currently open editor level.";
        return false;
    }

    const std::vector<GameObject*> previousObjects = editor->m_objectVector;
    cocos2d::CCArray* createdObjects = nullptr;

    if (expectedCount != 0) {
        createdObjects = editor->createObjectsFromString(targetObjects, true, true);
    }

    const auto createdCount = createdObjects
        ? static_cast<std::size_t>(createdObjects->count())
        : 0;

    if (createdCount != expectedCount) {
        removeCreatedObjects(editor, createdObjects);
        error = "Geometry Dash did not create every replacement object. The original editor objects were kept.";
        return false;
    }

    for (auto* object : previousObjects) {
        if (object) {
            editor->removeObject(object, true);
        }
    }

    return true;
}

}
