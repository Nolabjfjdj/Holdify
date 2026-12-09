#pragma once

#include <string>

namespace holdify::editor {

bool extractObjectSuffix(
    const std::string& original,
    const std::string& converted,
    std::string& objects,
    std::string& error
);

}
