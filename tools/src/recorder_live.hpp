// GeoDan Level Recorder - live capture bridge (game-thread side).
// One LiveRecorder lives inside each PlayLayer. It owns at most one recording
// session at a time. Capture runs on the game thread; PNG encoding and disk
// writes run on RecorderWorker's own thread. Diagnostic only: it reads game
// state and never changes gameplay, collision or level objects.
#pragma once

#include <Geode/Geode.hpp>

#include "core/recorder_start_gate.hpp"

#include <memory>
#include <string>

namespace geodan::tools::recorder_live {

// The preview scene the overlay built this tick: the hitbox-only subtree, the
// focus point and the zoom it was drawn with. A recording renders this same
// subtree, so the frames match the on-screen preview.
struct Scene {
    cocos2d::CCNode* root = nullptr;
    cocos2d::CCPoint focus{};
    float worldToPointScale = 0.f;
};

class LiveRecorder;
// The recorder whose session is running right now, or null. Set by start(),
// cleared by stop(). Lets the GJBaseGameLayer button hook reach it.
LiveRecorder* activeRecorder();

class LiveRecorder final {
public:
    LiveRecorder(); // defined in the .cpp: Session is incomplete here
    LiveRecorder(const LiveRecorder&) = delete;
    LiveRecorder& operator=(const LiveRecorder&) = delete;
    ~LiveRecorder();

    // Called once per frame from PlayLayer::postUpdate, after the preview scene
    // for this tick is built. scene is null when there is no scene this tick.
    void update(PlayLayer* layer, bool enabled, const Scene* scene);

    // Finishes the current session, if any. Blocks until queued frames are
    // written. Safe to call when no session is running.
    void stop(const std::string& reason);

    bool active() const { return m_session != nullptr; }

    // The level was completed: finish the session now, and do not start another
    // until the level is restarted (otherwise the end screen is recorded).
    void onLevelComplete();

    // The level was restarted: finish the session and allow the next attempt.
    void onLevelRestart();

    // Called from the game's button handler for every press and release. Does
    // nothing when no session is running. Written to inputs.csv when the
    // session stops. Game thread only.
    void recordInput(bool down, int button, bool player1);

    // Called once per physics step from GJBaseGameLayer::processCommands, which the game runs at the
    // start of the step, before the players move. So each row is the state entering the step.
    // Appends one row per player to steps.csv (core/step_log.hpp). Does nothing when no
    // session is running. Game thread only.
    void recordStep(GJBaseGameLayer* layer, float dt);

    // Called when the player touches an object. Only orbs, pads and portals are
    // kept, and only once per contact (see core/recorder_state_log.hpp). Written
    // to touches.csv on stop.
    void recordTouch(const void* object, int objectType, bool player1);

    // One-line status for the on-screen label: frames handed to the writer,
    // and the count and reason of each drop. Game thread only.
    std::string status() const;

private:
    struct Session;
    bool start(PlayLayer* layer);
    void captureFrame(PlayLayer* layer, const Scene& scene);

    std::unique_ptr<Session> m_session;
    geodan::core::recorder::StartGate m_gate; // failed start / finished level
};

} // namespace geodan::tools::recorder_live
