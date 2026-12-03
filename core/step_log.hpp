// GeoDan physics-step log (portable, no Geode). steps.csv has one row per player per 240 Hz
// physics step. This is the analyzer's main input (docs/ANALYZER-PLAN.md): the real input
// state, the player's position and velocity, the mode and the speed, at the physics rate, so
// frame windows of two or three steps can be measured. states.csv, by contrast, has one row per
// captured frame (about 60 Hz).
//
// What a row is: the state ENTERING the step, with the input that is applied during that step. The
// game's GJBaseGameLayer::update calls processCommands first (inputs are applied there) and
// PlayerObject::update, the collision checks and the death check afterwards, so a death shows in
// the next step's row and the effect of the input in row n appears in row n+1. (Call order read from
// a public decompilation, camila314/gdp; see docs/EXTERNAL-REFERENCES.md. To confirm on the PC.)
//
// Columns: step,attempt,player,time,dt,x,y,y_vel,mode,speed,on_ground,upside_down,dead,held
//   step         physics step index inside the attempt, from 0, +1 per step.
//   attempt      attempt number inside the session, from 1, +1 per restart.
//   player       1 or 2 (player 2 rows exist only while the level has a second player).
//   time         seconds since the attempt began, as the game counts level time.
//   dt           the step's real length in seconds. About 1/240 normally; logged so a different
//                tick rate or timewarp shows up in the data instead of being assumed away.
//   x, y         the player's position in level units (9 significant digits, BUGLOG A32).
//   y_vel        vertical velocity as the game keeps it (units per step as the game counts them).
//   mode         cube, ship, ball, ufo, wave, robot, spider or swing.
//   speed        horizontal speed in level units per second.
//   on_ground    1 when the player is on a surface this step.
//   upside_down  1 when gravity is flipped for this player.
//   dead         1 on and after the step the player died in this attempt.
//   held         1 when the jump input is held for this player at this step.
#pragma once

#include "recorder_state_log.hpp"

#include <cmath>
#include <cstdint>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace geodan::core::steplog {

using recorder::PlayerMode;

inline constexpr double kNominalStepSeconds = 1.0 / 240.0;

struct StepRow {
    std::uint64_t step = 0;
    std::uint32_t attempt = 1;
    int player = 1;
    double time = 0.0;
    double dt = kNominalStepSeconds;
    double x = 0.0;
    double y = 0.0;
    double yVel = 0.0;
    PlayerMode mode = PlayerMode::Cube;
    double speed = 0.0;
    bool onGround = false;
    bool upsideDown = false;
    bool dead = false;
    bool held = false;
};

inline const char* stepHeader() {
    return "step,attempt,player,time,dt,x,y,y_vel,mode,speed,on_ground,upside_down,dead,held\n";
}

inline std::string stepNumber(double value) { return recorder::positionText(value); }

// One CSV line (with its newline). The mod appends these to the file as steps happen.
inline std::string stepRowText(const StepRow& r) {
    std::ostringstream out;
    out << r.step << ',' << r.attempt << ',' << r.player << ',' << stepNumber(r.time) << ','
        << stepNumber(r.dt) << ',' << stepNumber(r.x) << ',' << stepNumber(r.y) << ','
        << stepNumber(r.yVel) << ',' << recorder::modeName(r.mode) << ',' << stepNumber(r.speed) << ','
        << (r.onGround ? 1 : 0) << ',' << (r.upsideDown ? 1 : 0) << ',' << (r.dead ? 1 : 0) << ','
        << (r.held ? 1 : 0) << '\n';
    return out.str();
}

inline std::string stepCsv(const std::vector<StepRow>& rows) {
    std::string out = stepHeader();
    for (const auto& r : rows) out += stepRowText(r);
    return out;
}

// Horizontal speed in level units per second from the game's speed multiplier
// (PlayerObject::m_playerSpeed: 0.7 slow, 0.9 normal, 1.1 double, 1.3 triple, 1.6 quadruple).
// 0 when the multiplier is not one of the five known values.
inline double speedFromMultiplier(double multiplier) {
    struct Known { double multiplier; double unitsPerSecond; };
    static constexpr Known table[] = {{0.7, 251.20}, {0.9, 311.58}, {1.1, 387.42}, {1.3, 468.0}, {1.6, 576.0}};
    for (const auto& k : table)
        if (std::fabs(multiplier - k.multiplier) < 0.02) return k.unitsPerSecond;
    return 0.0;
}

// ---- Reader -------------------------------------------------------------------------------

struct ParseResult {
    std::vector<StepRow> rows;
    std::string error;       // empty when the file is valid
    std::size_t errorLine = 0; // 1-based line of the first problem
    bool ok() const { return error.empty(); }
};

namespace detail {

inline std::vector<std::string> splitCommas(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (const char ch : line) {
        if (ch == ',') { out.push_back(cur); cur.clear(); }
        else cur += ch;
    }
    out.push_back(cur);
    return out;
}

inline bool parseDouble(const std::string& s, double& out) {
    if (s.empty()) return false;
    try {
        std::size_t used = 0;
        out = std::stod(s, &used);
        return used == s.size() && std::isfinite(out);
    } catch (...) { return false; }
}

inline bool parseUnsigned(const std::string& s, std::uint64_t& out) {
    if (s.empty() || s.size() > 20) return false;
    std::uint64_t v = 0;
    for (const char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + static_cast<std::uint64_t>(c - '0');
    }
    out = v;
    return true;
}

inline bool parseFlag(const std::string& s, bool& out) {
    if (s == "0") { out = false; return true; }
    if (s == "1") { out = true; return true; }
    return false;
}

inline bool parseMode(const std::string& s, PlayerMode& out) {
    static const PlayerMode all[] = {PlayerMode::Cube, PlayerMode::Ship, PlayerMode::Ball, PlayerMode::Ufo,
                                     PlayerMode::Wave, PlayerMode::Robot, PlayerMode::Spider, PlayerMode::Swing};
    for (const auto m : all)
        if (s == recorder::modeName(m)) { out = m; return true; }
    return false;
}

}  // namespace detail

// Strict: the header must match, every row needs all 14 columns with valid values, and per
// player 1 the steps must rise by one inside an attempt (a gap means a lost step; player 2 may leave
// and return). Attempts must not go backwards, and each attempt of player 1 starts at step 0.
inline ParseResult parseStepCsv(const std::string& text) {
    ParseResult result;
    auto fail = [&](std::size_t line, const std::string& why) {
        result.rows.clear();
        result.error = why;
        result.errorLine = line;
        return result;
    };

    std::istringstream in(text);
    std::string line;
    std::size_t lineNo = 0;
    if (!std::getline(in, line)) return fail(1, "empty_file");
    ++lineNo;
    if (line + "\n" != stepHeader()) return fail(1, "bad_header");

    struct Last { std::uint32_t attempt = 0; std::uint64_t step = 0; double time = 0.0; bool seen = false; };
    std::map<int, Last> last;
    std::uint32_t maxAttempt = 0;

    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty()) continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto f = detail::splitCommas(line);
        if (f.size() != 14) return fail(lineNo, "wrong_column_count");

        StepRow r;
        std::uint64_t attempt = 0, player = 0;
        if (!detail::parseUnsigned(f[0], r.step)) return fail(lineNo, "bad_step");
        if (!detail::parseUnsigned(f[1], attempt) || attempt < 1 || attempt > 0xFFFFFFFFull)
            return fail(lineNo, "bad_attempt");
        r.attempt = static_cast<std::uint32_t>(attempt);
        if (!detail::parseUnsigned(f[2], player) || (player != 1 && player != 2)) return fail(lineNo, "bad_player");
        r.player = static_cast<int>(player);
        if (!detail::parseDouble(f[3], r.time) || r.time < 0.0) return fail(lineNo, "bad_time");
        if (!detail::parseDouble(f[4], r.dt) || r.dt <= 0.0) return fail(lineNo, "bad_dt");
        if (!detail::parseDouble(f[5], r.x)) return fail(lineNo, "bad_x");
        if (!detail::parseDouble(f[6], r.y)) return fail(lineNo, "bad_y");
        if (!detail::parseDouble(f[7], r.yVel)) return fail(lineNo, "bad_y_vel");
        if (!detail::parseMode(f[8], r.mode)) return fail(lineNo, "bad_mode");
        if (!detail::parseDouble(f[9], r.speed) || r.speed < 0.0) return fail(lineNo, "bad_speed");
        if (!detail::parseFlag(f[10], r.onGround)) return fail(lineNo, "bad_on_ground");
        if (!detail::parseFlag(f[11], r.upsideDown)) return fail(lineNo, "bad_upside_down");
        if (!detail::parseFlag(f[12], r.dead)) return fail(lineNo, "bad_dead");
        if (!detail::parseFlag(f[13], r.held)) return fail(lineNo, "bad_held");

        if (r.attempt < maxAttempt) return fail(lineNo, "attempt_went_back");
        maxAttempt = r.attempt;

        auto& l = last[r.player];
        if (l.seen && l.attempt == r.attempt) {
            if (r.step <= l.step) return fail(lineNo, "step_not_rising");
            // Player 1 exists every step, so a jump of more than one is a lost step. Player 2 only
            // exists while the level has a second player, so it may leave and come back.
            if (r.player == 1 && r.step != l.step + 1) return fail(lineNo, "step_gap");
            if (r.time < l.time) return fail(lineNo, "time_went_back");
        } else if (r.player == 1 && r.step != 0) {
            return fail(lineNo, "attempt_does_not_start_at_zero");
        }
        l = {r.attempt, r.step, r.time, true};
        result.rows.push_back(r);
    }
    if (result.rows.empty()) return fail(lineNo, "no_rows");
    return result;
}

// ---- Helpers for the measures ---------------------------------------------------------------

struct InputEdge {
    std::uint32_t attempt = 1;
    int player = 1;
    std::uint64_t step = 0;
    double time = 0.0;
    bool press = true;   // false = release
};

// Press and release edges per player and attempt: the step where `held` changes. A press on the
// player's very first step counts (it is held from the start of the attempt).
inline std::vector<InputEdge> inputEdges(const std::vector<StepRow>& rows) {
    std::vector<InputEdge> edges;
    std::map<std::pair<std::uint32_t, int>, bool> held;
    for (const auto& r : rows) {
        const auto key = std::make_pair(r.attempt, r.player);
        const auto it = held.find(key);
        const bool before = it != held.end() && it->second;
        if (r.held != before) edges.push_back({r.attempt, r.player, r.step, r.time, r.held});
        held[key] = r.held;
    }
    return edges;
}

// Rows of one attempt and one player, in step order.
inline std::vector<StepRow> attemptRows(const std::vector<StepRow>& rows, std::uint32_t attempt, int player) {
    std::vector<StepRow> out;
    for (const auto& r : rows)
        if (r.attempt == attempt && r.player == player) out.push_back(r);
    return out;
}

// True when a step's dt is not the nominal 1/240 s (timewarp, a different tick rate, or a hitch
// the game folded into one step). tolerance is relative.
inline bool stepIsOffRate(const StepRow& r, double tolerance = 0.02) {
    return std::fabs(r.dt - kNominalStepSeconds) > kNominalStepSeconds * tolerance;
}

inline std::size_t offRateSteps(const std::vector<StepRow>& rows, double tolerance = 0.02) {
    std::size_t n = 0;
    for (const auto& r : rows)
        if (r.player == 1 && stepIsOffRate(r, tolerance)) ++n;
    return n;
}

}  // namespace geodan::core::steplog
