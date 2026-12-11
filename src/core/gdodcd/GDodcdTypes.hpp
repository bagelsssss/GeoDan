#pragma once

#include "../hitboarder/HitboarderTypes.hpp"
#include "../memory/MemoryTypes.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace geodan::gdodcd {

enum class SkillsetId : uint8_t {
    Overall = 0,
    TwoPlayer,      // 2P
    Circles,
    Clicksync,
    FastPaced,      // Fast-Paced
    Timings,
    Chokepoints,
    Unbalanced,
    Learny,
    Memory,
    HighCPS,        // High CPS
    Gimmicky,
    Flow,
    SlowPaced,      // Slow-Paced
    Bossfight,
    Mirror,
    NerveControl,   // Nerve Control
    Cube,
    Ship,
    Ball,
    UFO,
    Wave,
    Robot,
    Spider,
    OldSwing,       // Old Swing
    NewSwing,       // New Swing
    Duals,
    Count
};

inline constexpr size_t kSkillsetCount = static_cast<size_t>(SkillsetId::Count);

inline constexpr bool isGamemodeSkillset(SkillsetId id) noexcept {
    switch (id) {
        case SkillsetId::Cube:
        case SkillsetId::Ship:
        case SkillsetId::Ball:
        case SkillsetId::UFO:
        case SkillsetId::Wave:
        case SkillsetId::Robot:
        case SkillsetId::Spider:
        case SkillsetId::OldSwing:
        case SkillsetId::NewSwing:
            return true;
        default:
            return false;
    }
}

inline constexpr std::string_view skillsetName(SkillsetId id) noexcept {
    switch (id) {
        case SkillsetId::Overall:      return "Overall";
        case SkillsetId::TwoPlayer:    return "2P";
        case SkillsetId::Circles:      return "Circles";
        case SkillsetId::Clicksync:    return "Clicksync";
        case SkillsetId::FastPaced:    return "Fast-Paced";
        case SkillsetId::Timings:      return "Timings";
        case SkillsetId::Chokepoints:  return "Chokepoints";
        case SkillsetId::Unbalanced:   return "Unbalanced";
        case SkillsetId::Learny:       return "Learny";
        case SkillsetId::Memory:       return "Memory";
        case SkillsetId::HighCPS:      return "High CPS";
        case SkillsetId::Gimmicky:     return "Gimmick";
        case SkillsetId::Flow:         return "Flow";
        case SkillsetId::SlowPaced:    return "Slow-Paced";
        case SkillsetId::Bossfight:    return "Bossfight";
        case SkillsetId::Mirror:       return "Mirror";
        case SkillsetId::NerveControl: return "Nerve Control";
        case SkillsetId::Cube:         return "Cube";
        case SkillsetId::Ship:         return "Ship";
        case SkillsetId::Ball:         return "Ball";
        case SkillsetId::UFO:          return "UFO";
        case SkillsetId::Wave:         return "Wave";
        case SkillsetId::Robot:        return "Robot";
        case SkillsetId::Spider:       return "Spider";
        case SkillsetId::OldSwing:     return "Old Swing";
        case SkillsetId::NewSwing:     return "New Swing";
        case SkillsetId::Duals:        return "Duals";
        case SkillsetId::Count:        break;
    }
    return "Unknown";
}

enum class LengthTag : uint8_t {
    Short = 0,  // < 0:30
    Medium,     // 0:30 - 0:59
    Long,       // 1:00 - 1:59
    XL,         // 2:00 - 2:59
    XXL,        // 3:00 - 4:59
    XXLPlus     // 5:00+
};

inline constexpr std::string_view lengthTagName(LengthTag tag) noexcept {
    switch (tag) {
        case LengthTag::Short:   return "Short";
        case LengthTag::Medium:  return "Medium";
        case LengthTag::Long:    return "Long";
        case LengthTag::XL:      return "XL";
        case LengthTag::XXL:     return "XXL";
        case LengthTag::XXLPlus: return "XXL+";
    }
    return "Short";
}

struct SkillsetBar {
    SkillsetId id = SkillsetId::Overall;
    double score = 0.0;
    double activeTimeSec = 0.0;
    std::vector<double> sliceGraph; // Per-slice difficulty curve for this skillset/gamemode
};

struct DemandSlice {
    uint32_t sliceIndex = 0;
    double startTimeSec = 0.0;
    double endTimeSec = 0.0;
    double sliceDemand = 0.0;
    double timingDemand = 0.0;
    double cpsDemand = 0.0;
    double speedDemand = 0.0;
    double flowDemand = 0.0;
    double memoryDemand = 0.0;
    double slowPacedDemand = 0.0;
    double clicksyncDemand = 0.0;
    double circlesDemand = 0.0;
    double gimmickDemand = 0.0;
    double bossfightDemand = 0.0;
    double unbalancedDemand = 0.0;
    double chokepointDemand = 0.0;
    double nerveDemand = 0.0;
    double learnyDemand = 0.0;
    hitboarder::Gamemode dominantMode = hitboarder::Gamemode::Cube;
    bool hasDual = false;
};

struct GDodcdOptions {
    std::vector<double> audioBeatTimestampsSec;
};

struct GDodcdProfile {
    bool isValid = false;
    std::string statusMessage;

    double overallDemand = 0.0;
    double analysisDurationSec = 0.0;

    SkillsetId mainSkillset = SkillsetId::Overall;
    bool hasSecondarySkillset = false;
    SkillsetId secondarySkillset = SkillsetId::Overall;

    std::array<SkillsetBar, kSkillsetCount> skillsetScores{};
    std::vector<DemandSlice> slices;

    LengthTag lengthTag = LengthTag::Short;
};

} // namespace geodan::gdodcd
