#include "level_source.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <dpcore.hpp>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

namespace holdify::editor {

LevelSource captureCurrentLevel() {
    LevelSource result;
    auto* editor = LevelEditorLayer::get();
    if (!editor) {
        result.error = "The level editor is not currently open.";
        return result;
    }

    result.raw = editor->getLevelString();
    if (result.raw.empty()) {
        result.error = "The editor returned an empty level string.";
        return result;
    }

    const auto headerEnd = result.raw.find(';');
    if (headerEnd == std::string::npos) {
        result.error = "The level string has no settings/object separator.";
        return result;
    }

    result.objectCount = static_cast<std::size_t>(
        std::count(result.raw.begin() + static_cast<std::ptrdiff_t>(headerEnd + 1),
                   result.raw.end(), ';')
    );
    result.ok = true;

    std::ostringstream csv;
    csv << "id,type,cx,cy,w,h,groups,uid,radius,rot,sy0,sy1,shz,sdir,sup,w0,h0\n";
    csv << std::setprecision(9);

    for (auto* object : editor->m_objectVector) {
        // Geometry Dash can leave null slots in the editor object vector after
        // objects are removed. They are not serialized level objects and must
        // not abort the export.
        if (!object) {
            continue;
        }

        if (object->m_classType != GameObjectClassType::Game) {
            result.error = "This level contains a non-standard editor object class. The current solver exporter cannot prove that it is irrelevant to gameplay, so conversion is refused.";
            return result;
        }

        if (object->m_isTrigger || object->m_groupCount != 0) {
            result.error = "This level contains triggers or grouped objects. The static geometry exporter refuses it rather than giving the solver an incomplete model.";
            return result;
        }

        const auto& rect = object->getObjectRect();
        const double x = static_cast<double>(rect.origin.x) + rect.size.width * 0.5;
        const double y = static_cast<double>(rect.origin.y) + rect.size.height * 0.5;
        const double width = rect.size.width;
        const double height = rect.size.height;
        const double radius = object->m_objectRadius;
        const double rotation = object->getRotation();

        if (!std::isfinite(x) || !std::isfinite(y) ||
            !std::isfinite(width) || !std::isfinite(height) ||
            !std::isfinite(radius) || !std::isfinite(rotation) ||
            width < 0.0 || height < 0.0) {
            result.error = "The editor contains an object with invalid geometry.";
            return result;
        }

        if (static_cast<int>(object->m_objectType) == 25) {
            result.error = "This level contains slope objects. The current exporter cannot sample their live collision surfaces safely on every target.";
            return result;
        }

        csv << object->m_objectID << ','
            << static_cast<int>(object->m_objectType) << ','
            << x << ',' << y << ','
            << width << ',' << height << ",,"
            << object->m_uniqueID << ','
            << radius << ',' << rotation << ','
            << "0,0,0,0,0,"
            << object->m_width << ',' << object->m_height << '\n';
    }

    result.solverCsv = csv.str();
    const auto stats = dpcore::statsFromCsv(result.solverCsv);
    if (!stats.ok || !stats.unsupported.empty()) {
        result.error = stats.unsupported.empty()
            ? "The solver rejected the exported object data."
            : stats.unsupported;
        return result;
    }

    result.solverReady = true;
    return result;
}

}
