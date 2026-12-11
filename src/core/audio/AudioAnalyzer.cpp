#include "AudioAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <vector>

namespace geodan::audio {

namespace {

uint64_t readLE64(const uint8_t* p) noexcept {
    uint64_t val = 0;
    for (int i = 0; i < 8; ++i) {
        val |= static_cast<uint64_t>(p[i]) << (i * 8);
    }
    return val;
}

uint32_t readLE32(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

uint16_t readLE16(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) |
           (static_cast<uint16_t>(p[1]) << 8);
}

// Compute onset timestamps from a 1D energy envelope sampled every frameStepSec
std::vector<double> detectOnsetsFromEnvelope(
    const std::vector<double>& energy,
    double frameStepSec,
    double songOffsetSec,
    double maxDurationSec
) {
    std::vector<double> onsets;
    if (energy.size() < 8) return onsets;

    // 1. Positive spectral/energy flux (first-order difference)
    std::vector<double> flux(energy.size(), 0.0);
    for (size_t i = 1; i < energy.size(); ++i) {
        flux[i] = std::max(0.0, energy[i] - energy[i - 1]);
    }

    // 2. Adaptive local threshold (sliding ~0.4s window) + peak picking
    const size_t halfWin = std::max<size_t>(2, static_cast<size_t>(std::round(0.20 / frameStepSec)));
    const size_t minGapFrames = std::max<size_t>(1, static_cast<size_t>(std::round(0.065 / frameStepSec)));

    size_t lastPeakFrame = 0;
    bool hasLastPeak = false;

    for (size_t i = 1; i + 1 < flux.size(); ++i) {
        if (flux[i] <= 0.0 || flux[i] < flux[i - 1] || flux[i] < flux[i + 1]) {
            continue;
        }

        const size_t wStart = (i > halfWin) ? (i - halfWin) : 0;
        const size_t wEnd = std::min(flux.size(), i + halfWin + 1);
        double localSum = 0.0;
        for (size_t k = wStart; k < wEnd; ++k) {
            localSum += flux[k];
        }
        const double localMean = localSum / static_cast<double>(wEnd - wStart);

        if (flux[i] > localMean * 1.65 && flux[i] > 1e-4) {
            if (!hasLastPeak || (i - lastPeakFrame) >= minGapFrames) {
                const double rawTime = static_cast<double>(i) * frameStepSec - songOffsetSec;
                if (rawTime >= 0.0 && rawTime <= maxDurationSec) {
                    onsets.push_back(rawTime);
                    lastPeakFrame = i;
                    hasLastPeak = true;
                }
            }
        }
    }

    return onsets;
}

std::vector<double> parseWavOnsets(
    const std::vector<uint8_t>& bytes,
    double songOffsetSec,
    double maxDurationSec
) {
    if (bytes.size() < 44) return {};
    if (bytes[0] != 'R' || bytes[1] != 'I' || bytes[2] != 'F' || bytes[3] != 'F') return {};

    uint16_t channels = 1;
    uint32_t sampleRate = 44100;
    uint16_t bitsPerSample = 16;
    size_t dataOffset = 0;
    size_t dataSize = 0;

    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const uint32_t chunkSize = readLE32(&bytes[pos + 4]);
        if (bytes[pos] == 'f' && bytes[pos + 1] == 'm' && bytes[pos + 2] == 't' && bytes[pos + 3] == ' ') {
            if (pos + 24 <= bytes.size()) {
                channels = std::max<uint16_t>(1, readLE16(&bytes[pos + 10]));
                sampleRate = std::max<uint32_t>(8000, readLE32(&bytes[pos + 12]));
                bitsPerSample = readLE16(&bytes[pos + 22]);
            }
        } else if (bytes[pos] == 'd' && bytes[pos + 1] == 'a' && bytes[pos + 2] == 't' && bytes[pos + 3] == 'a') {
            dataOffset = pos + 8;
            dataSize = std::min<size_t>(chunkSize, bytes.size() - dataOffset);
            break;
        }
        pos += 8 + static_cast<size_t>(chunkSize);
    }

    if (dataOffset == 0 || dataSize == 0 || bitsPerSample != 16) return {};

    const size_t bytesPerFrame = static_cast<size_t>(channels) * 2;
    const size_t totalFrames = dataSize / bytesPerFrame;
    const size_t hopSamples = std::max<size_t>(1, sampleRate / 50); // 20ms hop
    std::vector<double> energy;
    energy.reserve(totalFrames / hopSamples + 1);

    for (size_t f = 0; f + hopSamples <= totalFrames; f += hopSamples) {
        double sumSq = 0.0;
        for (size_t s = 0; s < hopSamples; ++s) {
            const size_t idx = dataOffset + (f + s) * bytesPerFrame;
            const int16_t sample = static_cast<int16_t>(readLE16(&bytes[idx]));
            const double norm = static_cast<double>(sample) / 32768.0;
            sumSq += norm * norm;
        }
        energy.push_back(std::sqrt(sumSq / static_cast<double>(hopSamples)));
    }

    return detectOnsetsFromEnvelope(energy, 0.020, songOffsetSec, maxDurationSec);
}

std::vector<double> parseMp3FrameOnsets(
    const std::vector<uint8_t>& bytes,
    double songOffsetSec,
    double maxDurationSec
) {
    static constexpr int kBitratesV1L3[16] = {
        0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0
    };
    static constexpr int kSampleRatesV1[4] = { 44100, 48000, 32000, 0 };

    size_t pos = 0;
    // Skip ID3v2 tag if present
    if (bytes.size() >= 10 && bytes[0] == 'I' && bytes[1] == 'D' && bytes[2] == '3') {
        const uint32_t tagSize =
            ((static_cast<uint32_t>(bytes[6]) & 0x7F) << 21) |
            ((static_cast<uint32_t>(bytes[7]) & 0x7F) << 14) |
            ((static_cast<uint32_t>(bytes[8]) & 0x7F) << 7) |
            (static_cast<uint32_t>(bytes[9]) & 0x7F);
        pos = std::min(bytes.size(), static_cast<size_t>(10 + tagSize));
    }

    std::vector<double> energy;
    energy.reserve(bytes.size() / 417 + 16);
    double frameStepSec = 1152.0 / 44100.0;

    while (pos + 4 <= bytes.size()) {
        if (bytes[pos] != 0xFF || (bytes[pos + 1] & 0xE0) != 0xE0) {
            pos++;
            continue;
        }

        const uint8_t b1 = bytes[pos + 1];
        const uint8_t b2 = bytes[pos + 2];
        const int versionBits = (b1 >> 3) & 0x03;
        const int layerBits = (b1 >> 1) & 0x03;
        const int brIdx = (b2 >> 4) & 0x0F;
        const int srIdx = (b2 >> 2) & 0x03;
        const int padding = (b2 >> 1) & 0x01;

        if (versionBits == 1 || layerBits != 1 || brIdx == 0 || brIdx == 15 || srIdx == 3) {
            pos++;
            continue;
        }

        const int sampleRate = (versionBits == 3) ? kSampleRatesV1[srIdx] : (kSampleRatesV1[srIdx] / 2);
        const int bitrate = (versionBits == 3) ? (kBitratesV1L3[brIdx] * 1000) : (kBitratesV1L3[brIdx] * 500);
        const int samplesPerFrame = (versionBits == 3) ? 1152 : 576;
        const size_t frameLen = static_cast<size_t>((samplesPerFrame / 8) * bitrate / sampleRate + padding);

        if (frameLen < 24 || pos + frameLen > bytes.size()) {
            break;
        }

        frameStepSec = static_cast<double>(samplesPerFrame) / static_cast<double>(sampleRate);

        // Compute transient energy proxy from frame bitrate + high-frequency byte variance
        double diffSum = 0.0;
        const size_t bodyStart = pos + 20;
        const size_t bodyEnd = pos + frameLen;
        for (size_t k = bodyStart + 1; k < bodyEnd; ++k) {
            diffSum += std::abs(static_cast<int>(bytes[k]) - static_cast<int>(bytes[k - 1]));
        }
        const double meanDiff = (bodyEnd > bodyStart + 1)
            ? (diffSum / static_cast<double>(bodyEnd - bodyStart - 1))
            : 0.0;
        const double frameEnergy = (static_cast<double>(bitrate) / 320000.0) * 0.45 + (meanDiff / 128.0) * 0.55;
        energy.push_back(frameEnergy);

        pos += frameLen;
    }

    return detectOnsetsFromEnvelope(energy, frameStepSec, songOffsetSec, maxDurationSec);
}

std::vector<double> parseOggOnsets(
    const std::vector<uint8_t>& bytes,
    double songOffsetSec,
    double maxDurationSec
) {
    constexpr double kFrameStepSec = 0.020; // Uniform 20ms grid
    uint32_t sampleRate = 44100;
    uint64_t prevGranule = 0;
    bool hasPrevGranule = false;

    std::vector<double> energy;
    energy.reserve(static_cast<size_t>(maxDurationSec / kFrameStepSec) + 32);

    size_t pos = 0;
    while (pos + 27 <= bytes.size()) {
        if (bytes[pos] != 'O' || bytes[pos + 1] != 'g' || bytes[pos + 2] != 'g' || bytes[pos + 3] != 'S') {
            pos++;
            continue;
        }

        const uint64_t granulePos = readLE64(&bytes[pos + 6]);
        const uint8_t numSegments = bytes[pos + 26];
        if (pos + 27 + numSegments > bytes.size()) break;

        size_t bodyBytes = 0;
        for (uint8_t s = 0; s < numSegments; ++s) {
            bodyBytes += bytes[pos + 27 + s];
        }
        const size_t pageStart = pos + 27 + numSegments;
        const size_t pageEnd = std::min(bytes.size(), pageStart + bodyBytes);

        // Extract sample rate from Vorbis Identification header (packet type 0x01 + "vorbis")
        if (granulePos == 0 && pageEnd >= pageStart + 16 &&
            bytes[pageStart] == 0x01 &&
            bytes[pageStart + 1] == 'v' && bytes[pageStart + 2] == 'o' &&
            bytes[pageStart + 3] == 'r' && bytes[pageStart + 4] == 'b' &&
            bytes[pageStart + 5] == 'i' && bytes[pageStart + 6] == 's') {
            const uint32_t sr = readLE32(&bytes[pageStart + 12]);
            if (sr >= 8000 && sr <= 192000) {
                sampleRate = sr;
            }
        }

        // Skip header pages (granulePos == 0) and unfinished spanning pages (granulePos == UINT64_MAX)
        if (granulePos > 0 && granulePos != UINT64_MAX) {
            if (!hasPrevGranule) {
                prevGranule = 0;
                hasPrevGranule = true;
            }
            if (granulePos > prevGranule) {
                const uint64_t deltaSamples = granulePos - prevGranule;
                // VBR Vorbis bits-per-sample proxy: transients require higher MDCT residue bitrates
                const double bitsPerSample = (static_cast<double>(bodyBytes) * 8.0) /
                                             static_cast<double>(deltaSamples);
                const double normEnergy = std::clamp(bitsPerSample / 8.0, 0.0, 2.0);

                const double endSec = static_cast<double>(granulePos) / static_cast<double>(sampleRate);
                const size_t targetFrames = static_cast<size_t>(std::ceil(endSec / kFrameStepSec));
                while (energy.size() < targetFrames && energy.size() < 60000) {
                    energy.push_back(normEnergy);
                }
                prevGranule = granulePos;
            }
        }

        pos = pageEnd;
    }

    return detectOnsetsFromEnvelope(energy, kFrameStepSec, songOffsetSec, maxDurationSec);
}

} // namespace

std::vector<double> AudioAnalyzer::extractBeatTimestamps(
    std::string_view audioFilePath,
    double songOffsetSec,
    double maxDurationSec
) {
    if (audioFilePath.empty()) return {};

    std::error_code ec;
    std::filesystem::path p(audioFilePath);
    if (!std::filesystem::exists(p, ec) || !std::filesystem::is_regular_file(p, ec)) {
        return {};
    }

    std::ifstream in(p, std::ios::binary);
    if (!in) return {};

    in.seekg(0, std::ios::end);
    const std::streamsize fileSize = in.tellg();
    if (fileSize <= 64 || fileSize > 80 * 1024 * 1024) {
        return {};
    }
    in.seekg(0, std::ios::beg);

    std::vector<uint8_t> bytes(static_cast<size_t>(fileSize));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), fileSize)) {
        return {};
    }

    if (bytes.size() >= 4 && bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == 'F') {
        return parseWavOnsets(bytes, songOffsetSec, maxDurationSec);
    }
    if (bytes.size() >= 4 && bytes[0] == 'O' && bytes[1] == 'g' && bytes[2] == 'g' && bytes[3] == 'S') {
        return parseOggOnsets(bytes, songOffsetSec, maxDurationSec);
    }
    return parseMp3FrameOnsets(bytes, songOffsetSec, maxDurationSec);
}

} // namespace geodan::audio
