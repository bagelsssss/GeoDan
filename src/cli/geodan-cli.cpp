#include "../core/GeoDanEngine.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace geodan;
using namespace geodan::hitboarder;
using namespace geodan::dan;

namespace {

void runBenchmarkSuite() {
    std::cout << "=== GeoDan Calibration & Badge Mapping Benchmark ===\n\n";

    // 1. Verify full 1.00 -> 100.00 Dan badge ladder mapping
    const std::vector<double> testScores = {
        1.00, 1.35, 1.55, 1.75, 1.95,
        5.50, 10.00, 10.90,
        11.00, 13.94, 15.60, 19.85,
        20.00, 20.45, 20.80, 45.00, 100.00, 150.00
    };

    std::cout << "Dan Ladder Badge Verification:\n";
    for (double sc : testScores) {
        DanResult r;
        DanAnalyzer::mapScoreToBadge(sc, r);
        std::cout << "  Input " << std::setw(6) << std::fixed << std::setprecision(2) << sc
                  << " -> Clamped: " << std::setw(6) << r.danScore
                  << " | " << std::left << std::setw(18) << r.displayLabel
                  << " | Asset: " << r.badgeFilename << std::right << "\n";
    }

    // 2. Verify end-to-end engine & persistence cache across synthetic tiers
    struct SyntheticCase {
        std::string name;
        std::string data;
    };

    std::vector<SyntheticCase> levels = {
        {
            "1st_Dan_Starter",
            "kA2,0,kA3,0,kA4,0,kA22,0;"
            "1,8,2,360,3,15;"
            "1,8,2,720,3,15;"
            "1,1,2,1080,3,15;"
        },
        {
            "Mid_Tier_Wave_Ship",
            "kA2,0,kA3,0,kA4,0,kA22,0;"
            "1,8,2,240,3,15;"
            "1,202,2,420,3,45;"
            "1,13,2,510,3,45;"
            "1,1,2,720,3,15;"
            "1,1,2,720,3,195;"
            "1,660,2,930,3,45;"
            "1,8,2,1140,3,15;"
            "1,1,2,1350,3,15;"
        }
    };

    std::cout << "\nSynthetic Level Pipeline Results:\n";
    for (size_t i = 0; i < levels.size(); ++i) {
        auto res = GeoDanEngine::get().evaluateSync(levels[i].data, static_cast<int64_t>(i + 1), levels[i].name);
        std::cout << "  [" << res.hitboarder.metadata.levelName << "] "
                  << "Dan: " << res.dan.danScore << " (" << res.dan.displayLabel << ", " << res.dan.badgeFilename << ") | "
                  << "OD: " << res.gdodcd.overallDemand << " | "
                  << "Main: " << gdodcd::skillsetName(res.gdodcd.mainSkillset) << "\n";
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--benchmark") {
        runBenchmarkSuite();
        return 0;
    }

    if (argc > 1) {
        std::ifstream file(argv[1]);
        if (!file) {
            std::cerr << "Failed to open level file: " << argv[1] << "\n";
            return 1;
        }
        std::ostringstream ss;
        ss << file.rdbuf();
        auto res = GeoDanEngine::get().evaluateSync(ss.str(), 0, argv[1]);

        std::cout << std::fixed << std::setprecision(2);
        std::cout << "Level:              " << res.hitboarder.metadata.levelName << "\n";
        if (res.dan.isValid) {
            std::cout << "Dan Score:          " << res.dan.danScore << " (" << res.dan.displayLabel << ")\n";
            std::cout << "Badge Asset:        " << res.dan.badgeFilename << "\n";
        } else {
            std::cout << "Dan Score:          not rated\n";
            std::cout << "Status:             " << res.hitboarder.statusMessage << "\n";
        }
        std::cout << "Overall Difficulty: " << res.gdodcd.overallDemand << "\n";
        std::cout << "Main Skillset:      " << gdodcd::skillsetName(res.gdodcd.mainSkillset) << "\n";
        std::cout << "Length:             " << gdodcd::lengthTagName(res.gdodcd.lengthTag) << "\n";
        return 0;
    }

    runBenchmarkSuite();
    return 0;
}
