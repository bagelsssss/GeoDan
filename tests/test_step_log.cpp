// Portable test for core/step_log.hpp. Build (from the repo root):
// g++ -std=c++20 -Wall -Wextra -Werror -pthread -Icore -I. tests/test_step_log.cpp
#include "step_log.hpp"

#include <cassert>
#include <cstdio>
#include <string>

using namespace geodan::core::steplog;
using geodan::core::recorder::PlayerMode;

static StepRow row(std::uint64_t step, int player = 1, bool held = false, std::uint32_t attempt = 1) {
    StepRow r;
    r.step = step;
    r.attempt = attempt;
    r.player = player;
    r.time = static_cast<double>(step) * kNominalStepSeconds;
    r.x = 100.0 + static_cast<double>(step) * 1.2983;
    r.y = 105.0;
    r.speed = 311.58;
    r.onGround = true;
    r.held = held;
    return r;
}

static std::string withLine(const std::string& csv, const std::string& extra) { return csv + extra + "\n"; }

int main() {
    // Header and one row.
    assert(std::string(stepHeader()) ==
           "step,attempt,player,time,dt,x,y,y_vel,mode,speed,on_ground,upside_down,dead,held\n");
    StepRow r = row(3, 2, true, 4);
    r.mode = PlayerMode::Wave;
    r.upsideDown = true;
    r.dead = true;
    r.yVel = -3.5;
    assert(stepRowText(r) ==
           "3,4,2,0.0125,0.00416666667,103.8949,105,-3.5,wave,311.58,1,1,1,1\n");

    // Round trip: positions come back exactly at 9 significant digits; flags and modes survive.
    std::vector<StepRow> rows;
    for (std::uint64_t i = 0; i < 6; ++i) rows.push_back(row(i, 1, i >= 2 && i < 4));
    rows.back().mode = PlayerMode::Ship;
    rows.back().upsideDown = true;
    rows.push_back(row(6, 1, false));
    auto parsed = parseStepCsv(stepCsv(rows));
    assert(parsed.ok() && parsed.rows.size() == rows.size());
    assert(parsed.rows[5].mode == PlayerMode::Ship && parsed.rows[5].upsideDown);
    assert(std::fabs(parsed.rows[4].x - rows[4].x) < 1e-6);
    assert(parsed.rows[2].held && parsed.rows[3].held && !parsed.rows[4].held);

    // Input edges: press at step 2, release at step 4, per player and attempt.
    {
        auto edges = inputEdges(rows);
        assert(edges.size() == 2);
        assert(edges[0].step == 2 && edges[0].press && edges[0].player == 1);
        assert(edges[1].step == 4 && !edges[1].press);
        // Held from the very first step counts as a press at step 0, and each attempt starts fresh.
        std::vector<StepRow> two = {row(0, 1, true, 1), row(1, 1, true, 1), row(0, 1, true, 2), row(1, 1, false, 2)};
        auto e2 = inputEdges(two);
        assert(e2.size() == 3);
        assert(e2[0].attempt == 1 && e2[0].step == 0 && e2[0].press);
        assert(e2[1].attempt == 2 && e2[1].step == 0 && e2[1].press);
        assert(e2[2].attempt == 2 && e2[2].step == 1 && !e2[2].press);
    }

    // Two attempts, and player 2 joining late and leaving and returning.
    {
        std::vector<StepRow> mix;
        for (std::uint64_t i = 0; i < 4; ++i) mix.push_back(row(i, 1, false, 1));
        mix.push_back(row(0, 1, false, 2));
        mix.push_back(row(1, 1, false, 2));
        mix.push_back(row(1, 2, false, 2));      // player 2 joins at step 1
        mix.push_back(row(2, 1, false, 2));
        mix.push_back(row(2, 2, false, 2));
        mix.push_back(row(3, 1, false, 2));
        mix.push_back(row(5, 2, false, 2));      // player 2 left for two steps and is back
        // (player 1 skipped step 4 above would be a gap; add it so the file is valid)
        mix.insert(mix.end() - 1, row(4, 1, false, 2));
        assert(parseStepCsv(stepCsv(mix)).ok());
        assert(attemptRows(mix, 2, 2).size() == 3);
    }

    // Strict reader: each of these is rejected, with the line that is wrong.
    const std::string good = stepCsv({row(0), row(1), row(2)});
    assert(parseStepCsv(good).ok());
    assert(parseStepCsv("").error == "empty_file");
    assert(parseStepCsv("step,attempt\n").error == "bad_header");
    assert(parseStepCsv(stepHeader()).error == "no_rows");
    assert(parseStepCsv(withLine(good, "3,1,1,0.0125,0.0041,1,2,3,cube,311,1,0,0")).error == "wrong_column_count");
    {
        auto bad = parseStepCsv(withLine(good, "3,1,1,0.0125,0.0041,1,2,3,boat,311,1,0,0,0"));
        assert(bad.error == "bad_mode" && bad.errorLine == 5);
    }
    assert(parseStepCsv(withLine(good, "3,1,3,0.0125,0.0041,1,2,3,cube,311,1,0,0,0")).error == "bad_player");
    assert(parseStepCsv(withLine(good, "3,0,1,0.0125,0.0041,1,2,3,cube,311,1,0,0,0")).error == "bad_attempt");
    assert(parseStepCsv(withLine(good, "3,1,1,-1,0.0041,1,2,3,cube,311,1,0,0,0")).error == "bad_time");
    assert(parseStepCsv(withLine(good, "3,1,1,0.0125,0,1,2,3,cube,311,1,0,0,0")).error == "bad_dt");
    assert(parseStepCsv(withLine(good, "3,1,1,0.0125,0.0041,nan,2,3,cube,311,1,0,0,0")).error == "bad_x");
    assert(parseStepCsv(withLine(good, "3,1,1,0.0125,0.0041,1,2,3,cube,311,2,0,0,0")).error == "bad_on_ground");
    assert(parseStepCsv(withLine(good, "3,1,1,0.0125,0.0041,1,2,3,cube,311,1,0,0,x")).error == "bad_held");
    assert(parseStepCsv(withLine(good, "5,1,1,0.0125,0.0041,1,2,3,cube,311,1,0,0,0")).error == "step_gap");
    assert(parseStepCsv(withLine(good, "2,1,1,0.0125,0.0041,1,2,3,cube,311,1,0,0,0")).error == "step_not_rising");
    assert(parseStepCsv(withLine(good, "3,1,1,0.001,0.0041,1,2,3,cube,311,1,0,0,0")).error == "time_went_back");
    assert(parseStepCsv(withLine(good, "0,1,1,0,0.0041,1,2,3,cube,311,1,0,0,0")).error == "step_not_rising");
    assert(parseStepCsv(withLine(good, "4,2,1,0.0,0.0041,1,2,3,cube,311,1,0,0,0")).error == "attempt_does_not_start_at_zero");
    {
        // An attempt may not go back to an earlier number.
        auto back = parseStepCsv(stepCsv({row(0, 1, false, 2), row(0, 1, false, 1)}));
        assert(back.error == "attempt_went_back");
    }
    assert(parseStepCsv(good + "\n").ok());

    // Off-rate steps: a timewarp or a folded hitch shows in dt.
    {
        std::vector<StepRow> v = {row(0), row(1), row(2)};
        v[1].dt = kNominalStepSeconds * 2.0;
        assert(!stepIsOffRate(v[0]) && stepIsOffRate(v[1]));
        assert(offRateSteps(v) == 1);
        v[2].dt = kNominalStepSeconds * 1.01;   // within the 2 percent tolerance
        assert(offRateSteps(v) == 1);
    }

    // Speed multipliers map to the five game speeds; anything else is 0 (unknown).
    assert(speedFromMultiplier(0.7) == 251.20);
    assert(speedFromMultiplier(0.9) == 311.58);
    assert(speedFromMultiplier(0.9000001f) == 311.58);
    assert(speedFromMultiplier(1.1) == 387.42);
    assert(speedFromMultiplier(1.3) == 468.0);
    assert(speedFromMultiplier(1.6) == 576.0);
    assert(speedFromMultiplier(1.0) == 0.0);
    assert(speedFromMultiplier(0.0) == 0.0);

    std::puts("Step log tests passed");
    return 0;
}
