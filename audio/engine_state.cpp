#include "engine_state.h"

#include <algorithm>

namespace drag {

EngineSoundState MakeEngineSound(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, float rpm, float throttle, float boost_bar) {
    EngineSoundState s;
    s.active = true;
    s.rpm = rpm;
    s.idle_rpm = stats.idle_rpm;
    s.redline_rpm = stats.redline_rpm;
    s.throttle = throttle;
    s.boost_bar = boost_bar;
    s.turbo = stats.has_turbo;
    s.bov_style = car.tuning.bov_style;
    s.supercharger = stats.has_supercharger;
    s.crackle = stats.crackle;
    s.gear_whine = stats.gear_whine;
    s.two_cams = stats.vtec_rpm > 0.0f;
    s.hot_cam = s.two_cams && throttle > 0.60f && rpm >= stats.vtec_rpm;
    if (const EngineDef* e = db.FindEngine(car.engine_id)) s.profile = e->sound;
    s.diesel = stats.diesel;
    if (const MechPartDef* p = db.FindMechPart(car.exhaust_id)) s.exhaust_open = p->exhaust_bass;
    if (const MechPartDef* p = db.FindMechPart(car.intake_id)) s.intake_open = static_cast<float>(p->stage) / 3.0f;
    if (const MechPartDef* p = db.FindMechPart(car.camshaft_id)) s.cam_lope = static_cast<float>(p->stage) / 3.0f;
    if (const ForcedInductionDef* f = db.FindForcedInduction(car.fi_id)) s.whistle_gain = f->whistle_gain;
    // No throttle plate and all the gas through the turbine: the turbo of a Diesel is always heard
    if (s.diesel) s.whistle_gain = std::max(0.62f, s.whistle_gain * 1.6f);
    return s;
}

void FollowRace(EngineSoundState& s, const OwnedCar& car, const VehicleSimState& st) {
    s.hot_cam = st.vtec_on;
    s.cut = st.cut_hold > 0.0f ? st.cut_depth : 0.0f;
    s.antilag = st.antilag_on;
    s.scripted_pops = true;
    s.pop_id = st.pop_id;
    s.pop_seed = st.pop_seed;
    s.pop_cause = st.pop_cause;
    s.pop_revs = st.pop_revs;
    const std::vector<float>& gears = car.tuning.gear_ratios;
    // Between two gears no pair is carrying anything
    if (st.gear >= 1 && !gears.empty() && st.shift_timer <= 0.0f) s.gear_ratio = gears[std::min(static_cast<size_t>(st.gear), gears.size()) - 1];
    s.final_drive = car.tuning.final_drive;
    s.wheel_hz = st.driven_wheel_omega * 0.15915494f;
}

}  // namespace drag
