#include "../core/hitboarder/HitboarderAnalyzer.hpp"
#include "../core/memory/MemoryAnalyzer.hpp"
#include "../core/gdodcd/GDodcdAnalyzer.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

using namespace geodan::hitboarder;
using namespace geodan::memory;
using namespace geodan::gdodcd;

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

    std::string levelName = "Synthetic_GDodcd_Test";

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
    GDodcdProfile gdodcd = GDodcdAnalyzer::analyze(hb, mem);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "=== GeoDan Pipeline: Stages 1 -> 3 (GDodc'd Profile) ===\n";
    std::cout << "Level:               " << hb.metadata.levelName << "\n";
    std::cout << "Overall Difficulty:  " << gdodcd.overallDemand << " (Demand)\n";
    std::cout << "Main Skillset:       " << skillsetName(gdodcd.mainSkillset) << "\n";
    if (gdodcd.hasSecondarySkillset) {
        std::cout << "Secondary Skillset:  " << skillsetName(gdodcd.secondarySkillset) << "\n";
    }
    std::cout << "Length Tag:          " << lengthTagName(gdodcd.lengthTag) << "\n";
    std::cout << "Style Tags:          ";
    if (gdodcd.styleTags.empty()) {
        std::cout << "None";
    } else {
        for (size_t i = 0; i < gdodcd.styleTags.size(); ++i) {
            if (i > 0) std::cout << ", ";
            std::cout << styleTagName(gdodcd.styleTags[i]);
        }
    }
    std::cout << "\n\nSkillset Breakdown:\n";
    for (const auto& bar : gdodcd.skillsetScores) {
        if (bar.id == SkillsetId::Overall) continue;
        if (bar.score > 0.05) {
            std::cout << "  - " << std::left << std::setw(14) << skillsetName(bar.id)
                      << ": " << bar.score << "\n";
        }
    }

    return 0;
}
