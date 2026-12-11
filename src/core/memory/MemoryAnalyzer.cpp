#include "MemoryAnalyzer.hpp"

#include <algorithm>
#include <cmath>

namespace geodan::memory {

namespace {

constexpr double kSliceWindowSec = 2.0;
constexpr double kSliceStepSec = 0.5;
constexpr double kMinDivergenceSec = 0.5;
constexpr double kMinVerticalSplitUnits = 45.0; // 1.5 blocks vertical separation
constexpr double kHumanSightreadSec = 0.32;     // ~320ms visual reaction threshold

double samplePathYAtTime(const hitboarder::CandidatePath& path, double t) noexcept {
    if (path.timeline.empty()) return 0.0;
    if (t <= path.timeline.front().timeSec) return path.timeline.front().y;
    if (t >= path.timeline.back().timeSec) return path.timeline.back().y;

    auto it = std::lower_bound(
        path.timeline.begin(),
        path.timeline.end(),
        t,
        [](const hitboarder::PlayerState& s, double timeVal) { return s.timeSec < timeVal; }
    );
    if (it == path.timeline.begin()) return it->y;
    if (it == path.timeline.end()) return path.timeline.back().y;

    const auto& p1 = *(it - 1);
    const auto& p2 = *it;
    const double span = p2.timeSec - p1.timeSec;
    if (span <= 1e-6) return p1.y;
    const double alpha = (t - p1.timeSec) / span;
    return p1.y + alpha * (p2.y - p1.y);
}

bool pathDetoursForCoin(
    const hitboarder::CandidatePath& path,
    const std::vector<hitboarder::InteractiveObject>& interactives
) noexcept {
    if (path.collectsCoin) return true;

    for (const auto& inter : interactives) {
        if (inter.kind != hitboarder::InteractiveKind::SecretOrUserCoin) continue;
        for (const auto& st : path.timeline) {
            if (st.outerHitbox().intersects(inter.bounds)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

MemoryReport MemoryAnalyzer::analyze(
    const hitboarder::HitboarderSummary& hitboarderSummary
) {
    MemoryReport report;

    if (hitboarderSummary.candidatePaths.empty() ||
        hitboarderSummary.status == hitboarder::AnalysisStatus::UnsupportedPlatformer ||
        hitboarderSummary.status == hitboarder::AnalysisStatus::EmptyLevel ||
        hitboarderSummary.status == hitboarder::AnalysisStatus::ImpossibleOrNoPathFound) {
        report.isValid = false;
        report.statusMessage = "MemoryAnalyzer skipped: no valid Hitboarder candidate paths.";
        return report;
    }

    report.totalCandidatePaths = static_cast<uint32_t>(hitboarderSummary.candidatePaths.size());

    classifyCandidateRoutes(hitboarderSummary, report);
    computeMemorySlices(hitboarderSummary, report);

    report.isValid = true;
    report.statusMessage = "Memory and sightreadability analysis completed.";
    return report;
}

void MemoryAnalyzer::classifyCandidateRoutes(
    const hitboarder::HitboarderSummary& summary,
    MemoryReport& report
) {
    size_t anchorIdx = 0;
    bool foundCleanAnchor = false;

    for (size_t i = 0; i < summary.candidatePaths.size(); ++i) {
        const auto& p = summary.candidatePaths[i];
        const bool isCoin = pathDetoursForCoin(p, summary.interactives);
        if (!p.isLikelySecretWay && !isCoin) {
            anchorIdx = i;
            foundCleanAnchor = true;
            break;
        }
    }

    if (!foundCleanAnchor) {
        for (size_t i = 0; i < summary.candidatePaths.size(); ++i) {
            if (!summary.candidatePaths[i].isLikelySecretWay) {
                anchorIdx = i;
                foundCleanAnchor = true;
                break;
            }
        }
    }

    const auto& anchorPath = summary.candidatePaths[anchorIdx];
    report.mainIntendedPath = anchorPath;

    uint32_t nonCoinPaths = 0;
    uint32_t coinRoutes = 0;

    for (size_t i = 0; i < summary.candidatePaths.size(); ++i) {
        const auto& p = summary.candidatePaths[i];
        ClassifiedRoute cr;
        cr.candidatePathId = p.pathId;

        if (i == anchorIdx) {
            cr.classification = RouteClassification::MainIntended;
            nonCoinPaths++;
            report.classifiedRoutes.push_back(cr);
            continue;
        }

        if (p.isLikelySecretWay) {
            cr.classification = RouteClassification::SecretWayBypass;
            report.classifiedRoutes.push_back(cr);
            continue;
        }

        double divergentTime = 0.0;
        double maxDy = 0.0;
        const double dtSample = 0.05;
        const double maxT = std::max(anchorPath.timeline.back().timeSec, p.timeline.back().timeSec);

        for (double t = 0.0; t <= maxT; t += dtSample) {
            const double dy = std::abs(samplePathYAtTime(p, t) - samplePathYAtTime(anchorPath, t));
            if (dy > maxDy) maxDy = dy;
            if (dy >= kMinVerticalSplitUnits) {
                divergentTime += dtSample;
            }
        }

        cr.divergenceDurationSec = divergentTime;
        cr.maxVerticalSeparation = maxDy;

        const bool isCoin = pathDetoursForCoin(p, summary.interactives);
        if (isCoin) {
            cr.classification = RouteClassification::CoinRoute;
            coinRoutes++;
        } else if (divergentTime >= kMinDivergenceSec) {
            cr.classification = RouteClassification::AlternateDivergentRoute;
            nonCoinPaths++;
        } else {
            cr.classification = RouteClassification::MainIntended;
        }

        report.classifiedRoutes.push_back(cr);
    }

    report.coinRouteCount = coinRoutes;
    report.viableNonCoinPathCount = std::max<uint32_t>(1, nonCoinPaths);
}

void MemoryAnalyzer::computeMemorySlices(
    const hitboarder::HitboarderSummary& summary,
    MemoryReport& report
) {
    const auto& mainPath = report.mainIntendedPath;
    if (mainPath.timeline.empty()) return;

    const double totalDuration = std::max(kSliceWindowSec, summary.metadata.estimatedDurationSec);
    uint32_t sliceIdx = 0;
    double sumStrain = 0.0;
    double maxStrain = 0.0;

    for (double tStart = 0.0; tStart < totalDuration; tStart += kSliceStepSec) {
        const double tEnd = tStart + kSliceWindowSec;

        double xStart = mainPath.timeline.front().x;
        double xEnd = mainPath.timeline.back().x;
        bool foundStart = false;

        for (const auto& st : mainPath.timeline) {
            if (st.timeSec >= tStart && !foundStart) {
                xStart = st.x;
                foundStart = true;
            }
            if (st.timeSec <= tEnd) {
                xEnd = st.x;
            } else {
                break;
            }
        }

        MemorySlice slice;
        slice.sliceIndex = sliceIdx++;
        slice.startTimeSec = tStart;
        slice.endTimeSec = tEnd;

        uint32_t activeBranches = 1;
        for (const auto& cr : report.classifiedRoutes) {
            if (cr.classification != RouteClassification::AlternateDivergentRoute) continue;
            const auto& altPath = summary.candidatePaths[cr.candidatePathId];
            const double tMid = 0.5 * (tStart + tEnd);
            const double dy = std::abs(
                samplePathYAtTime(altPath, tMid) - samplePathYAtTime(mainPath, tMid)
            );
            if (dy >= kMinVerticalSplitUnits) {
                activeBranches++;
            }
        }
        slice.activeNonCoinBranches = activeBranches;

        uint32_t invisCount = 0;
        for (const auto& border : summary.borders) {
            if (!border.isReachable) continue;
            if (border.bounds.maxX < xStart || border.bounds.minX > xEnd) continue;
            if (border.isInvisibleOrAlphaZero) {
                invisCount++;
            }
        }
        slice.invisibleHazardCount = invisCount;

        uint32_t lateTraps = 0;
        for (const auto& inter : summary.interactives) {
            if (inter.bounds.maxX < xStart || inter.bounds.minX > xEnd) continue;
            if (inter.kind == hitboarder::InteractiveKind::Trigger ||
                inter.kind == hitboarder::InteractiveKind::MoveTrigger ||
                inter.kind == hitboarder::InteractiveKind::ToggleTrigger) {
                if ((inter.triggerAlpha <= 0.15 || !inter.toggleActivate ||
                     std::abs(inter.moveDx) > 0.1 || std::abs(inter.moveDy) > 0.1) &&
                    inter.triggerDurationMs <= 250) {
                    lateTraps++;
                }
            }
        }
        slice.lateTriggerTrapCount = lateTraps;

        for (const auto& portal : summary.portals) {
            if (portal.bounds.maxX < xStart || portal.bounds.minX > xEnd) continue;
            if (portal.kind == hitboarder::PortalKind::TeleportIn ||
                portal.kind == hitboarder::PortalKind::MirrorOn) {
                slice.hasBlindTransition = true;
            }
        }

        bool hasBlindInput = false;
        for (size_t wi = 1; wi < mainPath.inputWindows.size(); ++wi) {
            const auto& prevWin = mainPath.inputWindows[wi - 1];
            const auto& currWin = mainPath.inputWindows[wi];
            if (currWin.timeSec < tStart || currWin.timeSec > tEnd) continue;
            if (currWin.gamemode != prevWin.gamemode &&
                (currWin.timeSec - prevWin.timeSec) < kHumanSightreadSec) {
                hasBlindInput = true;
                break;
            }
        }

        double rawStrain = 0.0;
        if (activeBranches > 1) {
            rawStrain += 0.35 * static_cast<double>(activeBranches - 1);
        }
        rawStrain += 0.22 * static_cast<double>(invisCount);
        rawStrain += 0.25 * static_cast<double>(lateTraps);
        if (slice.hasBlindTransition) rawStrain += 0.20;
        if (hasBlindInput) rawStrain += 0.20;

        slice.memoryStrain = std::clamp(rawStrain, 0.0, 1.0);
        sumStrain += slice.memoryStrain;
        if (slice.memoryStrain > maxStrain) {
            maxStrain = slice.memoryStrain;
        }

        report.slices.push_back(slice);
    }

    if (!report.slices.empty()) {
        const double meanStrain = sumStrain / static_cast<double>(report.slices.size());
        report.overallMemoryStrain = std::clamp(0.45 * meanStrain + 0.55 * maxStrain, 0.0, 1.0);
        report.peakMemoryStrain = maxStrain;
    }

    report.isNonSightreadable = (report.overallMemoryStrain >= 0.35) ||
                                (report.viableNonCoinPathCount >= 2 && report.peakMemoryStrain >= 0.45);
}

} // namespace geodan::memory
