#pragma once

#include <string>

class GJGameLevel;

namespace holdify::editor {

GJGameLevel* makePlayableCopy(GJGameLevel* source, const std::string& rawLevel);

}
