#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/FLAlertLayer.hpp>
#include "../verification/input_plan.hpp"

#include <string>
#include <vector>

class LevelEditorLayer;
class CCMenuItemSpriteExtra;
namespace cocos2d { class CCLabelBMFont; }

namespace holdify::editor {

class ConversionController : public cocos2d::CCNode, public FLAlertLayerProtocol {
public:
    static ConversionController* create(LevelEditorLayer* editor);

    bool init(LevelEditorLayer* editor);
    void update(float dt) override;
    void onEnter() override;
    void onExit() override;
    void onButton(cocos2d::CCObject* sender);
    void onApxButton(cocos2d::CCObject* sender);
    void FLAlert_Clicked(FLAlertLayer* layer, bool btn2) override;

    static void finishReplay();

private:
    enum class Phase {
        Idle,
        Solving,
        Replaying,
        Finishing
    };

    void beginConversion();
    void importApxFile(const std::string& path);
    void launchReplay(const std::vector<holdify::verification::InputEdge>& edges);
    void finishReplayInternal();
    void applyPendingResult();
    void showMessage(const std::string& message);
    void refreshButton();

    LevelEditorLayer* m_editor = nullptr;
    CCMenuItemSpriteExtra* m_button = nullptr;
    CCMenuItemSpriteExtra* m_apxButton = nullptr;
    cocos2d::CCLabelBMFont* m_cross = nullptr;
    Phase m_phase = Phase::Idle;
    std::string m_original;
    std::string m_pendingConverted;
    std::string m_pendingError;
    bool m_originalTwoPlayerMode = false;
    bool m_changedTwoPlayerMode = false;
};

}
