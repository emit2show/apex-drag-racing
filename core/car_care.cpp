// What surrounds the engine numbers: the day of the race, the fuel that is missing for a map and the price of repairs
#include "game_db.h"

#include <algorithm>
#include <cmath>

namespace drag {

float RaceConditions::AirDensity() const {
    const float pressure = std::exp(-altitude_m / 8430.0f);
    return pressure * 293.15f / (air_c + 273.15f);
}

float RaceConditions::SurfaceGrip() const {
    // Rubber stays hard on a cold strip and turns greasy on one that burns
    const float cold = std::max(0.0f, 26.0f - track_c) * 0.0038f;
    const float hot = std::max(0.0f, track_c - 42.0f) * 0.0045f;
    return prep * std::max(0.80f, 1.0f - cold - hot);
}

RaceConditions GameDatabase::RollConditions(uint32_t day) const {
    RaceConditions c;
    if (places_.empty()) return c;
    uint32_t x = day * 2654435761u + 0x9E3779B9u;
    auto next = [&x]() {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return static_cast<float>(x >> 8) / 16777216.0f;
    };
    for (int i = 0; i < 4; ++i) next();
    const TrackPlace& p = places_[std::min(places_.size() - 1, static_cast<size_t>(next() * static_cast<float>(places_.size())))];
    c.place = p.name;
    c.altitude_m = p.altitude_m;
    c.air_c = std::round(p.air_min_c + (p.air_max_c - p.air_min_c) * next());
    c.track_c = std::round(c.air_c + 1.0f + 9.0f * next());
    c.prep = p.prep_min + (p.prep_max - p.prep_min) * next();
    return c;
}

float GameDatabase::KnockExcess(const OwnedCar& owned, float boost_bar, bool nitro_active, float air_c, float engine_c) const {
    const EngineDef* eng = FindEngine(owned.engine_id);
    const FuelDef* fuel = FindFuel(owned.tuning.fuel_id);
    if (eng == nullptr || fuel == nullptr) return 0.0f;
    const MechPartDef* cooler = FindMechPart(owned.intercooler_id);
    // Engines that left the factory with a turbo have the low compression it asks for
    const float cooled = boost_bar * (0.60f + 0.40f * (cooler != nullptr ? cooler->boost_heat_mult : 1.0f));
    float need = 91.0f + 7.5f * std::max(0.0f, cooled - 0.85f * eng->stock_boost_bar);
    need += 1.1f * owned.tuning.ignition_deg;
    need += (owned.tuning.lambda - 0.84f) * 40.0f;
    need += (air_c - 20.0f) * 0.10f + std::max(0.0f, engine_c - 102.0f) * 0.12f;
    if (nitro_active) {
        if (const NitrousDef* nos = FindNitrous(owned.nos_id)) need += nos->power_kw_bonus * 0.022f;
    }
    return need - fuel->octane;
}

int GameDatabase::RepairPrice(const OwnedCar& car, WearPart part) const {
    float whole = 0.0f;
    auto price_of = [this](const std::string& id) {
        const MechPartDef* mp = FindMechPart(id);
        return mp != nullptr ? static_cast<float>(mp->price) : 0.0f;
    };
    switch (part) {
        case WearPart::ENGINE: {
            const EngineDef* eng = FindEngine(car.engine_id);
            whole = 350.0f + 0.20f * static_cast<float>(eng != nullptr ? eng->swap_price : 0) + 0.18f * (price_of(car.internals_id) + price_of(car.camshaft_id));
            break;
        }
        case WearPart::TURBO: {
            const ForcedInductionDef* fi = FindForcedInduction(car.fi_id);
            whole = 700.0f + (fi != nullptr ? 0.35f * static_cast<float>(fi->price) : 0.0f);
            break;
        }
        case WearPart::GEARBOX: {
            const GearboxDef* box = FindGearbox(car.gearbox_id);
            whole = 650.0f + (box != nullptr ? 0.32f * static_cast<float>(box->price) : 0.0f);
            break;
        }
        case WearPart::TIRES: whole = 260.0f + 0.65f * price_of(car.tires_id); break;
    }
    const float worn = 1.0f - car.Health(part);
    if (worn < 0.005f) return 0;
    return std::max(10, static_cast<int>(whole * worn / 10.0f) * 10);
}

}  // namespace drag
