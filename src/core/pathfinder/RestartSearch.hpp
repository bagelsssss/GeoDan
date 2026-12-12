#pragma once

// Restart search for the pathfinder.
//
// The player is a binary decision per step (0 = no press, 1 = press). Every
// attempt starts again from the level start. An attempt replays the decisions
// it was given and continues with 0 until it dies or reaches the end.
//
// On death at decision k, the trajectory choices[0..k] (the path into the death
// point, including the fatal choice) is marked impossible. The next attempt
// flips the latest decision that still has an unexplored branch, unless that
// branch starts with a marked trajectory. Attempts move forward in lexicographic
// order, so the search always terminates.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace geodan::pathfinder {

struct AttemptResult {
    bool reachedEnd = false;
    size_t deathIndex = 0; // decision index at which the player died (when !reachedEnd)
};

// Must be deterministic: the result may depend only on choices[0..deathIndex].
using SimulateAttempt = std::function<AttemptResult(const std::vector<uint8_t>& choices)>;

struct RestartSearchResult {
    bool found = false;
    std::vector<uint8_t> path; // full decision list when found
    size_t attempts = 0;
    size_t impossibleMarks = 0;
};

// maxPresses caps the number of presses (0 -> 1 rising edges) in the route.
// A press is a rising edge: choices[i] != 0 with choices[i-1] == 0.
RestartSearchResult searchWithRestarts(
    size_t decisionCount,
    const SimulateAttempt& simulate,
    size_t maxAttempts = 1000000,
    size_t maxPresses = static_cast<size_t>(-1)
);

// Number of presses (rising edges) in a decision list.
size_t countPresses(const std::vector<uint8_t>& choices);

} // namespace geodan::pathfinder
