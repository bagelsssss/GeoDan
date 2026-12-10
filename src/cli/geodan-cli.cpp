#include "../core/hitboarder/HitboarderAnalyzer.hpp"
#include "../core/memory/MemoryAnalyzer.hpp"
#include "../core/gdodcd/GDodcdAnalyzer.hpp"
#include "../core/dan/DanAnalyzer.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

using namespace geodan::hitboarder;
using namespace geodan::memory;
using namespace geodan::gdodcd;
using namespace geodan::dan;

int main(int argc, char** argv) {
    std::string rawLevel =
        "kA2,0,kA3,0,kA4,0,kA22,0;"
        "1,8,2,240,3,15;"          // Floor spike
        "1,202,2,420,3,45;"        // 2x Speed portal
        "1,13,2,510,3,45;"         // Ship portal
        "1,1,2,720,3,15;"          // Lower block
        "1,1,2,720,3,195;"         // Upper block
        "1,660,2,930,3,45;"        // Wave portal
        "1,8,2,1140,3,15;"         // Floor spike in Wave
        "1,1,2,1350,3,15;";        // End marker

    std::string levelName = "Synthetic_Full_Pipeline";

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

    // Stage 1: Hitboarder Analyzer
    HitboarderSummary hb = HitboarderAnalyzer::analyze(rawLevel, 0, levelName);
    // Stage 2: Memory Analyzer
    MemoryReport mem = MemoryAnalyzer::analyze(hb);
    // Stage 3 & Stage 4: Independent Parallel Engines
    GDodcdProfile gdodcd = GDodcdAnalyzer::analyze(hb, mem);
    DanResult dan = DanAnalyzer::analyze(hb, mem);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "=== GeoDan Full 4-Stage Pipeline Verification ===\n";
    std::cout << "Level:               " << hb.metadata.levelName << "\n";
    std::cout << "Dan Score:           " << dan.danScore << " (" << dan.displayLabel << ")\n";
    std::cout << "Dan Badge Asset:     " << dan.badgeFilename << "\n";
    std::cout << "Overall Difficulty:  " << gdodcd.overallDemand << " (GDodc'd Demand)\n";
    std::cout << "Main Skillset:       " << skillsetName(gdodcd.mainSkillset) << "\n";
    if (gdodcd.hasSecondarySkillset) {
        std::cout << "Secondary Skillset:  " << skillsetName(gdodcd.secondarySkillset) << "\n";
    }
    std::cout << "Length Tag:          " << lengthTagName(gdodcd.lengthTag) << "\n";
    std::cout << "Non-Sightreadable:   " << (mem.isNonSightreadable ? "YES" : "NO") << "\n";

    return 0;
}
