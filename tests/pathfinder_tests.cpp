// Unit checks for the restart search. Run: geodan-pathfinder-tests
#include "core/pathfinder/RestartSearch.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

using namespace geodan::pathfinder;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::cout << "FAIL line " << __LINE__ << ": " #c "\n"; ++fails; } } while (0)

// Survives only when the decisions match target exactly. Dies at the first mismatch.
static SimulateAttempt matchTarget(std::vector<uint8_t> target) {
    return [target](const std::vector<uint8_t>& choices) {
        for (size_t i = 0; i < target.size(); ++i) {
            if (choices[i] != target[i]) {
                return AttemptResult{false, i};
            }
        }
        return AttemptResult{true, 0};
    };
}

static void testFindsTarget() {
    const std::vector<uint8_t> target = {0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0};
    RestartSearchResult r = searchWithRestarts(target.size(), matchTarget(target));
    CHECK(r.found);
    CHECK(r.path == target);
}

static void testSingleLateFlip() {
    // Only the last decision differs from the all-zero attempt: found on attempt 2.
    std::vector<uint8_t> target(10, 0);
    target[9] = 1;
    RestartSearchResult r = searchWithRestarts(target.size(), matchTarget(target));
    CHECK(r.found);
    CHECK(r.path == target);
    CHECK(r.attempts == 2);
}

static void testImpossibleTerminates() {
    // Every attempt dies at decision 0, so nothing can be reached.
    SimulateAttempt alwaysDieFirst = [](const std::vector<uint8_t>&) {
        return AttemptResult{false, 0};
    };
    RestartSearchResult r = searchWithRestarts(8, alwaysDieFirst);
    CHECK(!r.found);
    CHECK(r.attempts == 2); // [0...] dies, then [1...] dies, then nothing is left
}

static void testMarkedDeathIsNotRetried() {
    // Dies at decision 2 whenever decisions 0..2 are (0,0,0). Everything else survives.
    SimulateAttempt sim = [](const std::vector<uint8_t>& c) {
        if (c[0] == 0 && c[1] == 0 && c[2] == 0) {
            return AttemptResult{false, 2};
        }
        return AttemptResult{true, 0};
    };
    RestartSearchResult r = searchWithRestarts(6, sim);
    CHECK(r.found);
    CHECK(!(r.path[0] == 0 && r.path[1] == 0 && r.path[2] == 0));
    CHECK(r.attempts <= 3);
}

static void testCapStopsSearch() {
    const std::vector<uint8_t> target(20, 1);
    RestartSearchResult r = searchWithRestarts(target.size(), matchTarget(target), 5);
    CHECK(!r.found);
    CHECK(r.attempts == 5);
}

static void testPressBudget() {
    // Target needs 3 presses (rising edges at 0, 2, 4). A budget of 2 cannot find it; 3 can.
    const std::vector<uint8_t> target = {1, 0, 1, 0, 1, 0};
    CHECK(countPresses(target) == 3);
    CHECK(!searchWithRestarts(target.size(), matchTarget(target), 1000, 2).found);
    RestartSearchResult r = searchWithRestarts(target.size(), matchTarget(target), 1000, 3);
    CHECK(r.found && r.path == target);
}

int main() {
    testPressBudget();
    testFindsTarget();
    testSingleLateFlip();
    testImpossibleTerminates();
    testMarkedDeathIsNotRetried();
    testCapStopsSearch();
    std::cout << (fails == 0 ? "ALL PASS" : "FAILURES: " + std::to_string(fails)) << "\n";
    return fails != 0;
}
