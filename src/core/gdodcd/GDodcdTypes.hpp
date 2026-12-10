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
    // Execution & Pacing Skillsets
    Timings,
    HighCPS,
    Chokepoints,
    FastPaced,
    Flow,
    Memory,
    NerveControl,
    // Gamemode Skillsets
    Cube,
    Ship,
    Ball,
    UFO,
    Wave,
    Robot,
    Spider,
    OldSwing,
    NewSwing,
    Duals,
    Count
};

inline constexpr size_t kSkillsetCount = static_cast<size_t>(SkillsetId::Count);

inline constexpr std::string_view skillsetName(SkillsetId id) noexcept {
    switch (id) {
        case SkillsetId::Overall:      return "Overall";
        case SkillsetId::Timings:      return "Timings";
        case SkillsetId::HighCPS:      return "High CPS";
        case SkillsetId::Chokepoints:  return "Chokepoints";
        case SkillsetId::FastPaced:    return "Fast-Paced";
        case SkillsetId::Flow:         return "Flow";
        case SkillsetId::Memory:       return "Memory";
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

enum class StyleTag : uint8_t {
    Circles = 0,
    Clicksync,
    SlowPaced,
    Unbalanced,
    Learny,
    Gimmicky,
    Bossfight,
    Mirror,
    TwoPlayer
};

inline constexpr std::string_view styleTagName(StyleTag tag) noexcept {
    switch (tag) {
        case StyleTag::Circles:    return "Circles";
        case StyleTag::Clicksync:  return "Clicksync";
        case StyleTag::SlowPaced:  return "Slow-Paced";
        case StyleTag::Unbalanced: return "Unbalanced";
        case StyleTag::Learny:     return "Learny";
        case StyleTag::Gimmicky:   return "Gimmicky";
        case StyleTag::Bossfight:  return "Bossfight";
        case StyleTag::Mirror:     return "Mirror";
        case StyleTag::TwoPlayer:  return "2P";
    }
    return "Unknown";
}

struct SkillsetBar {
    SkillsetId id = SkillsetId::Overall;
    double score = 0.0;                 // Uncapped MinaCalc-style skillset rating
    double activeTimeSec = 0.0;         // Seconds this skillset/gamemode was active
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
    hitboarder::Gamemode dominantMode = hitboarder::Gamemode::Cube;
    bool hasDual = false;
};

struct GDodcdOptions {
    // Optional song beat/onset timestamps (in seconds) when local audio is cached.
    // If empty, Clicksync evaluation is gracefully skipped.
    std::vector<double> audioBeatTimestampsSec;
};

struct GDodcdProfile {
    bool isValid = false;
    std::string statusMessage;

    // Uncapped MinaCalc-style overall rating (stylized as "Overall Difficulty" in UI)
    double overallDemand = 0.0;

    SkillsetId mainSkillset = SkillsetId::Overall;
    bool hasSecondarySkillset = false;
    SkillsetId secondarySkillset = SkillsetId::Overall;

    std::array<SkillsetBar, kSkillsetCount> skillsetScores{};
    std::vector<DemandSlice> slices;

    LengthTag lengthTag = LengthTag::Short;
    std::vector<StyleTag> styleTags;
};

} // namespace geodan::gdodcd
