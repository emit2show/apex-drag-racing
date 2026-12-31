#include "car_class.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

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
    {"X", 1199, {54, 190, 98, 255}},
    {"XX", 1399, {0, 196, 178, 255}},
    {"XXX", 1599, {255, 31, 110, 255}},
    {"APX", kMaxIndex, {212, 255, 0, 255}},
}};

// Index for the combined time of the ideal run, straight lines between the points
struct Mark { float seconds; float index; };
constexpr std::array<Mark, 22> kMarks = {{
    {35.9f, 100.0f}, {32.3f, 130.0f}, {28.75f, 215.0f}, {25.9f, 330.0f}, {24.75f, 395.0f}, {23.65f, 465.0f}, {23.1f, 500.0f}, {22.35f, 550.0f}, {21.7f, 600.0f},
    {21.05f, 648.0f}, {20.3f, 700.0f}, {19.25f, 748.0f}, {18.2f, 800.0f}, {17.15f, 850.0f}, {15.95f, 900.0f}, {14.75f, 935.0f}, {13.4f, 970.0f}, {12.0f, 998.0f},
    {10.9f, 1199.0f}, {10.0f, 1399.0f}, {9.2f, 1599.0f}, {7.6f, 1999.0f},
}};

constexpr size_t kTorquePoints = 33;
constexpr float kRpmPerRad = 9.5492966f;

// What the ideal run needs to know about a car
struct IdealCar {
    bool front = false;
    bool all = false;
    bool converter = false;
    float front_share = 0.55f;
    float cg_over_wb = 0.20f;
    float mass = 1400.0f;
    float wheel_mass = 60.0f;        // what the turning wheels weigh on top of that
    float cda = 0.65f;
    float grip = 1.0f;
    float slide_loss = 0.2f;         // grip lost by a tyre that only spins
    float ref_load = 7400.0f;
    float wheel_r = 0.31f;
    float redline = 7000.0f;
    float pull_from = 4000.0f;       // below these revs the clutch or the converter is still slipping
    float inertia = 0.16f;
    float efficiency = 0.91f;
    float shift_loss = 0.2f;
    float shot = 0.0f;
    float shot_sec = 0.0f;
    float peak_power = 0.0f;
    float launch_torque = 0.0f;
    std::array<float, kTorquePoints> torque{};
    std::vector<float> gears;

    float Torque(float rpm) const {
        const float x = std::clamp(rpm / redline, 0.0f, 1.0f) * static_cast<float>(kTorquePoints - 1);
        const size_t i = std::min(kTorquePoints - 2, static_cast<size_t>(x));
        return torque[i] + (torque[i + 1] - torque[i]) * (x - static_cast<float>(i));
    }
};

IdealCar MakeIdeal(const GameDatabase& db, const OwnedCar& car, const CarDef& def) {
    const ComputedCarStats st = db.ComputeCarStats(car);
    const ChassisDef& ch = def.chassis;
    IdealCar c;
    const std::string& drive = car.Drive(def);
    c.front = drive == "FWD";
    c.all = drive == "AWD";
    c.converter = st.torque_converter;
    c.front_share = std::clamp((ch.front_weight_pct + st.front_weight_shift) / 100.0f, 0.30f, 0.70f);
    // Front-wheel drive is set up low and stiff, the others soft, so that the weight goes where the car pulls
    c.cg_over_wb = (ch.height_m * 0.385f - (c.front ? 0.04f : 0.0f)) * (c.front ? 0.97f : 1.02f) / std::max(1.8f, ch.wheelbase_m);
    c.mass = st.total_weight_kg + 75.0f;
    c.cda = def.drag_cd * st.drag_mult * 0.82f * ch.width_m * ch.height_m;
    c.grip = st.base_tire_grip * (1.0f + st.diff_gain) * 1.10f;
    c.slide_loss = 1.0f - st.tire_slide_ratio;
    c.ref_load = st.tire_width_mm * 18.5f * (c.all ? 4.0f : 2.0f);
    c.wheel_r = ch.tire_radius_m;
    c.wheel_mass = (1.15f * std::pow(c.wheel_r / 0.32f, 3.0f) * (st.tire_width_mm / 225.0f) * (c.all ? 4.0f : 2.0f) + 0.25f) / (c.wheel_r * c.wheel_r);
    c.redline = st.redline_rpm;
    c.pull_from = st.torque_converter ? st.stall_rpm : st.redline_rpm * 0.60f;
    c.inertia = st.engine_inertia;
    c.efficiency = st.driveline_efficiency;
    c.shift_loss = st.shift_duration_sec * st.shift_power_cut;
    if (const NitrousDef* nos = db.FindNitrous(car.nos_id)) {
        c.shot = nos->power_kw_bonus * 1000.0f * st.driveline_efficiency * 0.95f;
        c.shot_sec = nos->capacity_sec * static_cast<float>(std::max(1, car.nos_bottles));
    }
    const float boost = std::clamp(car.tuning.boost_target_bar, 0.0f, st.max_boost_bar);
    for (size_t i = 0; i < kTorquePoints; ++i) {
        const float rpm = c.redline * static_cast<float>(i) / static_cast<float>(kTorquePoints - 1);
        c.torque[i] = db.SampleEngineTorqueNm(car, rpm, boost, false);
        if (i >= 20) c.peak_power = std::max(c.peak_power, c.torque[i] * rpm / kRpmPerRad);
        if (i >= 12 && i <= 24) c.launch_torque = std::max(c.launch_torque, c.torque[i]);
    }
    // The gears that came with the gearbox: tuning them does not change the class
    const GearboxDef* box = db.FindGearbox(car.gearbox_id);
    c.gears = box != nullptr && !box->ratios.empty() ? box->ratios : def.gear_ratios;
    if (c.gears.empty()) c.gears.push_back(3.0f);
    return c;
}

float RunIdeal(const IdealCar& c, float distance_m, float final_drive) {
    constexpr float kStep = 0.08f;
    const float weight = c.mass * 9.81f;
    float v = 0.0f, x = 0.0f, t = 0.0f, open = 0.0f, a = 4.0f;
    size_t gear = 0;
    while (x < distance_m && t < 90.0f) {
        float ratio = c.gears[gear] * final_drive / c.wheel_r;
        float rpm = v * ratio * kRpmPerRad;
        // Up a gear at the redline, or as soon as the next one pulls as much
        while (gear + 1 < c.gears.size()) {
            const float next = c.gears[gear + 1] * final_drive / c.wheel_r;
            const float next_rpm = v * next * kRpmPerRad;
            if (rpm < c.redline * 0.985f && (rpm < c.redline * 0.6f || c.Torque(next_rpm) * next < c.Torque(rpm) * ratio)) break;
            ++gear;
            ratio = next;
            rpm = next_rpm;
            open += c.shift_loss;
        }
        const bool slipping = rpm < c.pull_from;
        float torque = rpm > c.redline * 1.01f ? 0.0f : c.Torque(std::max(rpm, c.pull_from));
        if (slipping && !c.converter) torque = 0.7f * c.launch_torque + 0.3f * torque;
        float push = torque * ratio * c.efficiency;
        if (t > 0.8f && t < 0.8f + c.shot_sec) push += c.shot / std::max(6.0f, v);
        const float drag_n = 0.6f * c.cda * v * v + weight * 0.013f;
        // The engine has to be spun up too, and in the low gears that weighs a lot
        const float moving = c.mass + c.wheel_mass;
        const float with_engine = moving + (slipping ? 0.0f : c.inertia * ratio * ratio * c.efficiency);
        for (int i = 0; i < 2; ++i) {
            // The load moves to the back as the car pulls: good for rear-wheel drive, bad for front-wheel drive
            const float moved = c.cg_over_wb * std::max(0.0f, a) / 9.81f;
            const float load = weight * (c.all ? 0.965f : std::clamp(c.front ? c.front_share - moved : 1.0f - c.front_share + moved, 0.20f, 1.0f));
            float hold = c.grip * load * std::clamp(1.0f - 0.14f * (load / c.ref_load - 1.0f), 0.78f, 1.10f) * (x < 60.0f ? 1.06f : 1.0f);
            // The more power is left over, the harder it is to keep the tyres from spinning
            if (push > hold) hold *= 1.0f - 0.8f * c.slide_loss * std::min(1.0f, (push / hold - 1.0f) * 0.2f);
            a = push > hold ? (hold - drag_n) / moving : (push - drag_n) / with_engine;
        }
        float now = a;
        if (open > 0.0f) {
            const float share = std::min(1.0f, open / kStep);
            now = a * (1.0f - share) - drag_n / c.mass * share;
            open -= kStep;
        }
        v = std::max(0.0f, v + now * kStep);
        x += v * kStep;
        t += kStep;
    }
    return t - (x - distance_m) / std::max(1.0f, v);
}

// The best time with the final drive that suits the distance
float BestIdeal(const IdealCar& c, float distance_m, float speed_gain) {
    const float trap = speed_gain * std::cbrt(c.peak_power * c.efficiency / c.mass);
    float best = 90.0f;
    const size_t count = c.gears.size();
    for (size_t k = 0; k < 3 && k < count; ++k) {
        const float ratio = c.redline * 0.95f / kRpmPerRad * c.wheel_r / std::max(1.0f, trap * c.gears[count - 1 - k]);
        best = std::min(best, RunIdeal(c, distance_m, std::clamp(ratio, kLongestFinal, 6.5f)));
    }
    return best;
}

float IdealSeconds(const GameDatabase& db, const OwnedCar& owned) {
    OwnedCar car = owned;
    car.tuning.diff_lock = 1.0f;
    car.tuning.vtec_rpm = 0.0f;
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return 99.0f;
    const IdealCar c = MakeIdeal(db, car, *def);
    // The start decides one half and the breath of the engine the other
    return std::sqrt(BestIdeal(c, 402.336f, 7.9f) * BestIdeal(c, 1609.344f, 11.0f));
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
    return CarClass::APX;
}

bool InClass(int index, CarClass c) { return ClassOf(index) == c || (c == CarClass::X && index > ClassLimit(c)); }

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
