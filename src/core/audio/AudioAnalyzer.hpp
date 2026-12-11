#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace geodan::audio {

class AudioAnalyzer {
public:
    // Extracts sorted acoustic beat/onset timestamps (in seconds, adjusted by songOffsetSec)
    // from a local .mp3, .ogg, or .wav audio file. Returns empty if file is missing/unreadable.
    [[nodiscard]] static std::vector<double> extractBeatTimestamps(
        std::string_view audioFilePath,
        double songOffsetSec = 0.0,
        double maxDurationSec = 600.0
    );
};

} // namespace geodan::audio
