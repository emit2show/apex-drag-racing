// What surrounds the engine numbers: the day of the race and the fuel that is missing for a map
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

float RaceConditions::WeatherGrip(float wet_grip) const {
    switch (weather) {
        case Weather::RAIN: return wet_grip;
        case Weather::SAND: return 0.90f;
        case Weather::FOG: return 0.97f;
        default: return 1.0f;
    }
}

const char* WeatherName(Weather w) {
    switch (w) {
        case Weather::CLEAR: return "Céu limpo";
        case Weather::CLOUDY: return "Nublado";
        case Weather::RAIN: return "Chuva";
        case Weather::FOG: return "Nevoeiro";
        case Weather::SAND: return "Vento com areia";
    }
    return "";
}

const char* HourName(Hour h) {
    switch (h) {
        case Hour::DAY: return "de dia";
        case Hour::SUNSET: return "ao pôr do sol";
        case Hour::NIGHT: return "de noite";
    }
    return "";
}

RaceConditions GameDatabase::RollConditions(uint32_t day) const {
    RaceConditions c;
    if (places_.empty()) return c;
    uint32_t x = day * 2654435761u + 0x9E3779B9u;
    if (x == 0) x = 1;
    auto next = [&x]() {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return static_cast<float>(x >> 8) / 16777216.0f;
    };
    auto pick = [&next](const auto& weights) {
        int total = 0;
        for (int w : weights) total += w;
        float at = next() * static_cast<float>(total);
        for (size_t i = 0; i < weights.size(); ++i) {
            at -= static_cast<float>(weights[i]);
            if (at < 0.0f) return static_cast<int>(i);
        }
        return 0;
    };
    for (int i = 0; i < 4; ++i) next();
    const TrackPlace& p = places_[std::min(places_.size() - 1, static_cast<size_t>(next() * static_cast<float>(places_.size())))];
    c.place = p.name;
    c.where = p.where;
    c.scene = p.id;
    c.altitude_m = p.altitude_m;
    c.weather = static_cast<Weather>(pick(p.weather));
    c.hour = static_cast<Hour>(pick(p.hours));

    // The sun decides where in the usual range the day falls, and how much hotter the asphalt gets than the air
    const float warmth = c.hour == Hour::DAY ? 0.45f + 0.55f * next() : (c.hour == Hour::SUNSET ? 0.25f + 0.50f * next() : 0.45f * next());
    const bool covered = c.weather != Weather::CLEAR && c.weather != Weather::SAND;
    c.air_c = std::round(p.air_min_c + (p.air_max_c - p.air_min_c) * warmth * (covered ? 0.70f : 1.0f));
    float above = (c.hour == Hour::DAY ? 14.0f : (c.hour == Hour::SUNSET ? 8.0f : 3.0f)) * (0.6f + 0.6f * next());
    if (covered) above *= 0.35f;
    if (c.weather == Weather::RAIN) above = -1.0f;
    c.track_c = std::round(c.air_c + above);
    c.prep = p.prep_min + (p.prep_max - p.prep_min) * next();
    return c;
}

float GameDatabase::KnockExcess(const OwnedCar& owned, float boost_bar, bool nitro_active, float air_c, float engine_c) const {
    const EngineDef* eng = FindEngine(owned.engine_id);
    if (eng == nullptr) return 0.0f;
    if (eng->diesel) return -10.0f;  // it lives of what would break the others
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
    if (const MechPartDef* spark = FindMechPart(owned.ignition_id)) need -= spark->octane_bonus;
    // Water and methanol are only sprayed with the turbo working
    if (const MechPartDef* water = FindMechPart(owned.water_id)) need -= water->octane_bonus * std::clamp(boost_bar / 0.6f, 0.0f, 1.0f);
    return need - FuelOf(owned).octane;
}

}  // namespace drag
