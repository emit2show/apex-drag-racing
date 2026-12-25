#include "drag_physics.h"

#include <algorithm>
#include <cmath>

namespace drag {

void DragRaceSession::InitVehicleState(const GameDatabase& db,
                                       const OwnedCar& car,
                                       const ComputedCarStats& stats,
                                       VehicleSimState& st) {
    st = VehicleSimState{};
    st.position_m = -6.5f;
    st.rpm = stats.idle_rpm;
    st.gear = 1;
    st.tire_temp_c = 30.0f;
    st.engine_temp_c = 86.0f;

    const NitrousDef* nos = db.FindNitrous(car.nos_id);
    if (nos != nullptr) {
        st.nos_capacity_sec = nos->capacity_sec;
        st.nos_remaining_sec = nos->capacity_sec;
    }
}

void DragRaceSession::Initialize(const GameDatabase& db,
                                 const OwnedCar& player_car,
                                 const OwnedCar* opponent_car,
                                 float opponent_ai_skill,
                                 float target_distance_m) {
    player_car_ = player_car;
    player_stats_ = db.ComputeCarStats(player_car_);
    InitVehicleState(db, player_car_, player_stats_, player_state_);

    has_opponent_ = (opponent_car != nullptr);
    if (has_opponent_) {
        opponent_car_ = *opponent_car;
        opponent_stats_ = db.ComputeCarStats(opponent_car_);
        InitVehicleState(db, opponent_car_, opponent_stats_, opponent_state_);
        ai_skill_ = std::clamp(opponent_ai_skill, 0.50f, 0.99f);
        // Higher skill -> faster reaction time (0.045s to 0.20s)
        ai_target_rt_ = std::max(0.042f, 0.26f - ai_skill_ * 0.21f);
    }

    target_distance_m_ = target_distance_m;
    phase_ = RacePhase::BURNOUT;
    burnout_timer_sec_ = 11.0f;
    tree_timer_sec_ = 0.0f;
    tree_step_ = 0;
    race_clock_sec_ = 0.0f;
    green_dropped_ = false;
    player_won_ = false;
    post_finish_timer_ = 0.0f;
}

void DragRaceSession::ForceStagePlayer() {
    if (phase_ == RacePhase::BURNOUT || phase_ == RacePhase::STAGING) {
        player_state_.position_m = 0.0f;
        player_state_.speed_mps = 0.0f;
        player_state_.staged = true;
        player_state_.gear = 1;
        if (has_opponent_) {
            opponent_state_.position_m = 0.0f;
            opponent_state_.speed_mps = 0.0f;
            opponent_state_.staged = true;
            opponent_state_.gear = 1;
        }
        phase_ = RacePhase::TREE_COUNTDOWN;
        tree_timer_sec_ = 0.0f;
        tree_step_ = 1;
    }
}

float DragRaceSession::ComputeGripFactor(const OwnedCar& car,
                                         const ComputedCarStats& stats,
                                         float tire_temp_c) const {
    // Bell-curve efficiency around stats.optimal_tire_temp_c
    float diff = tire_temp_c - stats.optimal_tire_temp_c;
    float sigma = (diff < 0.0f) ? 34.0f : 26.0f;  // Overheated tires get greasy faster
    float temp_eff = std::exp(-(diff * diff) / (2.0f * sigma * sigma));
    float temp_mult = 0.72f + 0.36f * temp_eff;   // Up to 1.08x grip right in the green window!

    // Lower tire pressure (down toward 15-19 PSI) improves launch contact patch
    float psi = std::clamp(car.tuning.tire_pressure_psi, 12.0f, 44.0f);
    float psi_mult = 1.08f - ((psi - 16.0f) / 28.0f) * 0.16f;

    return stats.base_tire_grip * temp_mult * psi_mult;
}

VehicleControlInput DragRaceSession::ComputeOpponentAI(float /*dt*/) {
    VehicleControlInput ai{};
    if (!has_opponent_) return ai;

    if (phase_ == RacePhase::BURNOUT) {
        float opt = opponent_stats_.optimal_tire_temp_c;
        if (opponent_state_.tire_temp_c < opt - 4.0f && burnout_timer_sec_ > 2.5f) {
            ai.brake = 1.0f;
            ai.throttle = 0.88f;
        } else {
            ai.brake = 0.0f;
            ai.throttle = (opponent_state_.position_m < -0.25f) ? 0.28f : 0.0f;
            if (opponent_state_.position_m >= -0.25f) ai.brake = 0.8f;
        }
        return ai;
    }

    if (phase_ == RacePhase::STAGING) {
        if (opponent_state_.position_m < -0.1f) {
            ai.throttle = 0.25f;
        } else {
            ai.brake = 1.0f;
        }
        return ai;
    }

    if (phase_ == RacePhase::TREE_COUNTDOWN) {
        // Hold clutch + launch control RPM while waiting for green
        ai.clutch = 1.0f;
        ai.throttle = 0.85f;
        return ai;
    }

    if (phase_ == RacePhase::RACING) {
        if (opponent_state_.finished) {
            ai.throttle = 0.0f;
            ai.brake = 0.8f;
            return ai;
        }
        if (race_clock_sec_ < ai_target_rt_) {
            ai.clutch = 1.0f;
            ai.throttle = 0.90f;
            return ai;
        }

        // Modulate throttle slightly if massive wheelspin
        ai.throttle = (opponent_state_.wheel_slip_ratio > 0.45f)
                          ? std::clamp(1.0f - (opponent_state_.wheel_slip_ratio - 0.45f) * 0.5f, 0.58f, 1.0f)
                          : 1.0f;

        float shift_rpm = opponent_stats_.redline_rpm * (0.93f + 0.05f * ai_skill_);
        int max_gears = static_cast<int>(opponent_car_.tuning.gear_ratios.size());
        if (opponent_state_.gear < max_gears &&
            opponent_state_.shift_timer <= 0.0f &&
            opponent_state_.rpm >= shift_rpm &&
            opponent_state_.wheel_slip_ratio < 0.55f) {
            ai.shift_up = true;
        }

        if (opponent_state_.gear >= 2 &&
            opponent_state_.nos_remaining_sec > 0.05f &&
            opponent_state_.engine_temp_c < opponent_stats_.max_safe_temp_c - 7.0f) {
            ai.nitro = true;
        }
    }
    return ai;
}

void DragRaceSession::StepVehicle(const GameDatabase& db,
                                  const OwnedCar& car,
                                  const ComputedCarStats& stats,
                                  const VehicleControlInput& in,
                                  bool in_burnout_phase,
                                  bool hold_at_line,
                                  VehicleSimState& st) {
    const float dt = kFixedDt;
    st.just_blew_engine = false;
    st.just_backfired = false;
    st.bov_event_strength = std::max(0.0f, st.bov_event_strength - dt * 3.5f);
    st.backfire_intensity = std::max(0.0f, st.backfire_intensity - dt * 6.5f);

    const CarDef* cdef = db.FindCar(car.car_id);
    const EngineDef* edef = db.FindEngine(car.engine_id);
    const ForcedInductionDef* fi = db.FindForcedInduction(car.fi_id);
    const NitrousDef* nos = db.FindNitrous(car.nos_id);
    if (cdef == nullptr || edef == nullptr) return;

    float wheel_r = std::max(0.24f, cdef->visual.wheel_radius_m);
    int num_gears = static_cast<int>(car.tuning.gear_ratios.size());

    // Manual gear changes
    if (in.shift_up && st.gear < num_gears && st.shift_timer <= 0.0f) {
        st.gear++;
        float clutch_bonus = (in.clutch > 0.35f) ? 0.72f : 1.0f;
        st.shift_timer = stats.shift_duration_sec * clutch_bonus;
        if (st.current_boost_bar > 0.25f && stats.has_turbo) {
            st.bov_event_strength = std::clamp(st.current_boost_bar / 1.5f, 0.3f, 1.0f);
            st.current_boost_bar *= 0.62f;
        }
        if (st.rpm > stats.redline_rpm * 0.72f) {
            st.backfire_intensity = 1.0f;
            st.just_backfired = true;
        }
    } else if (in.shift_down && st.gear > 0 && st.shift_timer <= 0.0f) {
        st.gear--;
        st.shift_timer = stats.shift_duration_sec * 0.85f;
        if (st.rpm > stats.redline_rpm * 0.55f) {
            st.backfire_intensity = 0.75f;
            st.just_backfired = true;
        }
    }

    if (st.shift_timer > 0.0f) {
        st.shift_timer = std::max(0.0f, st.shift_timer - dt);
    }

    if (st.rev_limiter_timer > 0.0f) {
        st.rev_limiter_timer = std::max(0.0f, st.rev_limiter_timer - dt);
    }

    float eff_throttle = (st.engine_blown || st.rev_limiter_timer > 0.0f) ? 0.0f : in.throttle;
    if (st.shift_timer > 0.0f) eff_throttle *= 0.15f;

    // Launch control when staged or holding clutch at low speed
    bool launch_ctrl_active = (!in_burnout_phase && st.speed_mps < 1.2f &&
                               (hold_at_line || in.clutch > 0.5f || st.gear == 0) &&
                               in.throttle > 0.5f);
    float lc_rpm = std::clamp(car.tuning.launch_control_rpm, stats.idle_rpm + 600.0f, stats.redline_rpm - 100.0f);
    if (launch_ctrl_active && st.rpm > lc_rpm) {
        eff_throttle = 0.0f;
        if (st.backfire_intensity < 0.25f) {
            st.backfire_intensity = 0.65f;
            st.just_backfired = true;
        }
    }

    // Forced induction boost dynamics
    float target_boost = std::clamp(car.tuning.boost_target_bar, 0.0f, stats.max_boost_bar);
    if (!st.engine_blown && target_boost > 0.01f) {
        float min_ratio = (fi != nullptr && fi->type != "STOCK") ? fi->min_spool_rpm_ratio : 0.28f;
        float spool_rate = (fi != nullptr && fi->type != "STOCK") ? fi->spool_rate : 4.2f;
        if (stats.has_supercharger) {
            float rpm_norm = std::clamp((st.rpm - stats.idle_rpm) / std::max(1000.0f, stats.redline_rpm - stats.idle_rpm), 0.0f, 1.0f);
            float desired = target_boost * (0.25f + 0.75f * rpm_norm) * (0.2f + 0.8f * in.throttle);
            st.current_boost_bar += (desired - st.current_boost_bar) * std::min(1.0f, dt * 16.0f);
        } else {
            float spool_start_rpm = stats.idle_rpm + (stats.redline_rpm - stats.idle_rpm) * min_ratio;
            float spool_norm = std::clamp((st.rpm - spool_start_rpm) / std::max(800.0f, stats.redline_rpm * 0.45f), 0.0f, 1.0f);
            float desired = target_boost * spool_norm * in.throttle;
            if (desired >= st.current_boost_bar) {
                st.current_boost_bar += (desired - st.current_boost_bar) * std::min(1.0f, dt * spool_rate);
            } else {
                if (st.current_boost_bar - desired > 0.45f && in.throttle < 0.2f && st.bov_event_strength < 0.2f) {
                    st.bov_event_strength = std::clamp(st.current_boost_bar / 1.4f, 0.25f, 1.0f);
                }
                st.current_boost_bar += (desired - st.current_boost_bar) * std::min(1.0f, dt * 8.5f);
            }
        }
    } else {
        st.current_boost_bar = std::max(0.0f, st.current_boost_bar - dt * 6.0f);
    }

    // Nitrous oxide activation
    st.nitro_firing = false;
    if (!st.engine_blown && !in_burnout_phase && !hold_at_line &&
        in.nitro && in.throttle > 0.65f && st.gear >= 1 &&
        st.nos_remaining_sec > 0.0f && st.shift_timer <= 0.0f) {
        st.nitro_firing = true;
        st.nos_remaining_sec = std::max(0.0f, st.nos_remaining_sec - dt);
    }

    // Engine torque
    float full_tq = db.SampleEngineTorqueNm(car, st.rpm, st.current_boost_bar, st.nitro_firing);
    float engine_friction_nm = 18.0f + (st.rpm / stats.redline_rpm) * 52.0f;
    float net_engine_tq = st.engine_blown ? -85.0f : (full_tq * eff_throttle - engine_friction_nm * (1.0f - eff_throttle * 0.65f));

    // Burnout mode (Brake + Throttle locks non-driven axle and spins driven tires!)
    bool burnout_lock = in_burnout_phase && (in.brake > 0.35f) && (in.throttle > 0.20f) && !st.engine_blown;
    if (burnout_lock) {
        float gear_ratio = (st.gear >= 1 && st.gear <= num_gears) ? car.tuning.gear_ratios[st.gear - 1] : 3.2f;
        float total_ratio = gear_ratio * car.tuning.final_drive;
        float burnout_load_nm = 115.0f + st.driven_wheel_omega * 1.15f;
        float free_accel_rpm = ((net_engine_tq - burnout_load_nm / std::max(1.0f, total_ratio * 0.35f)) / 0.22f) * dt * 9.5493f;
        st.rpm = std::clamp(st.rpm + free_accel_rpm, stats.idle_rpm, stats.max_rpm + 60.0f);
        if (st.rpm >= stats.max_rpm) {
            st.rev_limiter_timer = 0.055f;
            st.rpm = stats.max_rpm - 110.0f;
            st.backfire_intensity = 1.0f;
            st.just_backfired = true;
        }
        st.driven_wheel_omega = (st.rpm * 0.104719755f) / std::max(1.0f, total_ratio);
        st.wheel_slip_ratio = std::clamp(st.driven_wheel_omega * wheel_r / 18.0f, 0.2f, 2.5f);
        st.wheel_rotation_rad += st.driven_wheel_omega * dt;
        st.speed_mps = std::max(0.0f, st.speed_mps - 8.0f * dt);
        st.position_m += (0.28f * dt);  // Slight creep forward in burnout box

        // Heat tires rapidly!
        st.tire_temp_c += (14.5f + st.wheel_slip_ratio * 7.5f) * dt;
    } else {
        float clutch_engagement = (st.gear == 0 || st.shift_timer > 0.0f || hold_at_line)
                                      ? 0.0f
                                      : std::clamp(1.0f - in.clutch, 0.0f, 1.0f);

        if (clutch_engagement < 0.05f) {
            // Free-revving engine
            float flywheel_inertia = 0.18f + edef->displacement_l * 0.025f;
            float d_omega = net_engine_tq / flywheel_inertia;
            st.rpm += (d_omega * 9.5492966f) * dt;
            if (st.rpm < stats.idle_rpm && !st.engine_blown) {
                st.rpm += (stats.idle_rpm - st.rpm) * std::min(1.0f, dt * 14.0f);
            }
            if (st.rpm >= stats.max_rpm) {
                st.rev_limiter_timer = 0.055f;
                st.rpm = stats.max_rpm - 120.0f;
                st.backfire_intensity = 1.0f;
                st.just_backfired = true;
            }
            st.rpm = std::clamp(st.rpm, st.engine_blown ? 0.0f : stats.idle_rpm * 0.85f, stats.max_rpm + 50.0f);

            float drag_force = 0.5f * 1.225f * cdef->drag_cd * 2.05f * st.speed_mps * st.speed_mps;
            float roll_force = stats.total_weight_kg * 9.81f * 0.015f;
            float brake_force = hold_at_line ? 40000.0f : (in.brake * stats.brake_force_n);
            float decel = (drag_force + roll_force + brake_force) / stats.total_weight_kg;
            st.speed_mps = std::max(0.0f, st.speed_mps - decel * dt);
            st.accel_mps2 = -decel;
            st.wheel_slip_ratio = 0.0f;
            st.driven_wheel_omega = st.speed_mps / wheel_r;
            st.wheel_rotation_rad += st.driven_wheel_omega * dt;
        } else {
            // Gear engaged! Compute drivetrain torque and tire traction limit
            float gear_ratio = car.tuning.gear_ratios[std::clamp(st.gear - 1, 0, num_gears - 1)];
            float total_ratio = gear_ratio * car.tuning.final_drive;
            float driveline_eff = (cdef->drivetrain == "AWD") ? 0.86f : 0.91f;

            float wheel_torque = std::max(-2500.0f, net_engine_tq) * total_ratio * driveline_eff * clutch_engagement;
            float drive_force_req = wheel_torque / wheel_r;

            // Dynamic normal load transfer under longitudinal acceleration
            float total_normal_n = stats.total_weight_kg * 9.81f;
            float prev_ax = std::clamp(st.accel_mps2, -12.0f, 22.0f);
            float load_transfer_n = stats.total_weight_kg * prev_ax * 0.21f;  // h_cg / wheelbase ~ 0.21

            float driven_normal_n = total_normal_n;
            if (cdef->drivetrain == "FWD") {
                driven_normal_n = std::max(total_normal_n * 0.24f, total_normal_n * 0.60f - load_transfer_n);
            } else if (cdef->drivetrain == "RWD") {
                driven_normal_n = std::min(total_normal_n * 0.96f, total_normal_n * 0.52f + load_transfer_n);
            } else {
                // AWD uses all four tires with slight efficiency factor
                driven_normal_n = total_normal_n * 0.94f;
            }

            float mu = ComputeGripFactor(car, stats, st.tire_temp_c);
            // Prepared drag strip VHT rubber bonus near launch pad
            float surface_vht = (st.position_m < 60.0f) ? 1.18f : 1.08f;
            float max_traction_n = driven_normal_n * mu * surface_vht;

            float actual_drive_force = drive_force_req;
            if (drive_force_req > max_traction_n && drive_force_req > 0.0f) {
                // Wheelspin! Kinetic friction drops slightly below static peak
                float excess_ratio = (drive_force_req - max_traction_n) / std::max(500.0f, max_traction_n);
                st.wheel_slip_ratio = std::clamp(excess_ratio, 0.05f, 2.2f);
                float kinetic_penalty = std::clamp(1.0f - 0.17f * std::min(1.2f, st.wheel_slip_ratio), 0.76f, 0.98f);
                actual_drive_force = max_traction_n * kinetic_penalty;

                // Spinning wheels rev higher than road speed
                float road_rpm = ((st.speed_mps / wheel_r) * total_ratio) * 9.5492966f;
                float spin_rpm_target = road_rpm + st.wheel_slip_ratio * 2400.0f;
                st.rpm += (spin_rpm_target - st.rpm) * std::min(1.0f, dt * 14.0f);

                // Wheelspin heats tires slightly
                st.tire_temp_c += st.wheel_slip_ratio * 4.0f * dt;
            } else {
                st.wheel_slip_ratio = std::max(0.0f, st.wheel_slip_ratio - dt * 6.0f);
                float road_rpm = ((st.speed_mps / wheel_r) * total_ratio) * 9.5492966f;
                // Smooth clutch coupling near launch
                float min_coupled_rpm = stats.idle_rpm + in.throttle * 550.0f;
                float target_rpm = std::max(min_coupled_rpm, road_rpm);
                st.rpm += (target_rpm - st.rpm) * std::min(1.0f, dt * 22.0f);
            }

            // Rev limiter check in gear!
            if (st.rpm >= stats.max_rpm) {
                st.rpm = stats.max_rpm - 95.0f;
                st.rev_limiter_timer = 0.050f;
                actual_drive_force = std::min(actual_drive_force, 0.0f);
                st.backfire_intensity = 1.0f;
                st.just_backfired = true;
            }

            // Aerodynamic drag + tire rolling resistance (higher at low PSI!)
            float psi_roll_mult = 1.0f + std::max(0.0f, (28.0f - car.tuning.tire_pressure_psi)) * 0.018f;
            float aero_drag_n = 0.5f * 1.225f * cdef->drag_cd * 2.08f * st.speed_mps * st.speed_mps;
            float roll_drag_n = (st.speed_mps > 0.05f) ? (total_normal_n * 0.014f * psi_roll_mult) : 0.0f;
            float brake_n = in.brake * stats.brake_force_n;

            float net_force_n = actual_drive_force - aero_drag_n - roll_drag_n - brake_n;
            st.accel_mps2 = net_force_n / stats.total_weight_kg;
            if (st.speed_mps <= 0.01f && st.accel_mps2 < 0.0f) {
                st.accel_mps2 = 0.0f;
                st.speed_mps = 0.0f;
            } else {
                st.speed_mps = std::max(0.0f, st.speed_mps + st.accel_mps2 * dt);
            }

            st.driven_wheel_omega = (st.speed_mps / wheel_r) * (1.0f + st.wheel_slip_ratio * 0.65f);
            st.wheel_rotation_rad += st.driven_wheel_omega * dt;
        }

        if (!hold_at_line) {
            st.position_m += st.speed_mps * dt;
        }
        // Subtle tire cooling toward ambient while rolling smoothly
        if (st.wheel_slip_ratio < 0.1f) {
            st.tire_temp_c += (35.0f - st.tire_temp_c) * 0.018f * dt;
        }
    }

    // Chassis pitch / weight transfer & wheelie spring-damper physics!
    float stiffness = std::clamp(car.tuning.suspension_stiffness, 0.10f, 1.0f);
    float accel_g = st.accel_mps2 / 9.81f;
    float pitch_target = accel_g * (2.6f - stiffness * 1.45f);
    // High-grip RWD cars with high launch G pull dramatic wheelies!
    if (cdef->drivetrain == "RWD" && accel_g > 1.05f && st.wheel_slip_ratio < 0.25f) {
        pitch_target += (accel_g - 1.05f) * (7.5f - stiffness * 4.2f);
    }
    pitch_target = std::clamp(pitch_target, -2.5f, 11.5f);
    float spring_k = 55.0f + stiffness * 65.0f;
    float damper_c = 11.5f + stiffness * 6.0f;
    float pitch_acc = (pitch_target - st.chassis_pitch_deg) * spring_k - st.pitch_vel_deg * damper_c;
    st.pitch_vel_deg += pitch_acc * dt;
    st.chassis_pitch_deg += st.pitch_vel_deg * dt;

    // Engine thermal simulation & catastrophic overheating!
    if (!st.engine_blown) {
        float rpm_ratio = st.rpm / std::max(1000.0f, stats.redline_rpm);
        float heat_gen = 0.0f;
        if (rpm_ratio > 0.85f) {
            heat_gen += (rpm_ratio - 0.85f) * 26.0f * in.throttle;
        }
        if (st.rev_limiter_timer > 0.0f || st.rpm > stats.redline_rpm) {
            heat_gen += 11.5f;
        }
        if (st.current_boost_bar > 0.8f) {
            float fi_heat = (fi != nullptr) ? fi->heat_factor : 1.1f;
            heat_gen += (st.current_boost_bar - 0.8f) * 4.8f * fi_heat * in.throttle;
        }
        if (st.nitro_firing && nos != nullptr) {
            heat_gen += nos->heat_per_sec;
        }

        const MechPartDef* internals = db.FindMechPart(car.internals_id);
        float int_heat_mult = internals ? internals->heat_mult : 1.0f;
        heat_gen = (heat_gen * int_heat_mult) / std::max(0.8f, edef->thermal_capacity);

        float airflow_cool = (1.6f + st.speed_mps * 0.065f) * std::max(0.0f, (st.engine_temp_c - 88.0f) / 22.0f);
        st.engine_temp_c = std::clamp(st.engine_temp_c + (heat_gen - airflow_cool) * dt, 75.0f, 165.0f);

        if (st.engine_temp_c >= stats.max_safe_temp_c) {
            float over = st.engine_temp_c - stats.max_safe_temp_c;
            st.overload_timer += (1.0f + over * 0.35f) * dt;
            if (st.overload_timer >= 1.35f) {
                st.engine_blown = true;
                st.just_blew_engine = true;
                st.nitro_firing = false;
                st.current_boost_bar = 0.0f;
            }
        } else {
            st.overload_timer = std::max(0.0f, st.overload_timer - dt * 0.8f);
        }
    } else {
        st.rpm = std::max(0.0f, st.rpm - 3200.0f * dt);
    }
}

void DragRaceSession::StepFixed(const GameDatabase& db, const VehicleControlInput& player_input) {
    const float dt = kFixedDt;
    VehicleControlInput ai_input = ComputeOpponentAI(dt);

    if (phase_ == RacePhase::BURNOUT) {
        burnout_timer_sec_ -= dt;
        StepVehicle(db, player_car_, player_stats_, player_input, true, false, player_state_);
        if (has_opponent_) {
            StepVehicle(db, opponent_car_, opponent_stats_, ai_input, true, false, opponent_state_);
        }

        if (player_state_.position_m >= -0.20f) {
            player_state_.position_m = 0.0f;
            player_state_.speed_mps = 0.0f;
            player_state_.staged = true;
        }
        if (has_opponent_ && opponent_state_.position_m >= -0.20f) {
            opponent_state_.position_m = 0.0f;
            opponent_state_.speed_mps = 0.0f;
            opponent_state_.staged = true;
        }

        if (burnout_timer_sec_ <= 0.0f || player_state_.staged) {
            phase_ = RacePhase::STAGING;
        }
        return;
    }

    if (phase_ == RacePhase::STAGING) {
        // Automatically creep cars into the staging beam
        VehicleControlInput p_stage = player_input;
        if (!player_state_.staged) {
            p_stage.brake = 0.0f;
            p_stage.clutch = 0.0f;
            p_stage.throttle = std::max(0.32f, player_input.throttle);
            StepVehicle(db, player_car_, player_stats_, p_stage, false, false, player_state_);
            if (player_state_.position_m >= 0.0f) {
                player_state_.position_m = 0.0f;
                player_state_.speed_mps = 0.0f;
                player_state_.staged = true;
            }
        } else {
            StepVehicle(db, player_car_, player_stats_, player_input, false, true, player_state_);
        }

        if (has_opponent_) {
            if (!opponent_state_.staged) {
                opponent_state_.position_m = std::min(0.0f, opponent_state_.position_m + 3.2f * dt);
                if (opponent_state_.position_m >= -0.05f) {
                    opponent_state_.position_m = 0.0f;
                    opponent_state_.speed_mps = 0.0f;
                    opponent_state_.staged = true;
                }
            } else {
                StepVehicle(db, opponent_car_, opponent_stats_, ai_input, false, true, opponent_state_);
            }
        }

        if (player_state_.staged && (!has_opponent_ || opponent_state_.staged)) {
            phase_ = RacePhase::TREE_COUNTDOWN;
            tree_timer_sec_ = 0.0f;
            tree_step_ = 1;
        }
        return;
    }

    if (phase_ == RacePhase::TREE_COUNTDOWN) {
        tree_timer_sec_ += dt;
        // Christmas Tree timing:
        // 0.0 - 0.6s: Stage bulbs lit (step 1)
        // 0.6 - 1.1s: Amber 1 (step 2)
        // 1.1 - 1.6s: Amber 2 (step 3)
        // 1.6 - 2.1s: Amber 3 (step 4)
        // 2.1s: GREEN LIGHT! (step 5)
        if (tree_timer_sec_ < 0.60f) tree_step_ = 1;
        else if (tree_timer_sec_ < 1.10f) tree_step_ = 2;
        else if (tree_timer_sec_ < 1.60f) tree_step_ = 3;
        else if (tree_timer_sec_ < 2.10f) tree_step_ = 4;

        // Check if player releases clutch & brake with throttle during Ambers -> False Start (Red Light)!
        bool player_holding = (player_input.brake > 0.25f || player_input.clutch > 0.50f || player_input.throttle < 0.10f);
        StepVehicle(db, player_car_, player_stats_, player_input, false, player_holding, player_state_);
        if (has_opponent_) {
            StepVehicle(db, opponent_car_, opponent_stats_, ai_input, false, true, opponent_state_);
        }

        if (!player_holding && tree_step_ >= 2 && player_state_.position_m > 0.12f) {
            // jumped the beam before green!
            player_state_.telemetry.false_start_red_light = true;
            player_state_.telemetry.reaction_recorded = true;
            player_state_.telemetry.reaction_time_sec = tree_timer_sec_ - 2.10f;  // negative RT
            tree_step_ = 6;  // Red Light!
            phase_ = RacePhase::RACING;
            green_dropped_ = true;
            race_clock_sec_ = 0.0f;
            return;
        }

        if (tree_timer_sec_ >= 2.10f) {
            tree_step_ = 5;  // Green!
            phase_ = RacePhase::RACING;
            green_dropped_ = true;
            race_clock_sec_ = 0.0f;
        }
        return;
    }

    if (phase_ == RacePhase::RACING) {
        race_clock_sec_ += dt;

        StepVehicle(db, player_car_, player_stats_, player_input, false, false, player_state_);
        if (has_opponent_) {
            StepVehicle(db, opponent_car_, opponent_stats_, ai_input, false, false, opponent_state_);
        }

        auto update_telemetry = [&](VehicleSimState& st) {
            float kmh = st.speed_mps * 3.6f;
            float g = st.accel_mps2 / 9.81f;
            st.telemetry.peak_speed_kmh = std::max(st.telemetry.peak_speed_kmh, kmh);
            st.telemetry.peak_accel_g = std::max(st.telemetry.peak_accel_g, g);

            if (!st.telemetry.reaction_recorded && st.position_m > 0.12f) {
                st.telemetry.reaction_recorded = true;
                st.telemetry.reaction_time_sec = race_clock_sec_;
            }
            // Elapsed Time (ET) on a real drag strip starts once the car leaves the staging beam!
            float et = st.telemetry.reaction_recorded
                           ? std::max(0.01f, race_clock_sec_ - std::max(0.0f, st.telemetry.reaction_time_sec))
                           : race_clock_sec_;

            if (st.telemetry.time_60ft_sec <= 0.0f && st.position_m >= 18.288f) {
                st.telemetry.time_60ft_sec = et;
            }
            if (st.telemetry.time_eighth_sec <= 0.0f && st.position_m >= 201.168f) {
                st.telemetry.time_eighth_sec = et;
                st.telemetry.speed_eighth_kmh = kmh;
            }
            if (st.telemetry.time_quarter_sec <= 0.0f && st.position_m >= 402.336f) {
                st.telemetry.time_quarter_sec = et;
                st.telemetry.speed_quarter_kmh = kmh;
            }
            if (st.telemetry.time_half_sec <= 0.0f && st.position_m >= 804.672f) {
                st.telemetry.time_half_sec = et;
                st.telemetry.speed_half_kmh = kmh;
            }
            if (!st.finished && st.position_m >= target_distance_m_) {
                st.finished = true;
                st.telemetry.finish_time_sec = race_clock_sec_;  // Total heads-up time (RT + ET)
                st.telemetry.finish_speed_kmh = kmh;
            }
        };

        update_telemetry(player_state_);
        if (has_opponent_) update_telemetry(opponent_state_);

        // End race when player finishes, or blows engine and stops, or times out
        bool player_dead = player_state_.engine_blown && player_state_.speed_mps < 0.8f;
        bool both_done = has_opponent_
                             ? ((player_state_.finished || player_dead) && (opponent_state_.finished || race_clock_sec_ > 45.0f))
                             : (player_state_.finished || player_dead);

        if (both_done) {
            post_finish_timer_ += dt;
            if (post_finish_timer_ >= 0.65f) {
                phase_ = RacePhase::FINISHED;
                if (!has_opponent_) {
                    player_won_ = player_state_.finished && !player_state_.telemetry.false_start_red_light;
                } else {
                    if (player_state_.telemetry.false_start_red_light || !player_state_.finished) {
                        player_won_ = false;
                    } else if (!opponent_state_.finished) {
                        player_won_ = true;
                    } else {
                        player_won_ = (player_state_.telemetry.finish_time_sec <= opponent_state_.telemetry.finish_time_sec);
                    }
                }
            }
        }
    }
}

}  // namespace drag
