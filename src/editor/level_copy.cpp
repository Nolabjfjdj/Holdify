#include "level_copy.hpp"

#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/utils/cocos.hpp>

namespace holdify::editor {

GJGameLevel* makePlayableCopy(GJGameLevel* source, const std::string& rawLevel) {
    if (!source || rawLevel.empty()) {
        return nullptr;
    }

    auto* copy = source->duplicate();
    if (!copy) {
        return nullptr;
    }

    copy->m_levelType = GJLevelType::Editor;
    copy->m_levelString = cocos2d::ZipUtils::compressString(rawLevel, false, -1, 0);
    return copy;
}

}
