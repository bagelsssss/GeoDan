#pragma once

#include "../hitboarder/HitboarderTypes.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace geodan::memory {

enum class RouteClassification : uint8_t {
    MainIntended = 0,
    CoinRoute,
    AlternateDivergentRoute,
    SecretWayBypass
};

struct ClassifiedRoute {
    uint32_t candidatePathId = 0;
    RouteClassification classification = RouteClassification::MainIntended;
    double divergenceDurationSec = 0.0;
    double maxVerticalSeparation = 0.0;
};

struct MemorySlice {
    uint32_t sliceIndex = 0;
    double startTimeSec = 0.0;
    double endTimeSec = 0.0;
    double memoryStrain = 0.0;          // Normalized [0.0, 1.0] strain for this window
    uint32_t activeNonCoinBranches = 1;
    uint32_t invisibleHazardCount = 0;
    uint32_t lateTriggerTrapCount = 0;
    bool hasBlindTransition = false;
};

struct MemoryReport {
    bool isValid = false;
    std::string statusMessage;

    // Route counts (coin routes excluded from memory path count)
    uint32_t totalCandidatePaths = 0;
    uint32_t coinRouteCount = 0;
    uint32_t viableNonCoinPathCount = 0;

    // Aggregate sightreadability & Memory skillset metrics
    double overallMemoryStrain = 0.0;   // [0.0, 1.0] summary score
    double peakMemoryStrain = 0.0;      // [0.0, 1.0] worst slice
    bool isNonSightreadable = false;    // True when traps/fake routes exceed sightread threshold

    std::vector<ClassifiedRoute> classifiedRoutes;
    std::vector<MemorySlice> slices;    // 2.0s windows stepping every 0.5s (aligned with GDodc'd)

    // Canonical main route handed off to GDodc'd and Dan Analyzer
    hitboarder::CandidatePath mainIntendedPath{};
};

} // namespace geodan::memory
