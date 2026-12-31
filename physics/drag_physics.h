#pragma once

#include "../core/game_db.h"
#include "../core/exhaust_pops.h"
#include "../core/types.h"
#include "vehicle_setup.h"
#include <array>
#include <cstdint>

namespace drag {

inline constexpr float kQuarterMileM = 402.336f;
inline constexpr float kHalfMileM = 804.672f;
inline constexpr float kMileM = 1609.344f;
inline constexpr float kTwoMileM = 3218.688f;
inline constexpr float kEndlessM = 5.0e6f;   // a strip that ends when the driver has had enough
inline constexpr std::array<float, 7> kSpeedMarksKmh = {50.0f, 100.0f, 200.0f, 300.0f, 400.0f, 500.0f, 600.0f};

enum class RacePhase : int {
    BURNOUT = 0,
    STAGING = 1,
    TREE_COUNTDOWN = 2,
    RACING = 3,
    FINISHED = 4
};

struct TelemetryData {
    float reaction_time_sec = 0.0f;
    bool reaction_recorded = false;
    bool false_start_red_light = false;

    float time_60ft_sec = 0.0f;
    float time_330ft_sec = 0.0f;
    float time_eighth_sec = 0.0f;
    float speed_eighth_kmh = 0.0f;
    float time_quarter_sec = 0.0f;
    float speed_quarter_kmh = 0.0f;
    float time_half_sec = 0.0f;
    float speed_half_kmh = 0.0f;
    float time_mile_sec = 0.0f;
    float speed_mile_kmh = 0.0f;

    float finish_time_sec = 0.0f;
    float finish_speed_kmh = 0.0f;
    float peak_speed_kmh = 0.0f;
    float peak_at_m = 0.0f;            // where that was
    std::array<float, kSpeedMarksKmh.size()> mark_sec{};   // when each of kSpeedMarksKmh was reached, 0 = never
    float peak_accel_g = 0.0f;
};

struct VehicleControlInput {
    float throttle = 0.0f;
    float brake = 0.0f;
    float clutch = 0.0f;
    bool shift_up = false;
    bool shift_down = false;
    bool nitro = false;
};

struct VehicleSimState {
    float position_m = -6.0f;       // Starts in burnout box (-6m), stages at 0.0m
    float speed_mps = 0.0f;
    float accel_mps2 = 0.0f;

    float rpm = 900.0f;
    int gear = 1;                   // 0 = Neutral, 1..N = Forward gears
    float shift_timer = 0.0f;
    float rev_limiter_timer = 0.0f;
    bool vtec_on = false;           // the hot cam is in
    float vtec_timer = 0.0f;        // since it came in, to show it

    float current_boost_bar = 0.0f;
    float tire_temp_c = 30.0f;      // tread: decides the grip
    float tire_core_c = 30.0f;      // carcass: warms up slowly and decides whether the tyre survives
    float engine_temp_c = 88.0f;
    float overload_timer = 0.0f;
    bool engine_blown = false;
    bool just_blew_engine = false;
    float engine_risk = 0.0f;       // chance per second of the engine letting go at this temperature
    float knock = 0.0f;             // octane missing right now, 0 = burning cleanly
    float knock_seconds = 0.0f;     // time spent detonating in this run
    float spin_seconds = 0.0f;      // time spent past the grip of the tyres
    float limiter_seconds = 0.0f;
    float missed_shift_timer = 0.0f;  // the gear did not go in, a mistake only rivals make
    bool over_revved = false;       // a downshift threw the engine past what it can take
    float rev_stress = 0.0f;        // seconds spent on the rev limiter, forgotten slowly
    float rev_warning = 0.0f;       // share of what the engine can take, 1 = it may break any moment
    float tire_risk = 0.0f;         // the same for the driven tyres
    bool tire_blown = false;
    bool just_blew_tire = false;
    uint32_t luck = 0;              // random state for failures; 0 = only fails past the hard limits (rivals)

    float nos_remaining_sec = 0.0f;  // of the bottle in use
    int nos_bottles = 0;             // full ones left
    bool nos_shot = false;           // the solenoid is open: the bottle empties to the end
    bool nos_button = false;
    float nos_capacity_sec = 0.0f;
    bool nitro_firing = false;

    float wheel_slip_ratio = 0.0f;  // 0 = full hook, >0 = wheelspin (drives smoke, sound and shake)
    float tire_slip = 0.0f;         // true slip ratio of the driven tyres
    float grip_use = 0.0f;          // 0..1+ share of the available grip in use
    float clutch_bite = 0.0f;       // 0 = open, 1 = fully clamped
    float clutch_health = 1.0f;     // 1 = new, 0 = burnt. Every run starts with new discs
    float clutch_temp_c = 60.0f;
    float last_throttle = 0.0f;     // what the driver was asking for
    bool pulling = false;           // the foot has been down since the last time it was lifted
    bool clutch_slipping = false;   // engine torque beats a closed clutch
    float accel_filtered = 0.0f;    // load transfer follows the body, not the instant force
    float accel_rate = 0.0f;
    float front_lift = 0.0f;        // share of the weight lifted off the front wheels
    float best_shift_rpm = 7000.0f;
    ShiftLights lights;
    int shift_grade = 0;            // 3 = perfect, 2 = good, 1 = early, -1 = late
    float shift_grade_timer = 0.0f;
    float tread_slide_mps = 0.0f;   // speed of the driven tread over the asphalt
    float wheel_rotation_rad = 0.0f;
    float driven_wheel_omega = 0.0f;
    float chassis_pitch_deg = 0.0f; // Positive = nose up (weight transfer / wheelie)
    float pitch_vel_deg = 0.0f;

    float bov_event_strength = 0.0f;
    float backfire_intensity = 0.0f;
    bool just_backfired = false;
    ExhaustPopRun pops;             // unburnt fuel going off after a lift or a change
    uint32_t pop_dice = 1;
    uint32_t pop_seed = 0;          // of the run being played; a new one each time
    uint32_t pop_id = 0;            // counts the runs, 0 = none yet
    PopCause pop_cause = PopCause::LIFT;
    float pop_revs = 0.0f;
    float cut_hold = 0.0f;          // above zero while the engine bounces on a limiter
    float cut_depth = 0.0f;         // 0..1, how abrupt that limiter is
    int antilag_on = 0;             // level of the anti-lag, while it is burning fuel in the exhaust
    float soot = 0.0f;              // 0..1, black smoke of a Diesel
    float soot_film = 0.0f;         // 0..1, how black the tail of the car has got during this run
    float fuel_steady = 0.0f;       // the throttle a moment ago: the air always arrives after the fuel
    float brake_glow = 0.0f;        // 0..1, discs red with heat
    float chute = 0.0f;             // 0..1, how open the parachute is
    float exhaust_flame = 1.0f;     // how visible a backfire is: small engines without a turbo only pop

    bool kid = false;               // driven for a small child: nothing breaks and every change is perfect
    bool staged = false;
    bool finished = false;
    TelemetryData telemetry;
};

// Everything of a race that shows at one moment
struct RaceFrame {
    VehicleSimState player;
    VehicleSimState opponent;
    RacePhase phase = RacePhase::RACING;
    int tree_step = 0;
    float clock_sec = 0.0f;
};

// Rules of a race besides the distance
struct RaceRules {
    RaceConditions conditions;
    bool traction_help = false;     // eases off the throttle for the player when the tyres let go
    bool prize_race = false;        // there is a prize and no stake: only changes what the screen says
    bool challenge = false;         // the player drives a borrowed car: there is a prize, but nothing to lose
    bool endless = false;           // test strip without an end: nothing breaks, and it is over when the driver says so
    bool coached = false;           // the guided race waits for the player before each step
    bool rival_only = false;        // simulations: the player's lane stays empty
    float rival_trim = -1.0f;       // simulations: how well the driver holds the tyres at their limit, below 0 = by skill
    // Rolling start: both cars cruise side by side and the third horn is the green. 0 = from a standstill
    float roll_mps = 0.0f;
    bool manual_staging = false;    // the player creeps into the beams himself, as deep as he dares
    bool player_chute = false;      // carries a parachute, opened over the line above kChuteMps
    bool opponent_chute = false;
    // What is left of the round before, in a tournament
    float start_engine_c = 0.0f;    // 0 = rested
    float start_tire_c = 0.0f;
    int start_bottles = -1;         // -1 = all of them
    // Two players on the same screen. Each one drives his car, and in the mode for children the pedal is all there is
    bool versus = false;
    bool player_kid = false;
    bool opponent_kid = false;
    bool remote_rival = false;      // one of them is in another device, and only news of his car arrive
    bool steady_rival = false;      // the rival never makes a mistake (tables and simulations)
    // Handicap race: each driver says his time beforehand and the slower one leaves first. 0 = heads-up
    float player_dial_sec = 0.0f;
    float opponent_dial_sec = 0.0f;
    bool Handicap() const { return player_dial_sec > 0.0f && opponent_dial_sec > 0.0f; }
};

class DragRaceSession {
public:
    static constexpr float kFixedDt = 1.0f / 120.0f;
    static constexpr float kChuteMps = 72.0f;
    // Where the beams are, from the starting point: the front wheel leaves the last one 12 cm after it
    static constexpr float kPreStageM = -0.35f;
    static constexpr float kStageM = -0.15f;
    static constexpr float kDeepM = 0.02f;

    void Initialize(const GameDatabase& db,
                    const OwnedCar& player_car,
                    const OwnedCar* opponent_car,
                    float opponent_ai_skill,
                    float target_distance_m,
                    const RaceRules& rules = RaceRules{});

    // Fixed-timestep advance (called inside accumulator loop)
    void StepFixed(const GameDatabase& db, const VehicleControlInput& player_input);

    // The same step with a person in each lane
    void StepVersus(const GameDatabase& db, const VehicleControlInput& first, const VehicleControlInput& second);
    // Online. The tree starts for both at the same instant, that only the connection knows
    void CallTree(float seconds) {
        tree_called_ = true;
        tree_call_sec_ = seconds;
    }
    void HearRival(const VehicleSimState& news, float clock);  // his car as it was when his clock said so
    void RivalIsGone() { rival_gone_ = true; }
    float SinceGreen() const { return phase_ == RacePhase::TREE_COUNTDOWN ? tree_timer_sec_ - GreenSec() : phase_ == RacePhase::RACING ? race_clock_sec_ : -100.0f; }

    // What the driver of the other lane sees: his car first, with his own lights
    RaceFrame MirrorFrame() const;
    int SharedLights() const { return lights_; }   // the tree without anybody's red light
    bool NobodyWon() const { return nobody_won_; }

    RaceFrame Frame() const { return RaceFrame{player_state_, opponent_state_, phase_, tree_step_, race_clock_sec_}; }
    void ShowFrame(const RaceFrame& f);  // for the replay

    // Bangs and pops stay marked until the screen has shown them: several steps can run in one frame
    void ClearEvents() {
        for (VehicleSimState* st : {&player_state_, &opponent_state_}) st->just_backfired = st->just_blew_engine = st->just_blew_tire = false;
    }

    // Quick skip from burnout to staging line
    void ForceStagePlayer();

    RacePhase Phase() const { return phase_; }
    float TargetDistanceM() const { return target_distance_m_; }
    float RaceClockSec() const { return race_clock_sec_; }
    float PlayerEt() const;              // his own clock: from leaving the last beam to the finish line, where it stops
    bool PlayerCrossedFirst() const;     // before the other car, whatever the lights say
    float BurnoutTimerSec() const { return burnout_timer_sec_; }

    // Christmas tree lights: 0=PreStage, 1=Stage, 2=Amber1, 3=Amber2, 4=Amber3, 5=Green, 6=RedLight
    int TreeLightStep() const { return tree_step_; }
    bool DeepStaged() const { return rules_.manual_staging && player_state_.position_m > kDeepM && phase_ <= RacePhase::TREE_COUNTDOWN; }
    // The line comes to the car, on the strip without one
    void EndHere() { if (rules_.endless && phase_ == RacePhase::RACING && !player_state_.finished) target_distance_m_ = std::max(1.0f, player_state_.position_m); }
    bool CoolingDown() const { return post_finish_timer_ > 0.0f && phase_ == RacePhase::RACING; }
    // Straight to the time slip. Not right away: the finger may still be on the button of the last gear
    void EndCoolDown() { if (CoolingDown() && post_finish_timer_ > 0.7f) post_finish_timer_ = 100.0f; }
    // His race is over and only the other car is still out there. Of somebody in another device there is nothing to hurry
    bool WaitingForRival() const;
    // The rest of the other car's run, one step at a time, for whoever does not want to watch it. False at the end, and then comes the time slip
    bool HurryRival(const GameDatabase& db);
    bool PlayerRedLight() const { return player_state_.telemetry.false_start_red_light; }

    // ---- False starts. The race stops a moment after one, and whoever made it may go back to the line a few times ----
    static constexpr int kRetries = 3;
    // Somebody whose false start counts left early, long enough ago to have seen the red light
    bool FalseStartStands() const { return jumped_sec_ >= kFalseStartSec && !rival_gone_ && phase_ != RacePhase::FINISHED; }
    bool JumpedStart(size_t lane) const { return (lane == 0 ? player_state_ : opponent_state_).telemetry.false_start_red_light; }
    int FalseStarts(size_t lane) const { return false_starts_[lane] + (JumpedStart(lane) ? 1 : 0); }   // with the one of now
    bool OutOfRetries(size_t lane) const { return FalseStarts(lane) > kRetries; }
    int Restarts() const { return restarts_; }
    bool Restaging() const { return restage_sec_ > 0.0f; }     // back at the line, a moment before the lights
    void Restage();                                             // both cars as they were when the tree started
    void PlayOn() { jumped_sec_ = kNotJumped; }                 // practice: goes on with the red light
    void Disqualify(bool player, bool opponent);                // the race ends here, and they lost it
    bool HasOpponent() const { return has_opponent_; }
    bool PlayerWon() const { return player_won_; }
    const RaceRules& Rules() const { return rules_; }
    void SetTractionHelp(bool on) { rules_.traction_help = on; }
    float PlayerDelaySec() const { return player_delay_; }    // how much later than the first one each lane gets its green
    float OpponentDelaySec() const { return opponent_delay_; }
    // Quicker than the time that was announced
    bool PlayerBrokeOut() const { return BrokeOut(player_state_, rules_.player_dial_sec); }
    bool OpponentBrokeOut() const { return BrokeOut(opponent_state_, rules_.opponent_dial_sec); }

    const VehicleSimState& Player() const { return player_state_; }
    const VehicleSimState& Opponent() const { return opponent_state_; }
    const ComputedCarStats& PlayerStats() const { return player_stats_; }
    const ComputedCarStats& OpponentStats() const { return opponent_stats_; }

    float ComputeGripFactor(const OwnedCar& car, const ComputedCarStats& stats, float tire_temp_c) const;

private:
    void InitVehicleState(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, VehicleSimState& st);
    void StepVehicle(const GameDatabase& db,
                     const OwnedCar& car,
                     const ComputedCarStats& stats,
                     const VehicleSetup& setup,
                     const VehicleControlInput& in,
                     bool in_burnout_phase,
                     bool hold_at_line,
                     VehicleSimState& st);
    VehicleControlInput ComputeOpponentAI(float dt);
    float FinishEt(const VehicleSimState& st) const { return st.finished ? st.telemetry.finish_time_sec - st.telemetry.reaction_time_sec : 0.0f; }
    bool BrokeOut(const VehicleSimState& st, float dial) const { return rules_.Handicap() && st.finished && FinishEt(st) < dial - 0.0005f; }
    bool DecideWinner() const;
    static bool Jumped(VehicleSimState& st, float time_to_green);
    void LightTree(float already_sec);
    void WatchStart(float dt);
    int LightsAt(float lane_time) const;
    void CoolDown(VehicleSimState& st, bool chute, VehicleControlInput& in) const;
    void TimeLane(VehicleSimState& st, float lane_clock) const;

    struct Lane {
        const OwnedCar* car;
        const ComputedCarStats* stats;
        const VehicleSetup* setup;
        VehicleSimState* st;
        bool chute;
        VehicleControlInput foot;
    };
    // The hands of the car of a child. `go`: the car has been let go
    VehicleControlInput KidHands(const Lane& lane, bool go) const;
    // Seconds from letting this car go to leaving the last beam
    float LaunchDelay(const GameDatabase& db, const Lane& lane);
    void CoastRival(float dt);      // between two pieces of news
    float RivalDice();              // 0..1
    float GreenSec() const;
    void Cruise(const GameDatabase& db, const VehicleControlInput& in, const OwnedCar& car, const ComputedCarStats& stats, const VehicleSetup& setup, VehicleSimState& st);

    OwnedCar player_car_;
    OwnedCar opponent_car_;
    ComputedCarStats player_stats_;
    ComputedCarStats opponent_stats_;
    VehicleSetup player_setup_;
    VehicleSetup opponent_setup_;
    bool has_opponent_ = false;
    float ai_skill_ = 0.80f;
    float ai_target_rt_ = 0.11f;
    float ai_shift_miss_ = 0.0f;    // how far from the best point the rival changes gear this time
    bool ai_jumps_ = false;         // leaves before the green
    uint32_t rival_dice_ = 1;
    int ai_last_gear_ = 1;
    RaceRules rules_;
    float player_delay_ = 0.0f;
    float opponent_delay_ = 0.0f;

    float target_distance_m_ = kQuarterMileM;
    RacePhase phase_ = RacePhase::BURNOUT;
    float burnout_timer_sec_ = 10.0f;
    float tree_timer_sec_ = 0.0f;
    int tree_step_ = 0;
    float race_clock_sec_ = 0.0f;
    int lights_ = 0;
    bool player_won_ = false;
    bool nobody_won_ = false;
    std::array<bool, 2> kid_go_{};
    bool tree_called_ = false;
    float tree_call_sec_ = 0.0f;
    float rival_off_m_ = 0.0f;      // how far the car on the screen still is from where it should be
    bool rival_gone_ = false;
    float post_finish_timer_ = 0.0f;
    float staged_sec_ = 0.0f;       // both cars in the beams and standing still

    static constexpr float kFalseStartSec = 1.0f;
    static constexpr float kNotJumped = -1.0e6f;
    static constexpr float kRestageSec = 2.0f;
    float jumped_sec_ = 0.0f;       // since the false start
    float restage_sec_ = 0.0f;
    int restarts_ = 0;
    std::array<int, 2> false_starts_{};   // before the last restart
    std::array<VehicleSimState, 2> at_line_;

    VehicleSimState player_state_;
    VehicleSimState opponent_state_;
};

}  // namespace drag
