#include "engine_state.h"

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
    s.supercharger = stats.has_supercharger;
    s.crackle = stats.crackle;
    s.two_cams = stats.vtec_rpm > 0.0f;
    s.hot_cam = s.two_cams && throttle > 0.60f && rpm >= stats.vtec_rpm;
    if (const EngineDef* e = db.FindEngine(car.engine_id)) s.profile = e->sound;
    if (const MechPartDef* p = db.FindMechPart(car.exhaust_id)) s.exhaust_open = p->exhaust_bass;
    if (const MechPartDef* p = db.FindMechPart(car.intake_id)) s.intake_open = static_cast<float>(p->stage) / 3.0f;
    if (const MechPartDef* p = db.FindMechPart(car.camshaft_id)) s.cam_lope = static_cast<float>(p->stage) / 3.0f;
    if (const ForcedInductionDef* f = db.FindForcedInduction(car.fi_id)) s.whistle_gain = f->whistle_gain;
    return s;
}

}  // namespace drag
