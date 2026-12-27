#include "car_class.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

struct ClassInfo {
    const char* name;
    int limit;
    RGBAColor color;
};

constexpr std::array<ClassInfo, kCarClasses> kClasses = {{
    {"D", 500, {58, 176, 214, 255}},
    {"C", 600, {236, 196, 48, 255}},
    {"B", 700, {240, 122, 34, 255}},
    {"A", 800, {224, 48, 58, 255}},
    {"S1", 900, {164, 84, 224, 255}},
    {"S2", 998, {52, 104, 226, 255}},
    {"X", kMaxIndex, {54, 190, 98, 255}},
}};

// Index for the combined time of the ideal run, straight lines between the points
struct Mark { float seconds; float index; };
constexpr std::array<Mark, 18> kMarks = {{
    {34.0f, 100.0f}, {31.0f, 130.0f}, {28.0f, 215.0f}, {25.5f, 330.0f}, {24.5f, 395.0f}, {23.5f, 465.0f}, {23.0f, 500.0f}, {22.3f, 550.0f}, {21.7f, 600.0f},
    {21.1f, 648.0f}, {20.4f, 700.0f}, {19.4f, 748.0f}, {18.4f, 800.0f}, {17.4f, 850.0f}, {16.2f, 900.0f}, {15.0f, 935.0f}, {13.6f, 970.0f}, {12.2f, 998.0f},
}};

float IdealSeconds(const GameDatabase& db, const OwnedCar& owned) {
    OwnedCar car = owned;
    car.tuning.diff_lock = 1.0f;
    car.tuning.vtec_rpm = 0.0f;
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return 99.0f;
    const ComputedCarStats st = db.ComputeCarStats(car);
    const std::string& drive = car.Drive(*def);
    const bool front = drive == "FWD";
    const bool all = drive == "AWD";
    const float front_share = std::clamp((def->chassis.front_weight_pct + st.front_weight_shift) / 100.0f, 0.30f, 0.70f);
    const float cg_over_wb = def->chassis.height_m * 0.385f / std::max(1.8f, def->chassis.wheelbase_m);
    const float mass = st.total_weight_kg + 75.0f;
    const float cda = def->drag_cd * st.drag_mult * 0.82f * def->chassis.width_m * def->chassis.height_m;

    // Power that is there on average between two well timed changes
    const float boost = std::clamp(car.tuning.boost_target_bar, 0.0f, st.max_boost_bar);
    const float top = std::min(st.redline_rpm, st.peak_hp_rpm * 1.06f);
    float power = 0.0f;
    constexpr int kPoints = 12;
    for (int i = 0; i < kPoints; ++i) {
        const float rpm = top * (0.70f + 0.30f * static_cast<float>(i) / static_cast<float>(kPoints - 1));
        power += db.SampleEngineTorqueNm(car, rpm, boost, false) * rpm * 0.104719755f / static_cast<float>(kPoints);
    }
    power *= st.driveline_efficiency;
    if (st.has_turbo) power *= 1.0f - 0.03f / st.spool_mult;

    const NitrousDef* nos = db.FindNitrous(car.nos_id);
    const float shot = nos != nullptr ? nos->power_kw_bonus * 1000.0f * st.driveline_efficiency * 0.95f : 0.0f;
    const float shot_sec = nos != nullptr ? nos->capacity_sec * static_cast<float>(std::max(1, car.nos_bottles)) : 0.0f;

    const float weight = mass * 9.81f;
    const float mu = st.base_tire_grip * (1.0f + st.diff_gain) * 1.12f;
    const float shift_loss = st.shift_duration_sec * st.shift_power_cut;
    float v = 0.0f, x = 0.0f, t = 0.0f, quarter = 0.0f, next_shift = 14.0f, open = 0.0f;
    constexpr float kStep = 0.03f;
    while (x < 1609.344f && t < 90.0f) {
        // The load moves to the back as the car pulls: good for rear-wheel drive, bad for front-wheel drive
        auto driven = [&](float accel) {
            const float moved = cg_over_wb * accel / 9.81f;
            return all ? 1.0f : std::clamp(front ? front_share - moved : 1.0f - front_share + moved, 0.25f, 1.0f);
        };
        const float drag_n = 0.6f * cda * v * v + weight * 0.013f;
        const float push = (power + (t > 0.8f && t < 0.8f + shot_sec ? shot : 0.0f)) / std::max(5.0f, v);
        float a = 4.0f;
        for (int i = 0; i < 3; ++i) a = std::min(push, mu * weight * driven(std::max(0.0f, a))) / mass - drag_n / mass;
        if (v > next_shift) {
            next_shift *= 1.42f;
            open = shift_loss;
        }
        if (open > 0.0f) {
            const float share = std::min(1.0f, open / kStep);
            a = a * (1.0f - share) - drag_n / mass * share;
            open -= kStep;
        }
        v = std::max(0.0f, v + a * kStep);
        x += v * kStep;
        t += kStep;
        if (quarter <= 0.0f && x >= 402.336f) quarter = t;
    }
    // The start decides one half and the breath of the engine the other
    return std::sqrt(quarter * t);
}

}  // namespace

const char* ClassName(CarClass c) { return kClasses[static_cast<size_t>(c)].name; }
RGBAColor ClassColor(CarClass c) { return kClasses[static_cast<size_t>(c)].color; }
int ClassLimit(CarClass c) { return kClasses[static_cast<size_t>(c)].limit; }
int ClassFloor(CarClass c) { return c == CarClass::D ? kMinIndex : ClassLimit(static_cast<CarClass>(static_cast<int>(c) - 1)) + 1; }

CarClass ClassOf(int index) {
    for (int i = 0; i < kCarClasses; ++i) {
        if (index <= kClasses[static_cast<size_t>(i)].limit) return static_cast<CarClass>(i);
    }
    return CarClass::X;
}

CarClass ClassFromName(const std::string& name) {
    for (int i = 0; i < kCarClasses; ++i) {
        if (name == kClasses[static_cast<size_t>(i)].name) return static_cast<CarClass>(i);
    }
    return CarClass::X;
}

int PerformanceIndex(const GameDatabase& db, const OwnedCar& car) {
    const float s = IdealSeconds(db, car);
    if (s >= kMarks.front().seconds) return kMinIndex;
    for (size_t i = 1; i < kMarks.size(); ++i) {
        const Mark& a = kMarks[i - 1];
        const Mark& b = kMarks[i];
        if (s >= b.seconds) return static_cast<int>(std::lround(a.index + (b.index - a.index) * (a.seconds - s) / (a.seconds - b.seconds)));
    }
    return kMaxIndex;
}

}  // namespace drag
