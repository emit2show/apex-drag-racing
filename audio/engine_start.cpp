#include "engine_start.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kLeftAloneSec = 5.0f;
constexpr float kReleaseBurning = 0.55f;     // burning this much, the engine runs away from the starter
constexpr float kCoughSec = 0.17f;

}  // namespace

StartStyle StartStyleOf(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats) {
    StartStyle k;
    const CarDef* const def = db.FindCar(car.car_id);
    const int year = def != nullptr ? def->year : 2000;
    // The same car always starts in its own way
    uint32_t h = 2166136261u;
    for (const char c : car.car_id + car.engine_id) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    const auto part = [&h] {
        h = h * 1664525u + 1013904223u;
        return static_cast<float>(h >> 16) / 65535.0f;
    };
    std::vector<int> fit;
    const std::vector<StartRecording>& list = db.Starts().list;
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].diesel == stats.diesel) fit.push_back(static_cast<int>(i));
    }
    if (!fit.empty()) k.recording = fit[std::min(fit.size() - 1, static_cast<size_t>(part() * static_cast<float>(fit.size())))];
    if (year >= 2006) {
        k.crank_sec = 0.32f;
        k.pitch = 1.12f;
        k.jump = 1.0f;
    } else if (year >= 1988) {
        k.crank_sec = 0.62f;
        k.coughs = part() < 0.25f ? 1 : 0;
    } else if (year >= 1976) {
        k.crank_sec = 1.15f;
        k.pitch = 0.95f;
        k.coughs = 1;
        k.gives_up = 0.15f;
    } else {
        k.crank_sec = 1.7f;
        k.pitch = 0.87f;
        k.coughs = 1 + static_cast<int>(part() * 2.99f);
        k.gives_up = 0.35f;
        k.jump = 0.6f;
    }
    if (stats.diesel) {
        k.crank_sec += 0.30f;
        k.pitch *= 0.96f;
        k.jump = 0.30f;
        k.coughs = std::min(k.coughs, 1);
    }
    // Racing camshafts let the mixture out again at such low revs
    const MechPartDef* const cam = db.FindMechPart(car.camshaft_id);
    const float wild = cam != nullptr ? static_cast<float>(cam->stage) / 3.0f : 0.0f;
    if (wild > 0.5f) {
        k.crank_sec += 0.35f * wild;
        ++k.coughs;
    }
    k.crank_sec *= 0.85f + 0.30f * part();
    k.pitch *= 0.95f + 0.10f * part();
    k.shiver = 0.10f + 0.24f * wild + (stats.diesel ? 0.14f : 0.0f) + (year < 1976 ? 0.10f : 0.0f);
    if (!list.empty()) k.beat_hz = list[static_cast<size_t>(k.recording)].beat_hz * k.pitch;
    return k;
}

void EngineStart::Crank(float seconds) {
    state_ = State::CRANKING;
    crank_ = seconds;
    turned_ = burning_ = 0.0f;
    ++tries_;
}

void EngineStart::Step(const ComputedCarStats& stats, float throttle, float dice, float dt) {
    const bool asked = throttle > 0.1f;
    const float idle = idle_ = stats.idle_rpm;
    pedal_ = 0.0f;
    timer_ -= dt;
    cut_ = std::max(0.0f, cut_ - dt);
    switch (state_) {
        case State::OFF:
            rpm_ = burning_ = 0.0f;
            if (!asked) return;
            will_fail_ = dice < style_.gives_up;
            Crank(style_.crank_sec * (0.85f + 0.30f * dice));
            return;
        case State::CRANKING: {
            turned_ += dt;
            const float turned = (stats.diesel ? 205.0f : 235.0f) * style_.pitch;
            rpm_ += (turned * (1.0f + 1.1f * burning_) - rpm_) * std::min(1.0f, dt * 9.0f);
            if (turned_ < crank_) {
                // Now and then a cylinder or two go off, and it falls back on the starter
                bool cough = false;
                for (int i = 0; i < style_.coughs; ++i) {
                    const float at = crank_ * (0.38f + 0.52f * static_cast<float>(i) / static_cast<float>(style_.coughs));
                    cough = cough || (turned_ > at && turned_ < at + kCoughSec);
                }
                burning_ = cough ? 0.45f : 0.0f;
                pedal_ = cough ? 0.35f : 0.0f;
                return;
            }
            // One cylinder, then two, then all of them
            burning_ = std::min(1.0f, burning_ + dt * (stats.diesel ? 3.2f : 4.4f));
            pedal_ = 0.30f * burning_;
            if (burning_ < kReleaseBurning) return;
            state_ = will_fail_ ? State::GAVE_UP : State::RUNNING;
            since_ = 0.0f;
            timer_ = will_fail_ ? 1.45f : kLeftAloneSec;
            return;
        }
        case State::GAVE_UP:
            // It ran for a moment and died. Once more, and now it goes
            since_ += dt;
            burning_ = since_ < 0.30f ? 0.60f : 0.0f;
            pedal_ = since_ < 0.30f ? 0.30f : 0.0f;
            rpm_ += ((since_ < 0.30f ? idle * 0.85f : 0.0f) - rpm_) * std::min(1.0f, dt * 7.0f);
            if (timer_ > 0.0f) return;
            will_fail_ = false;
            Crank(style_.crank_sec * 0.6f);
            return;
        case State::RUNNING: {
            since_ += dt;
            burning_ = std::min(1.0f, burning_ + dt * 3.5f);
            if (asked) timer_ = kLeftAloneSec;
            // It jumps when it catches and comes down slowly to where it stays
            const float jump = style_.jump * std::exp(-std::max(0.0f, since_ - 0.35f) * 1.9f);
            const float alone = idle * (1.0f + jump);
            if (asked && burning_ >= 1.0f) {
                pedal_ = throttle;
                rpm_ = std::max(rpm_, idle) + 5600.0f * throttle * dt;
                if (rpm_ >= stats.redline_rpm) {
                    rpm_ = stats.redline_rpm - 180.0f;
                    cut_ = 0.15f;
                }
                since_ = 10.0f;
                return;
            }
            if (rpm_ < alone) {
                pedal_ = since_ < 0.6f ? 0.42f : 0.12f;
                rpm_ += (alone * 1.06f - rpm_) * std::min(1.0f, dt * (3.0f + 5.0f * burning_));
            } else {
                rpm_ = std::max(alone, rpm_ - (rpm_ < idle * 2.0f ? 1300.0f : 3400.0f) * dt);
            }
            if (timer_ <= 0.0f) state_ = State::STOPPING;
            return;
        }
        case State::STOPPING:
            // No more fuel: friction and the compressions stop it, the last turns all at once
            burning_ = 0.0f;
            rpm_ -= ((stats.diesel ? 1150.0f : 950.0f) + 260000.0f / std::max(220.0f, rpm_)) * dt;
            if (asked) {
                will_fail_ = false;
                Crank(0.30f);    // still warm
            } else if (rpm_ < 70.0f) {
                state_ = State::OFF;
            }
            return;
    }
}

void EngineStart::Tell(EngineSoundState& s) const {
    s.active = state_ != State::OFF;
    s.starter = state_ == State::CRANKING;
    s.start_try = tries_;
    s.start_recording = style_.recording;
    s.start_pitch = style_.pitch;
    s.burning = burning_;
    if (cut_ > 0.0f && pedal_ > 0.1f) s.cut = s.diesel ? 1.0f : 0.75f;
}

StartFeel EngineStart::Feel() const {
    StartFeel f;
    const float revs = std::max(1.0f, rpm_);
    switch (state_) {
        case State::OFF: break;
        case State::CRANKING: {
            // A push at every compression, with the teeth of the starter buzzing over it
            const float beat = 0.5f - 0.5f * std::cos(turned_ * style_.beat_hz * 6.2831853f);
            const float in = std::min(1.0f, turned_ / 0.04f);
            f.low = turned_ < 0.05f ? 0.9f : 0.16f + 0.52f * beat * beat + 0.45f * burning_;
            f.low_hz = 58.0f + 26.0f * beat;
            f.high = in * (0.16f + 0.26f * (1.0f - beat));
            f.high_hz = 330.0f * style_.pitch * (1.10f - 0.22f * beat);
            break;
        }
        case State::GAVE_UP:
            f.low = 0.55f * burning_ + (since_ > 0.30f && since_ < 0.62f ? 0.45f : 0.0f);
            f.low_hz = 52.0f;
            break;
        case State::RUNNING:
            f.low = std::max(since_ < 0.16f ? 0.95f : 0.0f, style_.shiver * std::clamp(1.35f - 0.35f * revs / idle_, 0.35f, 1.0f) + 0.30f * std::exp(-since_ * 3.0f));
            f.low_hz = std::clamp(revs / 60.0f * 4.0f, 45.0f, 160.0f);
            f.high = 0.05f + 0.22f * pedal_;
            f.high_hz = std::clamp(revs / 60.0f * 8.0f, 160.0f, 640.0f);
            break;
        case State::STOPPING:
            // The last shake is the one that is felt
            f.low = revs < 420.0f ? 0.70f * revs / 420.0f + 0.15f : 0.18f;
            f.low_hz = 48.0f;
            break;
    }
    return f;
}

}  // namespace drag
