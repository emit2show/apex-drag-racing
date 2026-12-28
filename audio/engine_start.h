#pragma once

#include "../core/game_db.h"
#include "engine_voice.h"

namespace drag {

// How one car starts: the old ones take their time and cough, the new ones are awake at once
struct StartStyle {
    int recording = 0;           // on the list of StartSounds
    float beat_hz = 8.0f;
    float pitch = 1.0f;
    float crank_sec = 0.6f;
    int coughs = 0;              // times it almost catches
    float gives_up = 0.0f;       // how often the first try is not enough
    float jump = 0.85f;          // revs above idle when it catches
    float shiver = 0.2f;         // what the hands feel at idle
};
StartStyle StartStyleOf(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats);

// What a controller plays: a deep shake and a buzz, each with its own note
struct StartFeel {
    float low = 0.0f, low_hz = 80.0f, high = 0.0f, high_hz = 320.0f;
};

// An engine that is standing still until somebody touches the throttle: the starter turns it, the first cylinders catch
// here and there, it runs up by itself, settles, and is switched off after a while with nobody touching it
class EngineStart {
public:
    void SetCar(const StartStyle& style) {
        const int tries = tries_;
        *this = EngineStart{};
        style_ = style;
        tries_ = tries;          // the voice tells one start from the next by this number
    }
    void TurnOff() {
        if (state_ != State::OFF) state_ = State::STOPPING;
    }
    // `dice`: any number from 0 to 1, to make each start a little different
    void Step(const ComputedCarStats& stats, float throttle, float dice, float dt);
    void Tell(EngineSoundState& s) const;       // over what MakeEngineSound() made
    StartFeel Feel() const;
    float Rpm() const { return rpm_; }
    float Throttle() const { return pedal_; }   // what the engine is given
    bool Running() const { return state_ == State::RUNNING && burning_ >= 1.0f; }

private:
    enum class State { OFF, CRANKING, GAVE_UP, RUNNING, STOPPING };
    void Crank(float seconds);
    StartStyle style_;
    State state_ = State::OFF;
    float rpm_ = 0.0f;
    float idle_ = 800.0f;
    float pedal_ = 0.0f;
    float burning_ = 0.0f;       // share of the cylinders that burn
    float timer_ = 0.0f;
    float turned_ = 0.0f;        // seconds of this crank, and how many it will take
    float crank_ = 0.0f;
    bool will_fail_ = false;
    int tries_ = 0;
    float since_ = 0.0f;         // since it caught
    float cut_ = 0.0f;           // time left of the limiter being heard
};

}  // namespace drag
