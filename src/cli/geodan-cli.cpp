#include "../core/hitboarder/LevelParser.hpp"
#include "../core/hitboarder/PhysicsEngine.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace geodan::hitboarder;

int main(int argc, char** argv) {
    // Multi-gamemode test level:
    // Cube jump over floor spike + unreachable high spike -> 2x Speed -> Ship corridor -> Wave -> End
    std::string rawLevel =
        "kA2,0,kA3,0,kA4,0,kA22,0;"
        "1,8,2,240,3,15;"          // Floor spike at x=240 (must jump)
        "1,8,2,240,3,270;"         // High hanging spike at y=270 (unreachable by jump)
        "1,202,2,420,3,45;"        // 2x Speed portal
        "1,13,2,510,3,45;"         // Ship portal
        "1,1,2,720,3,15;"          // Lower block in Ship section
        "1,1,2,720,3,195;"         // Upper block in Ship section
        "1,660,2,930,3,45;"        // Wave portal
        "1,8,2,1140,3,15;"         // Floor spike in Wave section
        "1,1,2,1350,3,15;";        // End marker block

    std::string levelName = "Synthetic_240TPS_Course";

    if (argc > 1) {
        std::ifstream file(argv[1]);
        if (!file) {
            std::cerr << "Failed to open level file: " << argv[1] << "\n";
            return 1;
        }
        std::ostringstream ss;
        ss << file.rdbuf();
        rawLevel = ss.str();
        levelName = argv[1];
    }

    HitboarderSummary summary = LevelParser::parseRawLevelString(rawLevel, 0, levelName);
    PhysicsEngine::solveLevel(summary);

    std::cout << "=== GeoDan Hitboarder Step 2 (240 TPS Beam Search) ===\n";
    std::cout << "Level:            " << summary.metadata.levelName << "\n";
    std::cout << "Status:           " << summary.statusMessage << "\n";
    std::cout << "Est. Duration:    " << summary.metadata.estimatedDurationSec << " s\n";
    std::cout << "Candidate Paths:  " << summary.candidatePaths.size() << "\n";

    if (!summary.candidatePaths.empty()) {
        const auto& mainPath = summary.candidatePaths.front();
        std::cout << "Main Path Strain: " << mainPath.totalStrain << "\n";
        std::cout << "Detected Clicks:  " << mainPath.inputWindows.size() << "\n";
        std::cout << "Timeline Samples: " << mainPath.timeline.size() << "\n\n";
    }

    std::cout << "Border Reachability & Closest Clearance:\n";
    for (const auto& b : summary.borders) {
        std::cout << "  [Obj #" << b.objectIndex << " id=" << b.objectId
                  << " x=" << b.bounds.centerX() << " y=" << b.bounds.centerY() << "] "
                  << (b.isReachable ? "REACHABLE" : "UNREACHABLE")
                  << " | minClearance=" << b.minPlayerClearance << " u\n";
    }

    return 0;
}
