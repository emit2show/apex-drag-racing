#include "run_recorder.h"

#include <algorithm>

namespace drag {

namespace {

constexpr size_t kMaxFrames = 7200;   // two minutes, for a car that hardly moves
constexpr float kStep = 1.0f / 61.0f; // sixty pictures a second are enough, also when the screen shows more

// What lasts one picture alone
void KeepBangs(VehicleSimState& to, const VehicleSimState& from) {
    to.just_backfired = to.just_backfired || from.just_backfired;
    to.just_blew_engine = to.just_blew_engine || from.just_blew_engine;
    to.just_blew_tire = to.just_blew_tire || from.just_blew_tire;
    to.bov_event_strength = std::max(to.bov_event_strength, from.bov_event_strength);
}

float Mix(float a, float b, float k) { return a + (b - a) * k; }

void MixCar(VehicleSimState& out, const VehicleSimState& next, float k) {
    out.position_m = Mix(out.position_m, next.position_m, k);
    out.speed_mps = Mix(out.speed_mps, next.speed_mps, k);
    out.rpm = Mix(out.rpm, next.rpm, k);
    out.chassis_pitch_deg = Mix(out.chassis_pitch_deg, next.chassis_pitch_deg, k);
    out.wheel_rotation_rad = Mix(out.wheel_rotation_rad, next.wheel_rotation_rad, k);
    out.wheel_slip_ratio = Mix(out.wheel_slip_ratio, next.wheel_slip_ratio, k);
    out.accel_mps2 = Mix(out.accel_mps2, next.accel_mps2, k);
    out.chute = Mix(out.chute, next.chute, k);
    out.brake_glow = Mix(out.brake_glow, next.brake_glow, k);
}

}  // namespace

void RunRecorder::Clear() {
    frames_.clear();
    time_ = waited_ = 0.0f;
    bangs_ = {};
    launch_ = finish_ = rival_finish_ = -1.0f;
}

void RunRecorder::Add(const DragRaceSession& session, float dt) {
    if ((session.Phase() != RacePhase::TREE_COUNTDOWN && session.Phase() != RacePhase::RACING) || frames_.size() >= kMaxFrames) return;
    waited_ += dt;
    if (frames_.empty()) {
        frames_.reserve(1800);
    } else if (waited_ < kStep) {
        KeepBangs(bangs_[0], session.Player());
        KeepBangs(bangs_[1], session.Opponent());
        return;
    } else {
        time_ += waited_;
    }
    waited_ = 0.0f;
    frames_.push_back({time_, session.Frame()});
    KeepBangs(frames_.back().frame.player, bangs_[0]);
    KeepBangs(frames_.back().frame.opponent, bangs_[1]);
    bangs_ = {};
    const VehicleSimState& p = session.Player();
    if (launch_ < 0.0f && p.telemetry.reaction_recorded) launch_ = time_;
    if (finish_ < 0.0f && p.finished) finish_ = time_;
    if (rival_finish_ < 0.0f && session.HasOpponent() && session.Opponent().finished) rival_finish_ = time_;
}

size_t RunRecorder::IndexAt(float time) const {
    const auto it = std::upper_bound(frames_.begin(), frames_.end(), time, [](float t, const Stamped& f) { return t < f.time; });
    return it == frames_.begin() ? 0 : static_cast<size_t>(it - frames_.begin()) - 1;
}

RaceFrame RunRecorder::At(float time) const {
    const size_t i = IndexAt(time);
    RaceFrame out = frames_[i].frame;
    if (i + 1 >= frames_.size()) return out;
    const Stamped& next = frames_[i + 1];
    const float k = std::clamp((time - frames_[i].time) / std::max(1.0e-4f, next.time - frames_[i].time), 0.0f, 1.0f);
    MixCar(out.player, next.frame.player, k);
    MixCar(out.opponent, next.frame.opponent, k);
    out.clock_sec = Mix(out.clock_sec, next.frame.clock_sec, k);
    return out;
}

}  // namespace drag
