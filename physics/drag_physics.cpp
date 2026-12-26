#include "drag_physics.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace drag {

namespace {

constexpr float kGreenSec = 2.10f;  // stage bulbs, three ambers half a second apart and the green

// True with the given chance per second
bool FailsNow(VehicleSimState& st, float chance_per_sec, float dt) {
    if (st.luck == 0) return false;
    st.luck ^= st.luck << 13;
    st.luck ^= st.luck >> 17;
    st.luck ^= st.luck << 5;
    return static_cast<float>(st.luck >> 8) / 16777216.0f < chance_per_sec * dt;
}

}  // namespace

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
    st.clutch_health = car.ClutchHealth();
    st.engine_health = car.Health(WearPart::ENGINE);
    st.turbo_health = car.Health(WearPart::TURBO);
    st.gearbox_health = car.Health(WearPart::GEARBOX);
    st.tire_health = car.Health(WearPart::TIRES);
    st.tire_temp_c = std::min(30.0f, rules_.conditions.track_c + 2.0f);
    st.tire_core_c = st.tire_temp_c;

    const NitrousDef* nos = db.FindNitrous(car.nos_id);
    if (nos != nullptr) {
        st.nos_capacity_sec = nos->capacity_sec;
        st.nos_remaining_sec = nos->capacity_sec;
        st.nos_bottles = nos->capacity_sec > 0.01f ? std::clamp(car.nos_bottles, 1, GameDatabase::kMaxBottles) : 0;
    }
}

void DragRaceSession::Initialize(const GameDatabase& db,
                                 const OwnedCar& player_car,
                                 const OwnedCar* opponent_car,
                                 float opponent_ai_skill,
                                 float target_distance_m,
                                 const RaceRules& rules) {
    rules_ = rules;
    player_car_ = player_car;
    player_stats_ = db.ComputeCarStats(player_car_);
    player_setup_ = VehicleSetup::Build(db, player_car_, player_stats_);
    InitVehicleState(db, player_car_, player_stats_, player_state_);
    player_state_.luck = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;

    has_opponent_ = (opponent_car != nullptr);
    if (has_opponent_) {
        opponent_car_ = *opponent_car;
        opponent_stats_ = db.ComputeCarStats(opponent_car_);
        opponent_setup_ = VehicleSetup::Build(db, opponent_car_, opponent_stats_);
        InitVehicleState(db, opponent_car_, opponent_stats_, opponent_state_);
        ai_skill_ = std::clamp(opponent_ai_skill, 0.50f, 0.99f);
        // Higher skill -> faster reaction time (0.045s to 0.20s)
        ai_target_rt_ = std::max(0.042f, 0.26f - ai_skill_ * 0.21f);
        rival_dice_ = player_state_.luck * 2654435761u | 1u;
        ai_shift_miss_ = 0.0f;
        ai_last_gear_ = 1;
        ai_jumps_ = false;
        if (!rules_.steady_rival) {
            // Nobody leaves the same way twice, and the less skilled ones now and then jump the start
            ai_target_rt_ = std::max(0.012f, ai_target_rt_ + (RivalDice() - 0.45f) * (0.03f + (1.0f - ai_skill_) * 0.22f));
            ai_jumps_ = RivalDice() < (1.0f - ai_skill_) * 0.09f;
        }
    }
    player_delay_ = opponent_delay_ = 0.0f;
    if (has_opponent_ && rules_.Handicap()) {
        player_delay_ = std::max(0.0f, rules_.opponent_dial_sec - rules_.player_dial_sec);
        opponent_delay_ = std::max(0.0f, rules_.player_dial_sec - rules_.opponent_dial_sec);
    }

    target_distance_m_ = target_distance_m;
    phase_ = RacePhase::BURNOUT;
    burnout_timer_sec_ = 11.0f;
    tree_timer_sec_ = 0.0f;
    tree_step_ = 0;
    race_clock_sec_ = 0.0f;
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
    // Too soft for this carcass: the middle of the tread lifts off the asphalt
    const float softest = VehicleSetup::TirePressureRef(car.tires_id) - 11.0f;
    if (psi < softest) psi_mult -= (softest - psi) * 0.030f;

    return stats.base_tire_grip * temp_mult * psi_mult * rules_.conditions.SurfaceGrip() * rules_.conditions.WeatherGrip(stats.wet_grip);
}

float DragRaceSession::RivalDice() {
    rival_dice_ ^= rival_dice_ << 13;
    rival_dice_ ^= rival_dice_ >> 17;
    rival_dice_ ^= rival_dice_ << 5;
    return static_cast<float>(rival_dice_ >> 8) / 16777216.0f;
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
        ai.clutch = (ai_jumps_ && tree_timer_sec_ > kGreenSec - 0.10f) ? 0.0f : 1.0f;
        ai.throttle = 0.85f;
        return ai;
    }

    if (phase_ == RacePhase::RACING) {
        if (opponent_state_.finished) {
            ai.throttle = 0.0f;
            ai.brake = 0.8f;
            return ai;
        }
        if (race_clock_sec_ < ai_target_rt_ + opponent_delay_ && !opponent_state_.telemetry.false_start_red_light) {
            ai.clutch = 1.0f;
            ai.throttle = 0.90f;
            return ai;
        }

        // Modulate throttle slightly if massive wheelspin
        ai.throttle = (opponent_state_.wheel_slip_ratio > 0.45f && rules_.rival_trim < 0.0f)
                          ? std::clamp(1.0f - (opponent_state_.wheel_slip_ratio - 0.45f) * 0.5f, 0.58f, 1.0f)
                          : 1.0f;

        if (opponent_state_.gear != ai_last_gear_) {
            // Each change comes a little early or late, and sometimes the gear does not go in at the first try
            ai_last_gear_ = opponent_state_.gear;
            if (!rules_.steady_rival) {
                ai_shift_miss_ = (RivalDice() - 0.5f) * 0.10f * (1.05f - ai_skill_);
                if (opponent_stats_.shift_power_cut > 0.6f && RivalDice() < (1.0f - ai_skill_) * 0.10f) opponent_state_.missed_shift_timer = 0.30f + 0.25f * RivalDice();
            }
        }
        const float best_rpm = std::min(opponent_state_.best_shift_rpm, opponent_stats_.redline_rpm * 0.985f);
        const float shift_rpm = std::min(best_rpm * (1.0f - (1.0f - ai_skill_) * 0.05f + ai_shift_miss_), opponent_stats_.redline_rpm * 0.99f);
        int max_gears = static_cast<int>(opponent_car_.tuning.gear_ratios.size());
        if (opponent_state_.gear < max_gears &&
            opponent_state_.shift_timer <= 0.0f &&
            opponent_state_.rpm >= shift_rpm &&
            // The wheels have to be up to speed too, not just the engine with the clutch still slipping
            opponent_state_.gear >= 1 &&
            opponent_state_.driven_wheel_omega * opponent_setup_.ratio[static_cast<size_t>(opponent_state_.gear - 1)] * 9.5492966f >= shift_rpm * 0.80f &&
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
                                  const VehicleSetup& setup,
                                  const VehicleControlInput& in,
                                  bool in_burnout_phase,
                                  bool hold_at_line,
                                  VehicleSimState& st) {
    const float dt = kFixedDt;
    st.exhaust_flame = stats.has_turbo ? 1.0f : std::clamp((stats.peak_hp - 120.0f) / 160.0f, 0.0f, 1.0f);
    st.bov_event_strength = std::max(0.0f, st.bov_event_strength - dt * 3.5f);
    st.backfire_intensity = std::max(0.0f, st.backfire_intensity - dt * 6.5f);

    const CarDef* cdef = db.FindCar(car.car_id);
    const EngineDef* edef = db.FindEngine(car.engine_id);
    const ForcedInductionDef* fi = db.FindForcedInduction(car.fi_id);
    const NitrousDef* nos = db.FindNitrous(car.nos_id);
    if (cdef == nullptr || edef == nullptr) return;

    const float wheel_r = setup.wheel_r;
    const int num_gears = static_cast<int>(setup.ratio.size());
    st.best_shift_rpm = setup.best_shift[static_cast<size_t>(std::clamp(st.gear, 1, num_gears) - 1)];
    st.lights = car.tuning.shift_light_custom ? ShiftLights{car.tuning.shift_yellow_rpm, car.tuning.shift_green_rpm, car.tuning.shift_red_rpm}
                                              : ShiftLights::Automatic(st.best_shift_rpm, stats);
    st.shift_grade_timer = std::max(0.0f, st.shift_grade_timer - dt);

    // Automatics change up by themselves when they are told to
    const bool auto_up = car.tuning.auto_shift && st.luck != 0 && stats.shift_power_cut < 0.6f && !in_burnout_phase && !hold_at_line && st.gear >= 1 &&
                         st.speed_mps > 3.0f && st.rpm >= std::min(st.best_shift_rpm, stats.redline_rpm * 0.985f) && in.throttle > 0.2f &&
                         st.driven_wheel_omega * setup.ratio[static_cast<size_t>(st.gear - 1)] * 9.5492966f > st.best_shift_rpm * 0.80f;
    st.missed_shift_timer = std::max(0.0f, st.missed_shift_timer - dt);

    // Manual gear changes
    if ((in.shift_up || auto_up) && st.gear < num_gears && st.shift_timer <= 0.0f && st.missed_shift_timer <= 0.0f) {
        // Shifting right where the next gear starts to pull harder is quicker and loses no drive
        float shift_mult = 1.0f;
        if (!in_burnout_phase && st.gear >= 1 && st.speed_mps > 3.0f) {
            const float miss = (st.rpm - st.best_shift_rpm) / std::max(1000.0f, stats.redline_rpm);
            st.shift_grade = (std::abs(miss) < 0.022f) ? 3 : ((std::abs(miss) < 0.055f) ? 2 : (miss < 0.0f ? 1 : -1));
            st.shift_grade_timer = auto_up ? 0.0f : 0.9f;
            shift_mult = (st.shift_grade == 3) ? 0.72f : ((st.shift_grade == 2) ? 0.90f : 1.0f);
        }
        st.gear++;
        st.shift_timer = stats.shift_duration_sec * shift_mult;
        if (st.luck != 0 && !in_burnout_phase) {
            // Every change under load takes a little off the gears, more with torque the gearbox was not made for
            const float load = db.SampleEngineTorqueNm(car, st.rpm, st.current_boost_bar, st.nitro_firing) / std::max(200.0f, stats.clutch_capacity_nm * 0.55f);
            st.gearbox_health = std::max(0.0f, st.gearbox_health - 0.0022f * stats.gearbox_abuse * (0.4f + load) * (st.shift_grade == 3 ? 0.7f : 1.0f));
            if (st.gearbox_health < 0.40f && FailsNow(st, (0.40f - st.gearbox_health) * 0.9f, 1.0f)) st.missed_shift_timer = 0.45f;
        }
        if (st.current_boost_bar > 0.25f && stats.has_turbo) {
            st.bov_event_strength = std::clamp(st.current_boost_bar / 1.5f, 0.3f, 1.0f);
            // The wheel keeps turning by itself: only a slow change lets the pressure fall much
            st.current_boost_bar *= 1.0f - std::min(0.26f, st.shift_timer * 0.80f) * stats.shift_power_cut;
        }
        if (st.rpm > stats.redline_rpm * 0.72f) {
            st.backfire_intensity = 0.35f + 0.65f * stats.crackle;
            st.just_backfired = true;
            st.overrun_timer = 0.55f * stats.crackle;
        }
    } else if (in.shift_down && st.gear > 0 && st.shift_timer <= 0.0f &&
               // Gearboxes with a computer refuse a change that would break the engine; a lever does not
               !(stats.shift_power_cut < 0.6f && st.gear > 1 && st.speed_mps / wheel_r * setup.ratio[static_cast<size_t>(st.gear - 2)] * 9.5492966f > stats.max_rpm)) {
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
    if (st.shift_timer > 0.0f) eff_throttle *= 1.0f - 0.92f * stats.shift_power_cut;
    if (st.missed_shift_timer > 0.0f) eff_throttle *= 0.25f;

    // Lifting off with revs on: a tuned engine keeps throwing fuel into the hot exhaust for a moment
    if (st.last_throttle > 0.55f && in.throttle < 0.25f && st.rpm > stats.redline_rpm * 0.42f && stats.crackle > 0.10f) st.overrun_timer = 0.35f + 1.05f * stats.crackle;
    st.last_throttle += (in.throttle - st.last_throttle) * std::min(1.0f, dt * 9.0f);
    if (st.overrun_timer > 0.0f && !st.engine_blown) {
        st.overrun_timer -= dt;
        if (FailsNow(st, 4.0f + 9.0f * stats.crackle, dt)) {
            st.backfire_intensity = std::max(st.backfire_intensity, 0.40f + 0.60f * stats.crackle);
            st.just_backfired = true;
        }
    }

    // Launch control when staged or holding clutch at low speed
    bool launch_ctrl_active = (!in_burnout_phase && st.speed_mps < 1.2f &&
                               (hold_at_line || in.clutch > 0.5f || st.gear == 0) &&
                               in.throttle > 0.5f);
    float lc_rpm = std::clamp(car.tuning.launch_control_rpm, stats.idle_rpm + 600.0f, stats.redline_rpm - 100.0f);
    // The brakes can only hold an automatic up to a point; a transbrake holds it at its full stall speed
    if (stats.torque_converter) lc_rpm = std::min(lc_rpm, stats.stall_rpm * (stats.transbrake ? 1.0f : 0.80f));
    if (launch_ctrl_active && st.rpm > lc_rpm) {
        eff_throttle = 0.0f;
        if (st.backfire_intensity < 0.25f) {
            st.backfire_intensity = 0.65f;
            st.just_backfired = true;
        }
    }

    const int anti_lag = db.PartStage(car.ecu_id) >= 2 ? car.tuning.antilag : 0;
    if (anti_lag > 0 && launch_ctrl_active && stats.has_turbo && st.luck != 0) {
        // Those flames go through the turbine
        st.engine_temp_c += (anti_lag == 2 ? 3.2f : 1.1f) * dt;
        st.turbo_health = std::max(0.0f, st.turbo_health - (anti_lag == 2 ? 0.0060f : 0.0014f) * dt);
        if (st.backfire_intensity < 0.15f && FailsNow(st, anti_lag == 2 ? 14.0f : 5.0f, dt)) {
            st.backfire_intensity = anti_lag == 2 ? 1.0f : 0.6f;
            st.just_backfired = true;
        }
    }

    // Forced induction boost dynamics
    float target_boost = std::clamp(car.tuning.boost_target_bar, 0.0f, stats.max_boost_bar);
    if (!st.engine_blown && target_boost > 0.01f) {
        float min_ratio = (fi != nullptr && fi->type != "STOCK") ? fi->min_spool_rpm_ratio : 0.14f;
        float spool_rate = (fi != nullptr && fi->type != "STOCK") ? fi->spool_rate : 4.2f;
        if (stats.has_supercharger) {
            float rpm_norm = std::clamp((st.rpm - stats.idle_rpm) / std::max(1000.0f, stats.redline_rpm - stats.idle_rpm), 0.0f, 1.0f);
            float desired = target_boost * (0.25f + 0.75f * rpm_norm) * (0.2f + 0.8f * in.throttle);
            st.current_boost_bar += (desired - st.current_boost_bar) * std::min(1.0f, dt * 16.0f);
        } else {
            // It takes many revs to wake a big turbo up, far fewer to keep it awake once it is spinning
            const float awake = std::clamp(st.current_boost_bar / target_boost, 0.0f, 1.0f);
            float spool_start_rpm = stats.idle_rpm + (stats.redline_rpm - stats.idle_rpm) * min_ratio * (1.0f - 0.45f * awake);
            if (stats.torque_converter && st.gear == 1) spool_start_rpm = std::min(spool_start_rpm, stats.stall_rpm * 0.55f);
            float spool_norm = std::clamp((st.rpm - spool_start_rpm) / std::max(700.0f, stats.redline_rpm * ((fi != nullptr && fi->type != "STOCK") ? 0.26f : 0.20f)), 0.0f, 1.0f);
            float desired = target_boost * spool_norm * in.throttle;
            // Anti-lag burns fuel in the exhaust to keep the turbo spinning on the start line and between gears
            if (anti_lag > 0 && launch_ctrl_active) desired = std::max(desired, target_boost * (anti_lag == 2 ? 0.88f : 0.55f));
            // Pushing against a converter loads the engine, and load is what wakes a turbo up
            if (stats.torque_converter && launch_ctrl_active) desired = std::max(desired, target_boost * (stats.transbrake ? 0.80f : 0.60f));
            if (anti_lag == 2 && st.shift_timer > 0.0f) desired = std::max(desired, target_boost * 0.90f);
            if (desired >= st.current_boost_bar) {
                st.current_boost_bar += (desired - st.current_boost_bar) * std::min(1.0f, dt * spool_rate * (1.0f + 1.8f * awake * awake));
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
    const bool nos_ready = !st.engine_blown && !in_burnout_phase && !hold_at_line && in.throttle > 0.65f && st.gear >= 1;
    if (st.luck == 0) {
        // Rivals ration a single bottle
        if (nos_ready && in.nitro && st.nos_remaining_sec > 0.0f && st.shift_timer <= 0.0f) {
            st.nitro_firing = true;
            st.nos_remaining_sec = std::max(0.0f, st.nos_remaining_sec - dt);
        }
    } else {
        // One press opens one bottle and it runs until it is empty. Lifting off only wastes it
        if (in.nitro && !st.nos_button && nos_ready && !st.nos_shot && st.nos_bottles > 0) {
            st.nos_shot = true;
            --st.nos_bottles;
            st.nos_remaining_sec = st.nos_capacity_sec;
        }
        st.nos_button = in.nitro;
        if (st.nos_shot && st.shift_timer <= 0.0f) {
            st.nitro_firing = nos_ready;
            st.nos_remaining_sec = std::max(0.0f, st.nos_remaining_sec - dt);
            if (st.nos_remaining_sec <= 0.0f || st.engine_blown) st.nos_shot = false;
        }
    }

    // Engine torque
    const float air_density = rules_.conditions.AirDensity();
    if (stats.vtec_rpm > 0.0f) {
        // The change needs oil pressure, so a warm engine, and a foot that means it. It lets go a little lower than it came in
        const bool asked = in.throttle > (st.vtec_on ? 0.45f : 0.60f) && st.engine_temp_c > 60.0f && !st.engine_blown;
        const bool on = asked && st.rpm >= stats.vtec_rpm - (st.vtec_on ? 200.0f : 0.0f);
        st.vtec_timer = on && st.vtec_on ? st.vtec_timer + dt : 0.0f;
        st.vtec_on = on;
    }
    float full_tq = db.SampleEngineTorqueNm(car, st.rpm, st.current_boost_bar, st.nitro_firing, air_density, st.vtec_on ? CamProfile::HOT : CamProfile::MILD);
    st.knock = 0.0f;
    if (st.luck != 0 && !st.engine_blown && in.throttle > 0.55f && st.rpm > stats.redline_rpm * 0.35f) {
        // The sensor pulls the spark back when it hears it, and that costs power
        st.knock = std::max(0.0f, db.KnockExcess(car, st.current_boost_bar, st.nitro_firing, rules_.conditions.air_c, st.engine_temp_c));
        full_tq *= 1.0f - std::min(0.16f, 0.013f * st.knock);
        if (st.knock > 0.5f) st.knock_seconds += dt;
    }
    float engine_friction_nm = 12.0f + edef->displacement_l * (6.0f + (st.rpm / stats.redline_rpm) * 14.0f);
    float net_engine_tq = st.engine_blown ? -85.0f : (full_tq * eff_throttle - engine_friction_nm * (1.0f - eff_throttle * 0.65f));

    // ---- Driveline: engine and driven wheels are two flywheels joined by a clutch that can slip ----------------------
    const bool burnout_lock = in_burnout_phase && in.brake > 0.35f && in.throttle > 0.20f && !st.engine_blown;
    const float total_ratio = (st.gear >= 1) ? setup.ratio[static_cast<size_t>(std::min(st.gear, num_gears) - 1)] : 0.0f;

    const bool pedal_in = in.clutch > 0.5f;
    const bool shifting_open = st.shift_timer > 0.0f && stats.shift_power_cut > 0.9f;
    if (st.gear == 0 || hold_at_line || pedal_in || shifting_open || (st.missed_shift_timer > 0.0f && st.shift_timer <= 0.0f)) {
        st.clutch_bite = std::max(0.0f, st.clutch_bite - dt / 0.035f);
        if (st.gear == 0 || hold_at_line) st.clutch_bite = 0.0f;
    } else {
        st.clutch_bite = std::min(1.0f, st.clutch_bite + dt / (stats.transbrake ? 0.02f : (st.speed_mps < 6.0f ? 0.16f : 0.055f)));
    }

    const int kSub = 4;  // 480 Hz inside the fixed step: tyres and clutch are stiff
    const float h = dt / static_cast<float>(kSub);
    const float g0 = 9.81f;
    const float weight_n = setup.mass * g0;
    const float grip = ComputeGripFactor(car, stats, st.tire_temp_c) * (st.tire_blown ? 0.42f : 1.0f);
    const float under_psi = std::clamp((setup.tire_psi_ref - car.tuning.tire_pressure_psi) / 16.0f, 0.0f, 1.0f);
    const float in_water = burnout_lock ? 0.34f : 1.0f;  // standing water under the tyres in the burnout box
    const bool wet = rules_.conditions.weather == Weather::RAIN;
    const float surface = in_water * (wet ? 1.03f : ((st.position_m < 60.0f) ? 1.13f : 1.06f));  // sprayed and rubbered launch pad, washed off by the rain
    const float idle_w = stats.idle_rpm * 0.104719755f;

    // Revs the clutch is slipped at while pulling away: a high launch keeps the engine in its power band
    const float launch_w = std::max(idle_w * 1.5f, std::min(lc_rpm, stats.redline_rpm) * 0.104719755f * std::clamp((in.throttle - 0.45f) / 0.40f, 0.0f, 1.0f));
    const float slip_lo = std::max(idle_w * 1.05f, launch_w * 0.60f);
    const float slip_hi = std::max(idle_w * 1.7f, launch_w * 0.92f);
    // Converter: the torque it takes grows with the square of the revs, and equals the engine's at the stall speed
    const float stall_w = stats.stall_rpm * 0.104719755f;
    const float pump_k = stats.peak_torque_nm / (stall_w * stall_w);

    // How well the throttle is trimmed when the tyres let go: electronics, the help for the player or the hands of a rival
    float trim = stats.traction_control;
    if (st.luck == 0) trim = std::max(trim, rules_.rival_trim >= 0.0f ? rules_.rival_trim : (ai_skill_ - 0.50f) * 1.15f);
    else if (rules_.traction_help) trim = std::max(trim, 0.45f);
    const float trim_from = 1.40f - 0.35f * trim;
    const float trim_width = std::max(0.35f, 3.2f - 3.4f * trim);
    const float trim_hold = 0.62f + 0.22f * trim;
    const float trim_share = std::min(1.0f, trim * 2.5f);
    const float diff_grip = 1.0f + stats.diff_gain;
    // With the nose too high part of the push goes into lifting it
    const float wheelie_loss = 1.0f - 0.55f * std::clamp((st.chassis_pitch_deg - 6.5f) / 5.0f, 0.0f, 1.0f);

    float we = st.rpm * 0.104719755f;
    float ww = st.driven_wheel_omega;
    float v = st.speed_mps;
    float heat_w = 0.0f;
    st.clutch_slipping = false;
    // A glazed or overheated disc holds less; with nothing left it only drags
    float clutch_hold = 1.0f;
    if (st.luck != 0) {
        const float worn = st.clutch_health < 0.5f ? 0.28f + 1.44f * st.clutch_health : 1.0f;
        const float fade = 1.0f - 0.40f * std::clamp((st.clutch_temp_c - 260.0f) / 260.0f, 0.0f, 1.0f);
        clutch_hold = st.clutch_health > 0.01f ? worn * fade : 0.07f;
    }
    float clutch_w = 0.0f;

    for (int i = 0; i < kSub; ++i) {
        // Load on the driven axle, following the body as it squats
        st.accel_rate += (setup.body_rate * setup.body_rate * (st.accel_mps2 - st.accel_filtered) - 2.0f * setup.body_damping * setup.body_rate * st.accel_rate) * h;
        st.accel_filtered += st.accel_rate * h;
        const float shift_n = setup.mass * std::clamp(st.accel_filtered, -13.0f, 40.0f) * setup.cg_over_wb * setup.transfer_gain;
        const float front_n = std::max(0.0f, weight_n * setup.front_share - shift_n);
        st.front_lift = std::max(0.0f, (shift_n - weight_n * setup.front_share) / weight_n);
        float driven_n = weight_n * 0.965f;
        if (setup.drive == VehicleSetup::Drive::FWD) driven_n = front_n;
        else if (setup.drive == VehicleSetup::Drive::RWD) driven_n = weight_n - front_n;

        // Wide tyres cope better with load
        const float load_eff = std::clamp(1.0f - 0.14f * (driven_n / setup.tire_ref_load - 1.0f), 0.78f, 1.10f);
        const float peak_n = std::max(50.0f, driven_n * grip * surface * load_eff * diff_grip * wheelie_loss);

        // Tyre force: climbs to a peak at a small slip, then fades to sliding friction
        const float v_ref = std::max(v, 2.4f);
        const float slip = (ww * wheel_r - v) / v_ref;
        const float x = std::abs(slip) / stats.tire_slip_peak;
        float f = 0.0f;
        float df = 0.0f;
        if (x < 1.0f) {
            f = x * (2.0f - x);
            df = (2.0f - 2.0f * x) / stats.tire_slip_peak;
        } else {
            f = stats.tire_slide_ratio + (1.0f - stats.tire_slide_ratio) * std::exp(-(x - 1.0f) * 0.28f);
        }
        const float dir = (slip < 0.0f) ? -1.0f : 1.0f;
        const float tire_f = dir * peak_n * f;
        const float dtire = peak_n * df * wheel_r / v_ref;

        // Free motion of both masses (tyre stiffness treated implicitly, so it never rings)
        float te = net_engine_tq;

        // Past the grip peak the driver (and the ECU, if there is one) feeds in only what the tyres can carry
        const float past_peak = std::clamp((slip / stats.tire_slip_peak - trim_from) / trim_width, 0.0f, 1.0f);
        if (past_peak > 0.0f && !in_burnout_phase && total_ratio > 0.01f && te > 0.0f) {
            const float hold = peak_n * wheel_r / (total_ratio * stats.driveline_efficiency) * trim_hold;
            te -= std::max(0.0f, te - hold) * past_peak * trim_share;
        }
        if (!st.engine_blown && we < idle_w) te += (idle_w - we) * 2.2f + 14.0f;
        const float iw = setup.wheel_inertia + h * wheel_r * dtire;
        const float we_free = we + h * te / stats.engine_inertia;
        float ww_free = ww - h * tire_f * wheel_r / iw;

        float we_new = we_free;
        float ww_new = ww_free;
        const float turbine_w = total_ratio * ww;
        const float speed_ratio = turbine_w / std::max(20.0f, we);
        // From second gear on the converter locks once both sides turn together
        const bool fluid = stats.torque_converter && !(st.gear >= 2 && speed_ratio > 0.93f);
        if (fluid && total_ratio > 0.01f && st.clutch_bite > 0.0f) {
            const float carried = std::clamp((1.0f - speed_ratio) / 0.13f, -0.35f, 1.0f);
            const float pump = pump_k * we * we * carried * st.clutch_bite;
            const float multiplied = 1.0f + 0.95f * std::clamp(1.0f - speed_ratio / 0.88f, 0.0f, 1.0f);
            we_new = we_free - h * pump / stats.engine_inertia;
            ww_new = ww_free + h * pump * multiplied * total_ratio * stats.driveline_efficiency / iw;
        } else if (total_ratio > 0.01f && st.clutch_bite > 0.0f) {
            // Anti-stall: the clutch only bites as hard as the revs allow when pulling away
            const float road_w = turbine_w;
            const float stall = (road_w > slip_hi) ? 1.0f : std::clamp((we - slip_lo) / (slip_hi - slip_lo), 0.0f, 1.0f);
            const float bite = st.clutch_bite * std::max(stall * stall, std::clamp((road_w / slip_lo - 0.92f) * 6.0f, 0.0f, 1.0f));
            const float impulse_max = stats.clutch_capacity_nm * clutch_hold * bite * h;
            const float eff = stats.driveline_efficiency;
            const float need = (we_free - total_ratio * ww_free) / (1.0f / stats.engine_inertia + total_ratio * total_ratio * eff / iw);
            const float impulse = std::clamp(need, -impulse_max, impulse_max);
            if (std::abs(need) > impulse_max * 1.02f && st.clutch_bite > 0.98f && stall > 0.98f && v > 6.0f) st.clutch_slipping = true;
            clutch_w += std::abs(impulse / h * (we - total_ratio * ww));
            we_new = we_free - impulse / stats.engine_inertia;
            ww_new = ww_free + impulse * total_ratio * eff / iw;
        }
        ww_new = std::max(0.0f, ww_new);

        const float applied = std::clamp(tire_f + dtire * (ww_new - ww), -peak_n, peak_n);
        const float slip_v = ww_new * wheel_r - v;
        heat_w += std::abs(applied * slip_v);

        const float aero = 0.5f * 1.20f * air_density * setup.cda * v * v;
        const float psi_roll = 1.0f + 0.55f * under_psi + (st.tire_blown ? 9.0f : 0.0f);
        const float roll = (v > 0.05f) ? weight_n * (0.012f + v * 0.00006f) * psi_roll : 0.0f;
        const float brake = std::min(in.brake * stats.brake_force_n, weight_n * grip * 0.92f);

        if (burnout_lock || hold_at_line) {
            // Line-lock or handbrake holds the free axle while the driven one spins
            v = std::max(0.0f, v - 8.0f * h);
        } else {
            const float net = applied - aero - roll - brake;
            const float a = net / setup.mass;
            if (v <= 0.02f && a < 0.0f) v = 0.0f;
            else v = std::max(0.0f, v + a * h);
        }
        st.accel_mps2 = (burnout_lock || hold_at_line) ? 0.0f : ((v <= 0.0f && applied <= brake) ? 0.0f : (applied - aero - roll - brake) / setup.mass);
        we = std::max(0.0f, we_new);
        ww = ww_new;
        st.tire_slip = (ww * wheel_r - v) / std::max(v, 2.4f);
        st.grip_use = std::abs(applied) / peak_n;
    }
    clutch_w /= static_cast<float>(kSub);
    if (st.luck != 0 && !stats.torque_converter) {
        // Small discs heat quickly. Slipping always costs some material, and a lot of it once the disc is hot
        st.clutch_temp_c += clutch_w / (stats.clutch_capacity_nm * 3.2f) * dt;
        st.clutch_temp_c += (60.0f - st.clutch_temp_c) * 0.05f * dt;
        const float hot = std::clamp((st.clutch_temp_c - 95.0f) / 130.0f, 0.0f, 1.4f);
        float wear = clutch_w / (stats.clutch_capacity_nm * 24000.0f);
        if (clutch_w > 1500.0f) wear += 0.055f * hot * std::sqrt(hot);
        st.clutch_health = std::max(0.0f, st.clutch_health - wear * dt);
    }
    if (in.brake > 0.3f && !burnout_lock) ww = std::min(ww, v / wheel_r);

    st.speed_mps = v;
    st.driven_wheel_omega = ww;
    st.wheel_rotation_rad += ww * dt;
    const float turned = we * 9.5492966f;
    st.rpm = std::clamp(turned, st.engine_blown ? 0.0f : stats.idle_rpm * 0.70f, stats.max_rpm + 250.0f);
    // The limiter cuts the fuel, but nothing stops the wheels from dragging the engine past it after a downshift
    float over_rev = 0.0f;
    if (st.luck != 0 && !st.engine_blown && st.clutch_bite > 0.3f && v / wheel_r * total_ratio * 9.5492966f > stats.max_rpm * 1.045f && turned > stats.max_rpm * 1.045f) {
        st.rpm = std::min(turned, stats.max_rpm * 1.35f);
        over_rev = st.rpm / stats.max_rpm - 1.0f;
        st.over_revved = true;
    }

    if (st.rpm >= stats.max_rpm && !st.engine_blown) {
        st.rev_limiter_timer = 0.050f;
        if (st.backfire_intensity < 0.35f) {
            st.backfire_intensity = 1.0f;
            st.just_backfired = true;
        }
    }

    const float slide_v = ww * wheel_r - v;
    st.tread_slide_mps = std::abs(slide_v);
    st.wheel_slip_ratio = std::clamp((slide_v - std::max(0.9f, stats.tire_slip_peak * 1.35f * v)) / 9.0f, 0.0f, 2.5f);

    // Tread heats with the energy lost to sliding and cools into the air
    const float tread_heat_cap = 2900.0f * (stats.tire_width_mm / 225.0f) * (setup.drive == VehicleSetup::Drive::AWD ? 1.55f : 1.0f);
    st.tire_temp_c += (heat_w / static_cast<float>(kSub)) * (burnout_lock ? 0.95f : 0.38f) / tread_heat_cap * dt;
    // A soft tyre bends its sidewalls at every turn, and that heat grows with speed
    const float flex = burnout_lock ? 0.0f : v * 0.15f * std::pow(under_psi, 1.35f);
    st.tire_core_c += (flex + (st.tire_temp_c - st.tire_core_c) * 0.055f - (st.tire_core_c - 32.0f) * 0.012f) * dt;
    st.tire_temp_c += std::max(0.0f, st.tire_core_c - st.tire_temp_c) * 0.8f * dt;
    st.tire_temp_c += (rules_.conditions.track_c + 4.0f - st.tire_temp_c) * (0.012f + 0.0007f * v) * (wet ? 3.0f : 1.0f) * dt;
    st.tire_temp_c = std::min(st.tire_temp_c, 210.0f);

    // The hotter the rubber, the likelier it is to come apart, more so when it is soft or fast
    st.tire_risk = 0.0f;
    if (!st.tire_blown) {
        const float over = st.tire_core_c - (stats.optimal_tire_temp_c + 34.0f);
        if (over > 0.0f) st.tire_risk = std::min(4.0f, 0.02f * (std::exp(over / 13.0f) - 0.8f) * (1.0f + 1.5f * under_psi) * (0.6f + v / 60.0f));
        if (FailsNow(st, st.tire_risk, dt)) {
            st.tire_blown = true;
            st.just_blew_tire = true;
            if (st.luck != 0) st.tire_health = 0.0f;
        }
    }

    if (st.luck != 0) {
        // Soft compounds leave more of themselves on the asphalt
        const float soft = 0.7f + 1.1f * std::max(0.0f, stats.base_tire_grip - 0.90f);
        st.tire_health = std::max(0.0f, st.tire_health - heat_w / static_cast<float>(kSub) * soft / 6.0e7f * (st.tire_temp_c > stats.optimal_tire_temp_c + 30.0f ? 2.2f : 1.0f) * dt);
        if (st.wheel_slip_ratio > 0.12f && !in_burnout_phase && !hold_at_line) st.spin_seconds += dt;
    }

    if (burnout_lock) st.position_m += 0.28f * dt;
    else if (!hold_at_line) st.position_m += st.speed_mps * dt;

    // Chassis pitch / weight transfer & wheelie spring-damper physics!
    float stiffness = std::clamp(car.tuning.suspension_stiffness, 0.10f, 1.0f);
    float accel_g = st.accel_mps2 / 9.81f;
    float pitch_target = accel_g * (2.6f - stiffness * 1.45f);
    // High-grip RWD cars with high launch G pull dramatic wheelies!
    if (st.front_lift > 0.0f) {
        pitch_target += st.front_lift * (95.0f - stiffness * 45.0f);
    }
    pitch_target = std::clamp(pitch_target, -2.5f, setup.wheelie_limit_deg > 0.0f ? setup.wheelie_limit_deg : 13.0f);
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
            heat_gen += (rpm_ratio - 0.85f) * 16.0f * in.throttle;
        }
        if (st.rev_limiter_timer > 0.0f || st.rpm > stats.redline_rpm) {
            heat_gen += 7.5f;
        }
        if (st.current_boost_bar > 0.8f) {
            float fi_heat = (fi != nullptr) ? fi->heat_factor : 1.1f;
            heat_gen += (st.current_boost_bar - 0.8f) * 4.8f * fi_heat * stats.boost_heat_mult * in.throttle;
        }
        if (st.nitro_firing && nos != nullptr) {
            heat_gen += nos->heat_per_sec;
        }
        heat_gen *= 1.0f + (car.tuning.lambda - 0.84f) * 2.4f + 0.012f * st.knock;
        if (const FuelDef* burnt = db.FindFuel(car.tuning.fuel_id)) heat_gen *= burnt->heat;

        // Hot internals, cams and mapping change the heat; so does the cooler fuel
        const MechPartDef* internals = db.FindMechPart(car.internals_id);
        const MechPartDef* fuel = db.FindMechPart(car.fuel_cooler_id);
        const float int_heat_mult = (internals ? internals->heat_mult : 1.0f) * (fuel ? fuel->heat_mult : 1.0f);
        heat_gen = (heat_gen * int_heat_mult) / std::max(0.8f, edef->thermal_capacity);

        // Radiators only help with air going through them
        float airflow_cool = (1.6f + st.speed_mps * 0.065f * stats.airflow_mult) * std::max(0.0f, (st.engine_temp_c - 88.0f) / 22.0f);
        st.engine_temp_c = std::clamp(st.engine_temp_c + (heat_gen - airflow_cool) * dt, 75.0f, 165.0f);

        if (st.engine_temp_c >= stats.max_safe_temp_c) {
            float over = st.engine_temp_c - stats.max_safe_temp_c;
            st.overload_timer += (1.0f + over * 0.35f) * dt;
        } else {
            st.overload_timer = std::max(0.0f, st.overload_timer - dt * 0.8f);
        }
        // It can let go before the limit too, and the odds climb with every degree
        const float margin = stats.max_safe_temp_c - st.engine_temp_c;
        st.engine_risk = margin < 14.0f ? std::min(3.0f, 0.30f * std::exp(-margin / 4.0f) * (0.35f + 0.65f * in.throttle)) : 0.0f;
        // Bouncing off the limiter breaks valves and rods however cold the engine is; forged internals only buy time
        const int forged = internals ? internals->stage : 0;
        const float endure = 1.5f * (1.0f + 0.35f * static_cast<float>(forged) + 0.10f * static_cast<float>(forged * forged)) * (0.45f + 0.55f * st.engine_health);
        if (st.rpm > stats.max_rpm * 0.985f) st.rev_stress += dt * (in_burnout_phase ? 0.30f : 1.0f);
        else st.rev_stress = std::max(0.0f, st.rev_stress - dt * 0.22f);
        st.rev_warning = st.rev_stress / endure;
        if (st.rev_stress > endure) st.engine_risk = std::min(5.0f, st.engine_risk + 0.22f * std::exp((st.rev_stress - endure) * 1.3f));
        // Detonation hammers the pistons: forged ones take a lot more of it
        const float toughness = 1.0f + 0.7f * static_cast<float>(forged) + 0.35f * static_cast<float>(forged * forged);
        if (st.knock > 1.5f) st.engine_risk = std::min(5.0f, st.engine_risk + 0.012f * std::pow(st.knock - 1.5f, 1.6f) / toughness);
        if (over_rev > 0.0f) st.engine_risk = std::min(60.0f, st.engine_risk + 700.0f * over_rev * over_rev / (1.0f + 0.25f * static_cast<float>(forged)));
        if (st.luck != 0) {
            st.engine_risk *= 1.0f + 2.0f * (1.0f - st.engine_health);
            const float effort = std::max(0.0f, st.rpm / stats.redline_rpm - 0.45f) * in.throttle;
            float wear = 0.00050f * effort + 0.00020f * std::max(0.0f, st.current_boost_bar - edef->stock_boost_bar) * in.throttle + 0.0016f * st.knock / toughness + 0.35f * over_rev;
            if (st.nitro_firing) wear += 0.0007f;
            if (st.rpm > stats.max_rpm * 0.985f) {
                wear += 0.0040f;
                st.limiter_seconds += dt;
            }
            wear += 0.0009f * std::max(0.0f, st.engine_temp_c - (stats.max_safe_temp_c - 12.0f));
            st.engine_health = std::max(0.0f, st.engine_health - wear * dt);
            if (stats.has_turbo) st.turbo_health = std::max(0.0f, st.turbo_health - 0.0007f * std::pow(std::clamp(st.current_boost_bar / std::max(0.3f, stats.max_boost_bar), 0.0f, 1.2f), 4.0f) * dt);
        }
        if (st.overload_timer >= 1.35f || FailsNow(st, st.engine_risk, dt)) {
            st.engine_blown = true;
            st.just_blew_engine = true;
            if (st.luck != 0) st.engine_health = std::min(st.engine_health, 0.05f);
            st.nitro_firing = false;
            st.current_boost_bar = 0.0f;
        }
    } else {
        st.rpm = std::max(0.0f, st.rpm - 3200.0f * dt);
    }
}

void DragRaceSession::StepFixed(const GameDatabase& db, const VehicleControlInput& player_input) {
    const float dt = kFixedDt;
    VehicleControlInput ai_input = ComputeOpponentAI(dt);
    if (rules_.rival_only && phase_ == RacePhase::STAGING) player_state_.staged = true;

    if (phase_ == RacePhase::BURNOUT) {
        burnout_timer_sec_ -= dt;
        if (!rules_.rival_only) StepVehicle(db, player_car_, player_stats_, player_setup_, player_input, true, false, player_state_);
        if (has_opponent_) {
            StepVehicle(db, opponent_car_, opponent_stats_, opponent_setup_, ai_input, true, false, opponent_state_);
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
            if (!rules_.rival_only) StepVehicle(db, player_car_, player_stats_, player_setup_, p_stage, false, false, player_state_);
            if (player_state_.position_m >= 0.0f) {
                player_state_.position_m = 0.0f;
                player_state_.speed_mps = 0.0f;
                player_state_.staged = true;
            }
        } else {
            if (!rules_.rival_only) StepVehicle(db, player_car_, player_stats_, player_setup_, player_input, false, true, player_state_);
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
                StepVehicle(db, opponent_car_, opponent_stats_, opponent_setup_, ai_input, false, true, opponent_state_);
            }
        }

        if (player_state_.staged && (!has_opponent_ || opponent_state_.staged)) {
            phase_ = RacePhase::TREE_COUNTDOWN;
            tree_timer_sec_ = 0.0f;
            tree_step_ = 1;
        }
        return;
    }

    // A car that is not held and passes the beam before its own green has jumped the start
    auto jumped = [](VehicleSimState& st, float time_to_green) {
        if (st.telemetry.reaction_recorded || time_to_green <= 0.0f || st.position_m <= 0.12f) return false;
        st.telemetry.false_start_red_light = true;
        st.telemetry.reaction_recorded = true;
        st.telemetry.reaction_time_sec = -time_to_green;
        return true;
    };
    // Lights of the player's lane: in a handicap race each one has its own countdown
    auto show_lights = [this](float lane_time) {
        if (player_state_.telemetry.false_start_red_light) tree_step_ = 6;
        else if (lane_time < 0.60f) tree_step_ = 1;
        else if (lane_time < 1.10f) tree_step_ = 2;
        else if (lane_time < 1.60f) tree_step_ = 3;
        else if (lane_time < kGreenSec) tree_step_ = 4;
        else tree_step_ = 5;
    };
    const bool player_holding = !player_state_.telemetry.reaction_recorded && (player_input.brake > 0.25f || player_input.clutch > 0.50f || player_input.throttle < 0.10f);

    if (phase_ == RacePhase::TREE_COUNTDOWN) {
        tree_timer_sec_ += dt;
        if (!rules_.rival_only) StepVehicle(db, player_car_, player_stats_, player_setup_, player_input, false, player_holding, player_state_);
        jumped(player_state_, kGreenSec + player_delay_ - tree_timer_sec_);
        if (has_opponent_) {
            StepVehicle(db, opponent_car_, opponent_stats_, opponent_setup_, ai_input, false, ai_input.clutch > 0.5f, opponent_state_);
            jumped(opponent_state_, kGreenSec + opponent_delay_ - tree_timer_sec_);
        }
        show_lights(tree_timer_sec_ - player_delay_);
        if (tree_timer_sec_ >= kGreenSec) {
            phase_ = RacePhase::RACING;
            race_clock_sec_ = 0.0f;
        }
        return;
    }

    if (phase_ == RacePhase::RACING) {
        race_clock_sec_ += dt;
        const float player_wait = player_delay_ - race_clock_sec_;
        const float opponent_wait = opponent_delay_ - race_clock_sec_;

        if (!rules_.rival_only) StepVehicle(db, player_car_, player_stats_, player_setup_, player_input, false, player_holding && player_wait > 0.0f, player_state_);
        jumped(player_state_, player_wait);
        show_lights(kGreenSec - player_wait);
        if (has_opponent_) {
            StepVehicle(db, opponent_car_, opponent_stats_, opponent_setup_, ai_input, false, opponent_wait > 0.0f && ai_input.clutch > 0.5f, opponent_state_);
            jumped(opponent_state_, opponent_wait);
        }

        auto update_telemetry = [&](VehicleSimState& st, float delay) {
            const float lane_clock = race_clock_sec_ - delay;  // since the green of this lane
            float kmh = st.speed_mps * 3.6f;
            float g = st.accel_mps2 / 9.81f;
            st.telemetry.peak_speed_kmh = std::max(st.telemetry.peak_speed_kmh, kmh);
            st.telemetry.peak_accel_g = std::max(st.telemetry.peak_accel_g, g);

            if (!st.telemetry.reaction_recorded && st.position_m > 0.12f) {
                st.telemetry.reaction_recorded = true;
                st.telemetry.reaction_time_sec = lane_clock;
            }
            // Elapsed Time (ET) on a real drag strip starts once the car leaves the staging beam!
            const float et = std::max(0.01f, st.telemetry.reaction_recorded ? lane_clock - st.telemetry.reaction_time_sec : lane_clock);

            if (st.telemetry.time_60ft_sec <= 0.0f && st.position_m >= 18.288f) {
                st.telemetry.time_60ft_sec = et;
            }
            if (st.telemetry.time_eighth_sec <= 0.0f && st.position_m >= 201.168f) {
                st.telemetry.time_eighth_sec = et;
                st.telemetry.speed_eighth_kmh = kmh;
            }
            if (st.telemetry.time_quarter_sec <= 0.0f && st.position_m >= kQuarterMileM) {
                st.telemetry.time_quarter_sec = et;
                st.telemetry.speed_quarter_kmh = kmh;
            }
            if (st.telemetry.time_half_sec <= 0.0f && st.position_m >= kHalfMileM) {
                st.telemetry.time_half_sec = et;
                st.telemetry.speed_half_kmh = kmh;
            }
            if (st.telemetry.time_mile_sec <= 0.0f && st.position_m >= kMileM) {
                st.telemetry.time_mile_sec = et;
                st.telemetry.speed_mile_kmh = kmh;
            }
            if (!st.finished && st.position_m >= target_distance_m_) {
                st.finished = true;
                st.telemetry.finish_time_sec = lane_clock;  // Total heads-up time (RT + ET)
                st.telemetry.finish_speed_kmh = kmh;
            }
        };

        update_telemetry(player_state_, player_delay_);
        if (has_opponent_) update_telemetry(opponent_state_, opponent_delay_);

        // End race when player finishes, or blows engine and stops, or times out
        bool player_dead = player_state_.engine_blown && player_state_.speed_mps < 0.8f;
        bool both_done = has_opponent_
                             ? ((player_state_.finished || player_dead) && (opponent_state_.finished || race_clock_sec_ > 100.0f))
                             : (player_state_.finished || player_dead);

        if (both_done) {
            post_finish_timer_ += dt;
            if (post_finish_timer_ >= 0.65f) {
                phase_ = RacePhase::FINISHED;
                player_won_ = DecideWinner();
            }
        }
    }
}

bool DragRaceSession::DecideWinner() const {
    const TelemetryData& me = player_state_.telemetry;
    if (!player_state_.finished || me.false_start_red_light) return false;
    if (!has_opponent_ || !opponent_state_.finished || opponent_state_.telemetry.false_start_red_light) return true;
    const bool out = PlayerBrokeOut();
    const bool rival_out = OpponentBrokeOut();
    if (out != rival_out) return rival_out;
    if (out) return rules_.player_dial_sec - FinishEt(player_state_) <= rules_.opponent_dial_sec - FinishEt(opponent_state_);  // both too quick: the one that missed by less
    return me.finish_time_sec + player_delay_ <= opponent_state_.telemetry.finish_time_sec + opponent_delay_;
}

}  // namespace drag
