#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include "editor/conversion_controller.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    log::info("Holdify loaded.");
}

class $modify(HoldifyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        auto* controller = holdify::editor::ConversionController::create(editorLayer);
        if (controller) {
            this->addChild(controller, 1000);
        }

        return true;
    }
};
