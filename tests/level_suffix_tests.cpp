#include "level_suffix.hpp"

#include <cassert>
#include <string>

int main() {
    using holdify::editor::extractObjectSuffix;

    std::string objects;
    std::string error;

    {
        const std::string original = "metadata;existing-object;";
        const std::string converted = original + "new-object;";
        assert(extractObjectSuffix(original, converted, objects, error));
        assert(objects == "new-object;");
        assert(error.empty());
    }

    {
        const std::string original = "metadata;existing-object";
        const std::string converted = original + ";new-object;";
        assert(extractObjectSuffix(original, converted, objects, error));
        assert(objects == "new-object;");
    }

    {
        const std::string original = "metadata;existing-object";
        const std::string converted = original + "new-object;";
        assert(!extractObjectSuffix(original, converted, objects, error));
        assert(objects.empty());
        assert(!error.empty());
    }

    {
        const std::string original = "metadata;existing-object;";
        const std::string converted = "metadata;changed-object;new-object;";
        assert(!extractObjectSuffix(original, converted, objects, error));
        assert(objects.empty());
    }

    {
        const std::string original = "metadata;existing-object;";
        const std::string converted = original + "not-terminated";
        assert(!extractObjectSuffix(original, converted, objects, error));
        assert(objects.empty());
    }

    return 0;
}
