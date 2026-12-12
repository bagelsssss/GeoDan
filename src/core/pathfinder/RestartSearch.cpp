#include "RestartSearch.hpp"

#include <algorithm>

namespace geodan::pathfinder {

namespace {

using Trajectory = std::vector<uint8_t>;

// Prefix tree of marked trajectories. A node is marked when the trajectory that
// ends there was a death. Any extension of a marked node is doomed.
class MarkTrie {
public:
    MarkTrie() : nodes_(1) {}

    void insert(const Trajectory& t) {
        int32_t node = 0;
        for (uint8_t c : t) {
            if (nodes_[static_cast<size_t>(node)].child[c] < 0) {
                nodes_[static_cast<size_t>(node)].child[c] = static_cast<int32_t>(nodes_.size());
                nodes_.push_back(Node{});
            }
            node = nodes_[static_cast<size_t>(node)].child[c];
        }
        Node& end = nodes_[static_cast<size_t>(node)];
        if (!end.marked) {
            end.marked = true;
            ++count_;
        }
    }

    int32_t child(int32_t node, uint8_t c) const {
        return node < 0 ? -1 : nodes_[static_cast<size_t>(node)].child[c];
    }

    bool marked(int32_t node) const {
        return node >= 0 && nodes_[static_cast<size_t>(node)].marked;
    }

    size_t count() const { return count_; }

private:
    struct Node {
        int32_t child[2] = {-1, -1};
        bool marked = false;
    };
    std::vector<Node> nodes_;
    size_t count_ = 0;
};

} // namespace

size_t countInputs(const std::vector<uint8_t>& choices) {
    size_t inputs = 0;
    uint8_t prev = 0;
    for (uint8_t c : choices) {
        if (c != prev) {
            ++inputs;
        }
        prev = c;
    }
    return inputs;
}

RestartSearchResult searchWithRestarts(
    size_t decisionCount,
    const SimulateAttempt& simulate,
    size_t maxAttempts,
    size_t maxInputs
) {
    RestartSearchResult out;
    if (decisionCount == 0) {
        out.found = true;
        return out;
    }

    Trajectory choices(decisionCount, 0);
    MarkTrie marks;

    while (out.attempts < maxAttempts) {
        ++out.attempts;
        const AttemptResult r = simulate(choices);
        if (r.reachedEnd) {
            out.found = true;
            out.path = choices;
            break;
        }

        const size_t k = std::min(r.deathIndex, decisionCount - 1);
        marks.insert(Trajectory(choices.begin(), choices.begin() + static_cast<std::ptrdiff_t>(k + 1)));

        // Walk the current path through the trie once. nodesAt[d] is the node after d decisions.
        // firstMarkedDepth is the shortest marked prefix on this path (npos when none).
        constexpr size_t kNone = static_cast<size_t>(-1);
        std::vector<int32_t> nodesAt(k + 2, -1);
        std::vector<size_t> inputsBefore(k + 2, 0); // inputs in choices[0..d)
        nodesAt[0] = 0;
        size_t firstMarkedDepth = kNone;
        for (size_t d = 0; d <= k; ++d) {
            nodesAt[d + 1] = marks.child(nodesAt[d], choices[d]);
            const uint8_t prevChoice = d == 0 ? 0 : choices[d - 1];
            inputsBefore[d + 1] = inputsBefore[d] + (choices[d] != prevChoice ? 1 : 0);
            if (firstMarkedDepth == kNone && marks.marked(nodesAt[d + 1])) {
                firstMarkedDepth = d + 1;
            }
        }

        // Backtrack to the latest decision (at or before k) that can still take branch 1.
        bool moved = false;
        for (size_t j = k + 1; j-- > 0;) {
            if (choices[j] == 1) {
                continue;
            }
            if (firstMarkedDepth != kNone && firstMarkedDepth <= j) {
                continue; // the prefix before j is already doomed
            }
            if (marks.marked(marks.child(nodesAt[j], 1))) {
                continue; // branch 1 at j is itself a marked death
            }
            // Flipping j to 1 adds an input at j (press) and, if the route goes on, an input at
            // j+1 (release, since everything after j is 0).
            const uint8_t prevAtJ = j == 0 ? 0 : choices[j - 1];
            const size_t inputsAtJ = (prevAtJ == 0 ? 1 : 0) + (j + 1 < decisionCount ? 1 : 0);
            if (inputsBefore[j] + inputsAtJ > maxInputs) {
                continue; // over the input budget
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

    out.impossibleMarks = marks.count();
    return out;
}

} // namespace geodan::pathfinder
