#include "level_copy.hpp"

#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/utils/cocos.hpp>

namespace holdify::editor {

GJGameLevel* makePlayableCopy(GJGameLevel* source, const std::string& rawLevel) {
    if (!source || rawLevel.empty()) {
        return nullptr;
    }

    auto* copy = GJGameLevel::create();
    if (!copy) {
        return nullptr;
    }

    copy->m_levelName = source->m_levelName;
    copy->m_levelID = source->m_levelID.value();
    copy->m_levelType = GJLevelType::Editor;
    copy->m_audioTrack = source->m_audioTrack;
    copy->m_songID = source->m_songID;
    copy->m_songIDs = source->m_songIDs;
    copy->m_sfxIDs = source->m_sfxIDs;
    copy->m_gameVersion = source->m_gameVersion;
    copy->m_levelVersion = source->m_levelVersion;
    copy->m_twoPlayerMode = source->m_twoPlayerMode;
    copy->m_levelString = cocos2d::ZipUtils::compressString(rawLevel, false, -1, 0);
    return copy;
}

}
