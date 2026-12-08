#include "level_source.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/utils/cocos.hpp>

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

    for (auto* object : geode::cocos::CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!object || object->m_classType != GameObjectClassType::Game) {
            continue;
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

        double slopeY0 = 0.0;
        double slopeY1 = 0.0;
        int slopeHazard = 0;
        int slopeDirection = 0;
        int slopeUphill = 0;

        if (static_cast<int>(object->m_objectType) == 25) {
            slopeY0 = object->slopeYPos(rect.origin.x);
            slopeY1 = object->slopeYPos(rect.origin.x + rect.size.width);
            slopeHazard = object->m_slopeIsHazard ? 1 : 0;
            slopeDirection = object->m_slopeDirection;
            slopeUphill = object->m_slopeUphill ? 1 : 0;
        }

        csv << object->m_objectID << ','
            << static_cast<int>(object->m_objectType) << ','
            << x << ',' << y << ','
            << width << ',' << height << ",,"
            << object->m_uniqueID << ','
            << radius << ',' << rotation << ','
            << slopeY0 << ',' << slopeY1 << ','
            << slopeHazard << ',' << slopeDirection << ','
            << slopeUphill << ','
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
