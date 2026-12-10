#include "../core/hitboarder/HitboarderAnalyzer.hpp"
#include "../core/memory/MemoryAnalyzer.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

using namespace geodan::hitboarder;
using namespace geodan::memory;

int main(int argc, char** argv) {
    std::string rawLevel =
        "kA2,0,kA3,0,kA4,0,kA22,0;"
        "1,8,2,240,3,15;"                      // Floor spike
        "1,1329,2,420,3,105;"                  // Elevated User Coin (coin route)
        "1,1,2,780,3,15,57,10;"                // Solid block on Group 10
        "1,1007,2,720,3,90,51,10,10,0.05,35,0;" // Alpha trigger -> Group 10 opacity 0 in 50ms
        "1,45,2,960,3,45;"                     // Mirror On portal
        "1,1,2,1260,3,15;";                    // End marker block

    std::string levelName = "Synthetic_Memory_Test";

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

    HitboarderSummary hb = HitboarderAnalyzer::analyze(rawLevel, 0, levelName);
    MemoryReport mem = MemoryAnalyzer::analyze(hb);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "=== GeoDan Pipeline: Hitboarder + Memory Analyzer ===\n";
    std::cout << "Level:                  " << hb.metadata.levelName << "\n";
    std::cout << "Hitboarder Status:      " << hb.statusMessage << "\n";
    std::cout << "Memory Status:          " << mem.statusMessage << "\n";
    std::cout << "Candidate Paths Total:  " << mem.totalCandidatePaths << "\n";
    std::cout << "Coin Routes Filtered:   " << mem.coinRouteCount << "\n";
    std::cout << "Non-Coin Viable Paths:  " << mem.viableNonCoinPathCount << "\n";
    std::cout << "Overall Memory Strain:  " << mem.overallMemoryStrain << "\n";
    std::cout << "Peak Memory Strain:     " << mem.peakMemoryStrain << "\n";
    std::cout << "Non-Sightreadable Flag: " << (mem.isNonSightreadable ? "YES" : "NO") << "\n";
    std::cout << "Main Intended Clicks:   " << mem.mainIntendedPath.inputWindows.size() << "\n";

    return 0;
}
