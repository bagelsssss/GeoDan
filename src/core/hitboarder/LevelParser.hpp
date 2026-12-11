#pragma once

#include "HitboarderTypes.hpp"
#include <string_view>

namespace geodan::hitboarder {

class LevelParser {
public:
    // Parses raw uncompressed GD level string (header keys + ';' separated objects)
    // and populates metadata, Red/Blue borders, portals, and interactives.
    [[nodiscard]] static HitboarderSummary parseRawLevelString(
        std::string_view rawLevelData,
        int64_t levelId = 0,
        std::string_view levelName = ""
    );

private:
    static uint64_t computeFNV1a64(std::string_view data) noexcept;
    static void parseHeaderTokens(std::string_view headerSegment, LevelMetadata& outMeta);
    static void parseObjectTokens(
        std::string_view objectSegment,
        uint32_t objectIndex,
        HitboarderSummary& outSummary
    );
    static void classifyObject(
        int32_t id,
        double x,
        double y,
        double scale,
        double rotationDeg,
        int32_t groupId,
        int32_t targetGroupId,
        int32_t linkId,
        bool isNoTouch,
        bool isPassable,
        bool isHighDetail,
        double triggerDurationSec,
        double triggerAlpha,
        double moveDx,
        double moveDy,
        bool toggleActivate,
        uint32_t objectIndex,
        HitboarderSummary& outSummary
    );
    static void applyModifierBlocks(HitboarderSummary& summary);
    static void estimateDuration(HitboarderSummary& summary);
};

} // namespace geodan::hitboarder
