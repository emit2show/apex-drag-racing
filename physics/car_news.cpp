#include "car_news.h"

#include <cmath>
#include <cstring>

namespace drag {

namespace {

// The same list writes and reads, so the two can never disagree
template <typename State, typename Each>
void Fields(State& st, Each&& each) {
    each(st.position_m, st.speed_mps, st.accel_mps2, st.rpm, st.gear, st.shift_timer, st.last_throttle, st.current_boost_bar);
    each(st.tire_temp_c, st.engine_temp_c, st.engine_blown, st.tire_blown, st.nitro_firing, st.vtec_on, st.rev_limiter_timer);
    each(st.wheel_slip_ratio, st.tread_slide_mps, st.driven_wheel_omega, st.chassis_pitch_deg, st.front_lift);
    each(st.backfire_intensity, st.pop_id, st.pop_seed, st.pop_cause, st.pop_revs, st.cut_hold, st.cut_depth, st.antilag_on);
    each(st.soot, st.brake_glow, st.chute, st.exhaust_flame, st.kid, st.staged, st.finished);
    auto& t = st.telemetry;
    each(t.reaction_time_sec, t.reaction_recorded, t.false_start_red_light, t.time_60ft_sec, t.time_330ft_sec, t.time_eighth_sec, t.speed_eighth_kmh, t.time_quarter_sec, t.speed_quarter_kmh);
    each(t.time_half_sec, t.speed_half_kmh, t.time_mile_sec, t.speed_mile_kmh, t.finish_time_sec, t.finish_speed_kmh, t.peak_speed_kmh, t.peak_accel_g);
}

void Put(std::string& out, float v) { out.append(reinterpret_cast<const char*>(&v), sizeof(v)); }
void Put(std::string& out, uint32_t v) { out.append(reinterpret_cast<const char*>(&v), sizeof(v)); }
void Put(std::string& out, int v) { out += static_cast<char>(v); }
void Put(std::string& out, bool v) { out += static_cast<char>(v ? 1 : 0); }
void Put(std::string& out, PopCause v) { out += static_cast<char>(v); }

class Reader {
public:
    explicit Reader(const std::string& in) : in_(in) {}
    void Get(float& v) {
        Raw(&v, sizeof(v));
        if (!std::isfinite(v)) good_ = false;
    }
    void Get(uint32_t& v) { Raw(&v, sizeof(v)); }
    void Get(int& v) { v = static_cast<signed char>(Byte()); }
    void Get(bool& v) { v = Byte() != 0; }
    void Get(PopCause& v) { v = static_cast<PopCause>(Byte() % 3); }
    bool Good() const { return good_ && at_ == in_.size(); }

private:
    void Raw(void* to, size_t size) {
        if (at_ + size > in_.size()) {
            good_ = false;
            return;
        }
        std::memcpy(to, in_.data() + at_, size);
        at_ += size;
    }
    unsigned char Byte() {
        unsigned char b = 0;
        Raw(&b, 1);
        return b;
    }
    const std::string& in_;
    size_t at_ = 0;
    bool good_ = true;
};

}  // namespace

std::string PackCar(const VehicleSimState& st, float clock) {
    std::string out;
    out.reserve(200);
    Put(out, clock);
    Fields(st, [&out](const auto&... f) { (Put(out, f), ...); });
    return out;
}

bool ReadCar(const std::string& news, VehicleSimState& out, float& clock) {
    Reader r(news);
    r.Get(clock);
    Fields(out, [&r](auto&... f) { (r.Get(f), ...); });
    return r.Good();
}

}  // namespace drag
