#include "level_suffix.hpp"

namespace holdify::editor {

bool extractObjectSuffix(
    const std::string& original,
    const std::string& converted,
    std::string& objects,
    std::string& error
) {
    objects.clear();

    if (original.empty() || converted.size() <= original.size() ||
        converted.compare(0, original.size(), original) != 0) {
        error = "The converted level does not preserve the exact original level prefix.";
        return false;
    }

    std::size_t suffixOffset = original.size();
    if (original.back() != ';') {
        if (converted[suffixOffset] != ';') {
            error = "The converted level is missing the object separator after the original data.";
            return false;
        }
        ++suffixOffset;
    }

    objects = converted.substr(suffixOffset);
    if (objects.empty() || objects.find(';') == std::string::npos) {
        objects.clear();
        error = "The converted level contains no additional serialized objects.";
        return false;
    }

    error.clear();
    return true;
}

}
