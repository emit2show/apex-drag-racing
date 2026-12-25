#pragma once

#include "../core/game_db.h"
#include "../core/types.h"
#include <vector>

namespace drag {

struct DynoSamplePoint {
    float rpm = 1000.0f;
    float torque_nm = 150.0f;
    float power_hp = 50.0f;
    float boost_bar = 0.0f;
};

class DynoSimulator {
public:
    void Configure(const GameDatabase& db, const OwnedCar& car, bool test_with_nitro);
    void StartPull();
    void StepFixed(const GameDatabase& db, float dt);

    bool IsRunning() const { return running_; }
    bool IsCompleted() const { return completed_; }
    bool NitroEnabled() const { return test_with_nitro_; }

    float CurrentRpm() const { return current_rpm_; }
    float CurrentBoostBar() const { return current_boost_; }
    float CurrentTorqueNm() const { return current_torque_nm_; }
    float CurrentHp() const { return current_hp_; }
    float WheelRotationRad() const { return wheel_rot_rad_; }
    bool JustBackfired() const { return just_backfired_; }

    float PeakHp() const { return peak_hp_; }
    float PeakHpRpm() const { return peak_hp_rpm_; }
    float PeakTorqueNm() const { return peak_tq_nm_; }
    float PeakTorqueRpm() const { return peak_tq_rpm_; }

    const std::vector<DynoSamplePoint>& Samples() const { return samples_; }
    const ComputedCarStats& Stats() const { return stats_; }

private:
    OwnedCar car_;
    ComputedCarStats stats_;
    bool test_with_nitro_ = false;
    bool running_ = false;
    bool completed_ = false;
    bool just_backfired_ = false;

    float current_rpm_ = 1000.0f;
    float current_boost_ = 0.0f;
    float current_torque_nm_ = 0.0f;
    float current_hp_ = 0.0f;
    float wheel_rot_rad_ = 0.0f;
    float next_sample_rpm_ = 1000.0f;

    float peak_hp_ = 0.0f;
    float peak_hp_rpm_ = 0.0f;
    float peak_tq_nm_ = 0.0f;
    float peak_tq_rpm_ = 0.0f;

    std::vector<DynoSamplePoint> samples_;
};

}  // namespace drag
