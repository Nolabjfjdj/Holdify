#include "hold_auto.hpp"

#include <cassert>
#include <limits>
#include <string>
#include <vector>

int main() {
    using namespace holdify::conversion;

    const std::string original = "level-metadata;1,1,2,0,3,0;";
    const std::vector<InputTransition> trace{
        {100.0, 180.0, true, false},
        {120.0, 200.0, false, false}
    };

    const auto built = buildHoldAuto(original, trace, false);
    assert(built.ok);
    assert(built.level.rfind(original, 0) == 0);
    assert(built.level.find("1,2899,2,-15,3,-15,155,1,36,1,165,1,199,1,20,1,61,0;") != std::string::npos);
    assert(built.level.find(",2,100,3,90,36,1,20,1,165,-1;") != std::string::npos);
    assert(built.level.find(",2,120,3,110,36,1,20,1,165,1,4,1;") != std::string::npos);

    const std::vector<InputTransition> samePositionFramePerfect{
        {90.0, 180.0, true, false, 1.000},
        {100.0, 180.0, false, false, 1.010},
        {100.0, 180.0, true, false, 1.012}
    };
    const auto precise = buildHoldAuto(original, samePositionFramePerfect, false);
    assert(precise.ok);
    assert(precise.level.find(",57,1,62,1,165,-1") != std::string::npos);
    assert(precise.level.find("1,1268,2,100,3,90,20,1,51,1,63,0.002;") != std::string::npos);

    const std::vector<InputTransition> subDelayPrecision{
        {90.0, 180.0, true, false, 1.000},
        {100.0, 180.0, false, false, 1.001},
        {100.0, 180.0, true, false, 1.001 + (1.0 / 48000.0)}
    };
    assert(!buildHoldAuto(original, subDelayPrecision, false).ok);

    const std::string occupiedGroups = "level-metadata;1,1,2,0,3,0,57,1;";
    const auto preciseWithOccupiedGroup = buildHoldAuto(occupiedGroups, samePositionFramePerfect, false);
    assert(preciseWithOccupiedGroup.ok);
    assert(preciseWithOccupiedGroup.level.find(",57,2,62,1") != std::string::npos);
    assert(preciseWithOccupiedGroup.level.find(",51,2,63,0.002;") != std::string::npos);

    const std::string occupiedLayers = "level-metadata;1,1,2,0,3,0,20,1;1,1,2,30,3,0,20,2;";
    const auto nextLayer = buildHoldAuto(occupiedLayers, trace, false);
    assert(nextLayer.ok);
    assert(nextLayer.level.find(",20,3,61,0;") != std::string::npos);
    assert(nextLayer.level.find(",36,1,20,3,165,-1;") != std::string::npos);

    const std::string gapLayers = "level-metadata;1,1,2,0,3,0,20,1;1,1,2,30,3,0,20,3;";
    const auto gapLayer = buildHoldAuto(gapLayers, trace, false);
    assert(gapLayer.ok);
    assert(gapLayer.level.find(",20,2,61,0;") != std::string::npos);

    const std::string invalidLayer = "level-metadata;1,1,2,0,3,0,20,invalid;";
    assert(!buildHoldAuto(invalidLayer, trace, false).ok);

    const auto emptyTrace = buildHoldAuto(original, {}, false);
    assert(!emptyTrace.ok);
    assert(emptyTrace.level.empty());

    const std::vector<InputTransition> dualTrace{
        {100.0, 180.0, true, false},
        {105.0, 185.0, true, true},
        {120.0, 200.0, false, false},
        {125.0, 205.0, false, true}
    };
    const auto dual = buildHoldAuto(original, dualTrace, true);
    assert(dual.ok);
    assert(dual.level.find(",165,-1") != std::string::npos);
    assert(dual.level.find(",199,-1") != std::string::npos);
    assert(dual.level.find(",165,1,4,1;") != std::string::npos);
    assert(dual.level.find(",199,1,4,1;") != std::string::npos);
    assert(!buildHoldAuto(original, dualTrace, false).ok);

    const std::vector<InputTransition> invalidTrace{
        {0.0, 0.0, true, false},
        {std::numeric_limits<double>::quiet_NaN(), 10.0, false, false}
    };
    assert(!buildHoldAuto(original, invalidTrace, false).ok);

    const std::vector<InputTransition> releaseFirst{
        {0.0, 0.0, false, false}
    };
    assert(!buildHoldAuto(original, releaseFirst, false).ok);

    const std::vector<InputTransition> repeatedPress{
        {0.0, 0.0, true, false},
        {10.0, 10.0, true, false}
    };
    assert(!buildHoldAuto(original, repeatedPress, false).ok);

    const std::vector<InputTransition> playerTwo{
        {0.0, 0.0, true, true}
    };
    assert(!buildHoldAuto(original, playerTwo, false).ok);

    LevelSnapshot snapshot;
    assert(snapshot.capture(original));
    assert(snapshot.isCaptured());
    assert(!snapshot.isConverted());
    assert(snapshot.markConverted(built.level));
    assert(snapshot.isConverted());
    assert(snapshot.converted() == built.level);

    std::string restored;
    assert(snapshot.restore(restored));
    assert(restored == original);
    assert(!snapshot.isConverted());
    assert(!snapshot.restore(restored));
    assert(!snapshot.capture(""));
    assert(snapshot.capture(original));
    snapshot.clear();
    assert(!snapshot.isCaptured());
    assert(!snapshot.isConverted());

    return 0;
}
