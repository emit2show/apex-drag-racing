#include "dyno_sim.h"

#include <algorithm>
#include <cmath>

namespace drag {

void DynoSimulator::Configure(const GameDatabase& db, const OwnedCar& car, bool test_with_nitro) {
    car_ = car;
    stats_ = db.ComputeCarStats(car_);
    test_with_nitro_ = test_with_nitro;
    running_ = false;
    completed_ = false;
    just_backfired_ = false;

    current_rpm_ = stats_.idle_rpm;
    current_boost_ = 0.0f;
    current_torque_nm_ = 0.0f;
    current_hp_ = 0.0f;
    peak_hp_ = 0.0f;
    peak_hp_rpm_ = stats_.idle_rpm;
    peak_tq_nm_ = 0.0f;
    peak_tq_rpm_ = stats_.idle_rpm;
    samples_.clear();

    // Pre-populate full static preview curve if user hasn't clicked Start Pull yet?
    // Even better: StartPull sweeps live in real time (~4.2 seconds), and we can trigger StartPull automatically on entering Dyno!
}

void DynoSimulator::StartPull() {
    running_ = true;
    completed_ = false;
    just_backfired_ = false;
    current_rpm_ = stats_.idle_rpm;
    current_boost_ = 0.0f;
    next_sample_rpm_ = stats_.idle_rpm;
    peak_hp_ = 0.0f;
    peak_tq_nm_ = 0.0f;
    samples_.clear();
}

void DynoSimulator::StepFixed(const GameDatabase& db, float dt) {
    just_backfired_ = false;
    if (!running_) {
        if (completed_ && current_rpm_ > stats_.idle_rpm) {
            current_rpm_ = std::max(stats_.idle_rpm, current_rpm_ - 2400.0f * dt);
            current_boost_ = std::max(0.0f, current_boost_ - 4.0f * dt);
            wheel_rot_rad_ += (current_rpm_ / 180.0f) * dt;
        } else {
            wheel_rot_rad_ += 3.5f * dt;
        }
        return;
    }

    const ForcedInductionDef* fi = db.FindForcedInduction(car_.fi_id);
    float target_boost = std::clamp(car_.tuning.boost_target_bar, 0.0f, stats_.max_boost_bar);
    if (target_boost > 0.01f) {
        float min_ratio = (fi != nullptr && fi->type != "STOCK") ? fi->min_spool_rpm_ratio : 0.26f;
        min_ratio *= stats_.spool_lag;
        float spool_start = stats_.idle_rpm + (stats_.redline_rpm - stats_.idle_rpm) * min_ratio;
        float norm = std::clamp((current_rpm_ - spool_start) / std::max(700.0f, stats_.redline_rpm * 0.35f), 0.0f, 1.0f);
        if (stats_.has_supercharger) {
            norm = std::clamp((current_rpm_ - stats_.idle_rpm) / std::max(1000.0f, stats_.redline_rpm - stats_.idle_rpm), 0.0f, 1.0f);
            norm = 0.3f + 0.7f * norm;
        }
        float desired = target_boost * norm;
        current_boost_ += (desired - current_boost_) * std::min(1.0f, dt * 6.5f * stats_.spool_mult);
    }

    bool nos_active = test_with_nitro_ && (car_.nos_id != "nos_none") && (current_rpm_ >= stats_.idle_rpm + 1400.0f);
    current_torque_nm_ = db.SampleEngineTorqueNm(car_, current_rpm_, current_boost_, nos_active);
    current_hp_ = (current_torque_nm_ * current_rpm_) / 7127.0f;

    if (current_torque_nm_ > peak_tq_nm_) {
        peak_tq_nm_ = current_torque_nm_;
        peak_tq_rpm_ = current_rpm_;
    }
    if (current_hp_ > peak_hp_) {
        peak_hp_ = current_hp_;
        peak_hp_rpm_ = current_rpm_;
    }

    if (current_rpm_ >= next_sample_rpm_ || current_rpm_ >= stats_.redline_rpm) {
        samples_.push_back(DynoSamplePoint{current_rpm_, current_torque_nm_, current_hp_, current_boost_});
        next_sample_rpm_ += 80.0f;
    }

    float sweep_rate = (stats_.redline_rpm - stats_.idle_rpm) / 3.8f;  // 3.8-second dyno pull
    current_rpm_ += sweep_rate * dt;
    wheel_rot_rad_ += (current_rpm_ / 95.0f) * dt;

    if (current_rpm_ >= stats_.redline_rpm) {
        current_rpm_ = stats_.redline_rpm;
        running_ = false;
        completed_ = true;
        just_backfired_ = !stats_.diesel;
    }
}

}  // namespace drag
