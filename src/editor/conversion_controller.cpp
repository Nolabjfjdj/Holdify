#include "conversion_controller.hpp"

#include "level_application.hpp"
#include "level_copy.hpp"
#include "level_source.hpp"

#include "../import/apx_import.hpp"

#include "../solver/solver_service.hpp"
#include "../verification/replay_driver.hpp"

#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace holdify::editor {
namespace {

ConversionController* g_controller = nullptr;

}

ConversionController* ConversionController::create(LevelEditorLayer* editor) {
    auto* result = new ConversionController();
    if (result && result->init(editor)) {
        result->autorelease();
        return result;
    }
    CC_SAFE_DELETE(result);
    return nullptr;
}

bool ConversionController::init(LevelEditorLayer* editor) {
    if (!CCNode::init() || !editor) {
        return false;
    }

    m_editor = editor;

    auto* sprite = ButtonSprite::create("AUTO", 0.8f);
    if (!sprite) {
        return false;
    }

    m_button = CCMenuItemSpriteExtra::create(
        sprite,
        this,
        menu_selector(ConversionController::onButton)
    );
    if (!m_button) {
        return false;
    }

    m_cross = cocos2d::CCLabelBMFont::create("X", "bigFont.fnt");
    if (!m_cross) {
        return false;
    }
    m_cross->setScale(0.55f);
    m_cross->setColor({255, 45, 45});
    m_cross->setPosition({
        m_button->getContentSize().width * 0.34f,
        m_button->getContentSize().height * 0.32f
    });
    m_button->addChild(m_cross, 10);

    auto* apxSprite = ButtonSprite::create("APX", 0.8f);
    if (!apxSprite) {
        return false;
    }

    m_apxButton = CCMenuItemSpriteExtra::create(
        apxSprite,
        this,
        menu_selector(ConversionController::onApxButton)
    );
    if (!m_apxButton) {
        return false;
    }

    auto* menu = CCMenu::create();
    if (!menu) {
        return false;
    }
    menu->addChild(m_button);
    menu->addChild(m_apxButton);

    const auto size = CCDirector::sharedDirector()->getWinSize();
    menu->setPosition({0.0f, 0.0f});
    m_button->setPosition({size.width - 42.0f, size.height - 82.0f});
    m_apxButton->setPosition({size.width - 112.0f, size.height - 82.0f});
    addChild(menu, 1000);

    refreshButton();
    scheduleUpdate();
    g_controller = this;
    return true;
}

void ConversionController::onButton(cocos2d::CCObject*) {
    if (m_phase != Phase::Idle) {
        return;
    }

    if (hasAppliedLevel()) {
        std::string error;
        if (!restoreConvertedLevel(error)) {
            showMessage(error);
            return;
        }
        if (m_changedTwoPlayerMode && m_editor && m_editor->m_level) {
            m_editor->m_level->m_twoPlayerMode = m_originalTwoPlayerMode;
            m_changedTwoPlayerMode = false;
        }
        refreshButton();
        showMessage("Le niveau original a été restauré.");
        return;
    }

    auto* popup = FLAlertLayer::create(
        this,
        "Holdify",
        "Voulez-vous vraiment transformer ce niveau en hold ?",
        "Non",
        "Oui"
    );
    if (popup) {
        popup->show();
    }
}

void ConversionController::onApxButton(cocos2d::CCObject*) {
    if (m_phase != Phase::Idle) {
        return;
    }
    if (hasAppliedLevel()) {
        showMessage("Restaure d'abord le niveau converti avant d'importer un autre parcours.");
        return;
    }

    geode::utils::file::FilePickOptions options;
    options.filters.push_back({"Attempt Playback", {"*.apx"}});
    Ref<ConversionController> safeThis(this);

    geode::async::spawn(
        geode::utils::file::pick(geode::utils::file::PickMode::OpenFile, options),
        [safeThis](geode::utils::file::PickResult picked) {
            if (!safeThis) {
                return;
            }
            if (picked.isErr()) {
                safeThis->showMessage("La sélection du fichier APX a échoué.");
                return;
            }
            auto selected = picked.unwrap();
            if (!selected) {
                return;
            }
            safeThis->importApxFile(selected->string());
        }
    );
}

void ConversionController::importApxFile(const std::string& path) {
    if (!m_editor || LevelEditorLayer::get() != m_editor || !m_editor->m_level) {
        showMessage("L'éditeur de niveau n'est plus disponible.");
        return;
    }

    const auto imported = importing::importApxPracticePath(path);
    if (!imported.ok) {
        showMessage(imported.error);
        return;
    }

    const bool hasPlayer2Transitions = std::any_of(
        imported.transitions.begin(),
        imported.transitions.end(),
        [](const conversion::InputTransition& transition) {
            return transition.player2;
        }
    );

    m_originalTwoPlayerMode = m_editor->m_level->m_twoPlayerMode;
    m_changedTwoPlayerMode = hasPlayer2Transitions && !m_originalTwoPlayerMode;
    if (m_changedTwoPlayerMode) {
        m_editor->m_level->m_twoPlayerMode = true;
    }

    const std::string source = m_editor->getLevelString();
    if (source.empty() || source.find(';') == std::string::npos) {
        if (m_changedTwoPlayerMode) {
            m_editor->m_level->m_twoPlayerMode = m_originalTwoPlayerMode;
            m_changedTwoPlayerMode = false;
        }
        showMessage("Impossible de lire les données du niveau actuel.");
        return;
    }

    const auto converted = conversion::buildHoldAuto(
        source,
        imported.transitions,
        m_editor->m_level->m_twoPlayerMode
    );
    if (!converted.ok) {
        if (m_changedTwoPlayerMode) {
            m_editor->m_level->m_twoPlayerMode = m_originalTwoPlayerMode;
            m_changedTwoPlayerMode = false;
        }
        showMessage(converted.error);
        return;
    }

    std::string error;
    if (!applyConvertedLevel(source, converted.level, error)) {
        if (m_changedTwoPlayerMode) {
            m_editor->m_level->m_twoPlayerMode = m_originalTwoPlayerMode;
            m_changedTwoPlayerMode = false;
        }
        showMessage(error);
        return;
    }

    m_original = source;
    refreshButton();
    showMessage(
        "Import APX terminé. " +
        std::to_string(imported.transitions.size()) +
        " changements d'état de clic ont été importés." +
        (hasPlayer2Transitions ? " Le mode 2 joueurs a été activé pour ce parcours." : "")
    );
}

void ConversionController::FLAlert_Clicked(FLAlertLayer*, bool btn2) {
    if (btn2) {
        beginConversion();
    }
}

void ConversionController::beginConversion() {
    if (!m_editor || LevelEditorLayer::get() != m_editor) {
        showMessage("L'éditeur de niveau n'est plus disponible.");
        return;
    }

    const auto source = captureCurrentLevel();
    if (!source.ok || !source.solverReady) {
        showMessage(source.error.empty()
            ? "Le niveau ne peut pas être transmis au solveur."
            : source.error);
        return;
    }

    m_original = source.raw;
    if (!solver::Service::get().start(source.solverCsv)) {
        const auto snapshot = solver::Service::get().snapshot();
        showMessage(snapshot.message.empty()
            ? "Le solveur n'a pas pu démarrer."
            : snapshot.message);
        return;
    }

    m_phase = Phase::Solving;
}

void ConversionController::update(float) {
    if (m_phase == Phase::Solving) {
        const auto snapshot = solver::Service::get().snapshot();

        if (snapshot.state == solver::State::Failed ||
            snapshot.state == solver::State::Partial ||
            snapshot.state == solver::State::Cancelled) {
            m_phase = Phase::Idle;
            showMessage(snapshot.message.empty()
                ? "Le solveur n'a pas trouvé de parcours complet."
                : snapshot.message);
            return;
        }

        if (snapshot.state == solver::State::Solved) {
            launchReplay(snapshot.edges);
        }
        return;
    }

    if (m_phase == Phase::Replaying && !verification::ReplayDriver::activePlayLayer()) {
        const auto snapshot = verification::ReplayDriver::snapshot();
        if (verification::isTerminalReplayState(snapshot.state)) {
            finishReplayInternal();
        }
    } else if (m_phase == Phase::Finishing && !verification::ReplayDriver::activePlayLayer()) {
        applyPendingResult();
    }
}

void ConversionController::launchReplay(
    const std::vector<verification::InputEdge>& edges
) {
    if (!m_editor || LevelEditorLayer::get() != m_editor ||
        m_editor->getLevelString() != m_original) {
        m_phase = Phase::Idle;
        showMessage("Le niveau a changé pendant le calcul. Relance la conversion depuis le niveau actuel.");
        return;
    }

    auto* copy = makePlayableCopy(m_editor->m_level, m_original);
    if (!copy) {
        m_phase = Phase::Idle;
        showMessage("Holdify n'a pas pu créer une copie temporaire du niveau.");
        return;
    }

    auto* scene = PlayLayer::scene(copy, false);
    if (!scene) {
        m_phase = Phase::Idle;
        showMessage("Geometry Dash n'a pas pu créer le niveau temporaire de vérification.");
        return;
    }

    m_phase = Phase::Replaying;
    CCDirector::sharedDirector()->pushScene(scene);

    auto* playLayer = verification::ReplayDriver::activePlayLayer();
    if (!playLayer) {
        m_phase = Phase::Idle;
        verification::ReplayDriver::cancel();
        verification::ReplayDriver::disarmAfterPlayLayerExit(nullptr);
        CCDirector::sharedDirector()->popScene();
        showMessage("Le niveau temporaire n'a pas démarré. Aucune modification n'a été appliquée.");
        return;
    }

    playLayer->resetLevel();
    if (!verification::ReplayDriver::armAfterReset(edges)) {
        m_phase = Phase::Finishing;
        verification::ReplayDriver::cancel();
        CCDirector::sharedDirector()->popScene();
        m_phase = Phase::Idle;
        showMessage("Le replay n'a pas pu être initialisé. Aucune modification n'a été appliquée.");
    }
}

void ConversionController::finishReplay() {
    if (g_controller) {
        g_controller->finishReplayInternal();
    }
}

void ConversionController::finishReplayInternal() {
    if (m_phase != Phase::Replaying) {
        return;
    }

    m_phase = Phase::Finishing;
    const auto replay = verification::ReplayDriver::snapshot();

    conversion::BuildResult converted;
    if (replay.state == verification::ReplayState::TraceReady) {
        converted = verification::ReplayDriver::buildVerifiedHoldAuto(
            m_original,
            m_editor && m_editor->m_level && m_editor->m_level->m_twoPlayerMode
        );
    } else {
        converted.error = replay.error.empty()
            ? "Le parcours n'a pas pu être vérifié dans le niveau temporaire."
            : replay.error;
    }

    m_pendingConverted = converted.ok ? converted.level : std::string{};
    m_pendingError = converted.ok ? std::string{} : converted.error;

    if (verification::ReplayDriver::activePlayLayer()) {
        CCDirector::sharedDirector()->popScene();
        return;
    }

    applyPendingResult();
}

void ConversionController::applyPendingResult() {
    if (m_phase != Phase::Finishing || verification::ReplayDriver::activePlayLayer()) {
        return;
    }

    if (!m_pendingError.empty()) {
        const auto error = m_pendingError;
        m_pendingConverted.clear();
        m_pendingError.clear();
        m_phase = Phase::Idle;
        showMessage(error);
        return;
    }

    std::string error;
    if (!applyConvertedLevel(m_original, m_pendingConverted, error)) {
        m_pendingConverted.clear();
        m_pendingError.clear();
        m_phase = Phase::Idle;
        showMessage(error);
        return;
    }

    m_pendingConverted.clear();
    m_pendingError.clear();
    m_phase = Phase::Idle;
    refreshButton();
    showMessage("Conversion Hold Auto terminée. Le niveau n'a pas été terminé ni validé.");
}

void ConversionController::showMessage(const std::string& message) {
    auto* popup = FLAlertLayer::create("Holdify", message, "OK");
    if (popup) {
        popup->show();
    }
}

void ConversionController::refreshButton() {
    if (!m_button) {
        return;
    }

    if (m_cross) {
        m_cross->setVisible(hasAppliedLevel());
    }
}

void ConversionController::onEnter() {
    CCNode::onEnter();
    g_controller = this;
    refreshButton();
}

void ConversionController::onExit() {
    if (m_phase == Phase::Replaying || m_phase == Phase::Finishing) {
        CCNode::onExit();
        return;
    }
    if (m_phase == Phase::Solving) {
        solver::Service::get().cancel();
    }
    if (g_controller == this) {
        g_controller = nullptr;
    }
    CCNode::onExit();
}

}
