#include "RestartSearch.hpp"

#include <set>

namespace geodan::pathfinder {

namespace {

using Trajectory = std::vector<uint8_t>;

// True when some marked trajectory is a prefix of candidate (so it is doomed).
bool isDoomed(const Trajectory& candidate, const std::set<Trajectory>& marks) {
    for (size_t len = 1; len <= candidate.size(); ++len) {
        if (marks.count(Trajectory(candidate.begin(), candidate.begin() + static_cast<std::ptrdiff_t>(len)))) {
            return true;
        }
    }
    return false;
}

} // namespace

RestartSearchResult searchWithRestarts(
    size_t decisionCount,
    const SimulateAttempt& simulate,
    size_t maxAttempts
) {
    RestartSearchResult out;
    if (decisionCount == 0) {
        out.found = true;
        return out;
    }

    Trajectory choices(decisionCount, 0);
    std::set<Trajectory> marks;

    while (out.attempts < maxAttempts) {
        ++out.attempts;
        const AttemptResult r = simulate(choices);
        if (r.reachedEnd) {
            out.found = true;
            out.path = choices;
            out.impossibleMarks = marks.size();
            return out;
        }

        const size_t k = r.deathIndex < decisionCount ? r.deathIndex : decisionCount - 1;
        marks.insert(Trajectory(choices.begin(), choices.begin() + static_cast<std::ptrdiff_t>(k + 1)));

        // Backtrack to the latest decision (at or before k) that can still take branch 1.
        bool moved = false;
        for (size_t j = k + 1; j-- > 0;) {
            if (choices[j] == 1) {
                continue;
            }
            Trajectory candidate(choices.begin(), choices.begin() + static_cast<std::ptrdiff_t>(j));
            candidate.push_back(1);
            if (isDoomed(candidate, marks)) {
                continue;
            }
            choices[j] = 1;
            for (size_t i = j + 1; i < decisionCount; ++i) {
                choices[i] = 0;
            }
            moved = true;
            break;
        }
        if (!moved) {
            break; // every branch is exhausted or doomed
        }
    }

    out.impossibleMarks = marks.size();
    return out;
}

} // namespace geodan::pathfinder
