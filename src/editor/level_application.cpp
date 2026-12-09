#include "level_application.hpp"

#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace holdify::editor {
namespace {

LevelEditorLayer* g_editor = nullptr;
std::vector<GameObject*> g_addedObjects;
std::string g_originalLevel;
std::string g_convertedLevel;

void releaseAddedObjects() {
    for (auto* object : g_addedObjects) {
        if (object) {
            object->release();
        }
    }
    g_addedObjects.clear();
}

void rollbackAddedObjects(LevelEditorLayer* editor) {
    if (editor) {
        for (auto* object : g_addedObjects) {
            if (object) {
                editor->removeObject(object, true);
            }
        }
    }
    if (editor && !g_addedObjects.empty()) {
        editor->dirtifyTriggers();
    }
    releaseAddedObjects();
}

std::size_t countObjects(const std::string& objects) {
    std::size_t count = 0;
    for (const char value : objects) {
        if (value == ';') {
            ++count;
        }
    }
    return count;
}

}

bool applyConvertedLevel(
    const std::string& original,
    const std::string& converted,
    std::string& error
) {
    auto* editor = LevelEditorLayer::get();
    if (!editor) {
        error = "The level editor is not currently open.";
        return false;
    }

    if (g_editor || !g_addedObjects.empty()) {
        error = "A Holdify conversion is already applied in this editor session.";
        return false;
    }

    if (original.empty() || converted.size() <= original.size() ||
        converted.compare(0, original.size(), original) != 0) {
        error = "The converted level does not preserve the exact original level prefix.";
        return false;
    }

    std::size_t suffixOffset = original.size();
    if (original.back() != ';') {
        if (converted.size() <= suffixOffset || converted[suffixOffset] != ';') {
            error = "The converted level is missing the object separator after the original data.";
            return false;
        }
        ++suffixOffset;
    }

    if (editor->getLevelString() != original) {
        error = "The editor level changed after the conversion data was captured. Capture the level again before applying Hold Auto.";
        return false;
    }

    std::string objects = converted.substr(suffixOffset);

    const auto expectedCount = countObjects(objects);
    if (objects.empty() || expectedCount == 0) {
        error = "The converted level contains no additional objects.";
        return false;
    }

    auto* created = editor->createObjectsFromString(objects, true, true);
    if (!created) {
        error = "Geometry Dash could not create the Hold Auto trigger objects.";
        return false;
    }

    const auto createdCount = static_cast<std::size_t>(created->count());
    for (unsigned int index = 0; index < created->count(); ++index) {
        auto* object = static_cast<GameObject*>(created->objectAtIndex(index));
        if (!object) {
            rollbackAddedObjects(editor);
            error = "Geometry Dash returned an empty object while creating Hold Auto triggers. The partial changes were rolled back.";
            return false;
        }
        object->retain();
        g_addedObjects.push_back(object);
        if (object->m_objectID != 2899) {
            rollbackAddedObjects(editor);
            error = "Geometry Dash returned an invalid object while creating Hold Auto triggers. The partial changes were rolled back.";
            return false;
        }
    }

    if (createdCount != expectedCount || g_addedObjects.size() != expectedCount) {
        rollbackAddedObjects(editor);
        error = "Geometry Dash created only part of the Hold Auto trigger set. The partial changes were rolled back.";
        return false;
    }

    editor->dirtifyTriggers();
    g_editor = editor;
    g_originalLevel = original;
    g_convertedLevel = converted;
    error.clear();
    return true;
}

bool restoreConvertedLevel(std::string& error) {
    auto* editor = LevelEditorLayer::get();
    if (!editor || editor != g_editor) {
        error = "The editor session that received this conversion is no longer active.";
        return false;
    }

    bool removedAny = false;
    for (auto* object : g_addedObjects) {
        if (object && std::find(editor->m_objectVector.begin(), editor->m_objectVector.end(), object) != editor->m_objectVector.end()) {
            editor->removeObject(object, true);
            removedAny = true;
        }
    }

    if (removedAny) {
        editor->dirtifyTriggers();
    }
    releaseAddedObjects();
    g_editor = nullptr;
    g_originalLevel.clear();
    g_convertedLevel.clear();
    error.clear();
    return true;
}

bool hasAppliedLevel() {
    auto* editor = LevelEditorLayer::get();
    return editor && editor == g_editor && !g_addedObjects.empty();
}

void clearAppliedLevel() {
    releaseAddedObjects();
    g_editor = nullptr;
    g_originalLevel.clear();
    g_convertedLevel.clear();
}

}

class $modify(HoldifyLevelEditorLayer, LevelEditorLayer) {
    void onExit() {
        holdify::editor::clearAppliedLevel();
        LevelEditorLayer::onExit();
    }
};
