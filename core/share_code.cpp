#include "share_code.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

namespace drag {

namespace {

constexpr uint32_t kFirstParts = 1;   // only the parts there were at first
constexpr uint32_t kSecondParts = 2;
constexpr uint32_t kAllParts = 3;
constexpr uint32_t kWideParts = 4;    // the same places with room for more parts in each

// Writes numbers bit by bit, or reads them back in the same order: one function describes the code both ways
class Bits {
public:
    explicit Bits(bool writing) : writing_(writing) {}

    void Field(uint32_t& value, int bits) {
        if (writing_) {
            for (int b = 0; b < bits; ++b) data_.push_back(((value >> b) & 1u) != 0);
            return;
        }
        value = 0;
        for (int b = 0; b < bits; ++b) {
            if (at_ >= data_.size()) {
                short_ = true;
                return;
            }
            if (data_[at_++]) value |= 1u << b;
        }
    }
    void Number(float& value, float lo, float hi, int bits) {
        const float top = static_cast<float>((1u << bits) - 1u);
        uint32_t n = static_cast<uint32_t>(std::lround(std::clamp((value - lo) / (hi - lo), 0.0f, 1.0f) * top));
        Field(n, bits);
        value = lo + (hi - lo) * static_cast<float>(n) / top;
    }
    void Flag(bool& value) {
        uint32_t n = value ? 1u : 0u;
        Field(n, 1);
        value = n != 0;
    }
    bool Short() const { return short_; }

    std::vector<bool> data_;

private:
    bool writing_;
    bool short_ = false;
    size_t at_ = 0;
};

template <typename List, typename Id>
void Choice(Bits& bits, std::string& id, const List& list, int width, bool& ok, Id id_of) {
    uint32_t n = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        if (id_of(list[i]) == id) n = static_cast<uint32_t>(i);
    }
    bits.Field(n, width);
    if (n >= list.size()) ok = false;
    else id = id_of(list[n]);
}

bool Pass(const GameDatabase& db, Bits& bits, OwnedCar& car) {
    bool ok = true;
    // The short code is enough while none of the newer parts is fitted
    uint32_t version = kFirstParts;
    for (size_t i = kFirstMechSlots; i < std::size(kMechSlots); ++i) {
        if (db.PartStage(car.*kMechSlots[i].car) > 0) version = i < kSecondMechSlots ? kSecondParts : kAllParts;
    }
    // The first eight of each kind fit in the short fields
    const auto far = [](const auto& list, const std::string& id, size_t first) {
        for (size_t i = first; i < list.size(); ++i) {
            if (list[i] == id) return true;
        }
        return false;
    };
    std::vector<std::string> ids;
    for (const ForcedInductionDef& fi : db.ForcedInductions()) ids.push_back(fi.id);
    bool wide = far(ids, car.fi_id, 16);
    for (const MechSlot& slot : kMechSlots) {
        ids.clear();
        for (const MechPartDef* p : db.GetMechPartsByCategory(slot.category)) ids.push_back(p->id);
        wide = wide || far(ids, car.*slot.car, 8);
    }
    if (wide || (!car.tuning.gear_ratios.empty() && car.tuning.final_drive < 1.895f)) version = kWideParts;
    bits.Field(version, 3);
    if (version < kFirstParts || version > kWideParts) return false;
    const int part_bits = version == kWideParts ? 4 : 3, fi_bits = version == kWideParts ? 5 : 4;

    const auto own_id = [](const auto& x) { return x.id; };
    // Versions of a car are counted from the end, so that new cars never move them
    const size_t base = db.BaseCars();
    uint32_t place = 0;
    for (size_t i = 0; i < db.Cars().size(); ++i) {
        if (db.Cars()[i].id == car.car_id) place = static_cast<uint32_t>(i < base ? i : 255 - (i - base));
    }
    bits.Field(place, 8);
    const size_t at = place < base ? place : base + (255 - place);
    if (at >= db.Cars().size()) return false;
    car.car_id = db.Cars()[at].id;
    const CarDef& def = *db.FindCar(car.car_id);
    const bool fresh = car.tuning.gear_ratios.empty();
    if (fresh) {
        const std::string id = car.car_id;
        car = db.CreateStockOwnedCar(def, 0);
        car.car_id = id;
    }
    Choice(bits, car.engine_id, db.Engines(), 8, ok, own_id);
    const size_t slots = version == kFirstParts ? kFirstMechSlots : version == kSecondParts ? kSecondMechSlots : std::size(kMechSlots);
    for (size_t i = 0; i < slots; ++i) Choice(bits, car.*kMechSlots[i].car, db.GetMechPartsByCategory(kMechSlots[i].category), part_bits, ok, [](const MechPartDef* p) { return p->id; });
    Choice(bits, car.fi_id, db.ForcedInductions(), fi_bits, ok, own_id);
    Choice(bits, car.nos_id, db.NitrousKits(), 3, ok, own_id);
    uint32_t bottles = static_cast<uint32_t>(std::clamp(car.nos_bottles, 1, GameDatabase::kMaxBottles) - 1);
    bits.Field(bottles, 2);
    car.nos_bottles = static_cast<int>(bottles) + 1;
    std::string box = car.gearbox_id;
    Choice(bits, box, db.Gearboxes(), 5, ok, own_id);
    uint32_t drive = car.drive.empty() ? 0u : 1u;
    for (size_t i = 0; i < db.Drivetrains().size(); ++i) {
        if (db.Drivetrains()[i].type == car.drive) drive = static_cast<uint32_t>(i) + 1u;
    }
    bits.Field(drive, 2);
    car.drive = drive == 0 || drive > db.Drivetrains().size() ? std::string() : db.Drivetrains()[drive - 1].type;
    if (!ok || bits.Short()) return false;

    // The ratios are only written when somebody touched them
    if (fresh) db.InstallGearbox(car, box);
    OwnedCar untouched = car;
    db.InstallGearbox(untouched, box);
    const auto hundredth = [](float r) { return std::lround((r - 0.40f) * 100.0f); };
    bool own_ratios = car.tuning.gear_ratios.size() == untouched.tuning.gear_ratios.size() &&
                      !std::equal(car.tuning.gear_ratios.begin(), car.tuning.gear_ratios.end(), untouched.tuning.gear_ratios.begin(), [&](float a, float b) { return hundredth(a) == hundredth(b); });
    bits.Flag(own_ratios);
    if (own_ratios) {
        for (float& r : car.tuning.gear_ratios) bits.Number(r, 0.40f, 5.51f, 9);
    }
    CarTuning& t = car.tuning;
    if (version == kWideParts) bits.Number(t.final_drive, kLongestFinal, 11.23f, 10);
    else bits.Number(t.final_drive, 1.90f, 7.01f, 9);
    bits.Number(t.tire_pressure_psi, 12.0f, 43.5f, 6);
    bits.Number(t.boost_target_bar, 0.0f, 5.1f, 8);
    bits.Number(t.launch_control_rpm, 1000.0f, 13700.0f, 7);
    const CarTuning factory;
    // Chassis, engine map and shift lights: a bit each when they are as they came
    bool chassis = t.ride_height_offset_mm != factory.ride_height_offset_mm || t.suspension_stiffness != factory.suspension_stiffness || t.damper_front != factory.damper_front || t.damper_rear != factory.damper_rear ||
                   t.diff_lock != factory.diff_lock || t.wheelie_bar != factory.wheelie_bar;
    bits.Flag(chassis);
    if (chassis) {
        bits.Number(t.ride_height_offset_mm, -45.0f, 25.0f, 5);
        for (float* v : {&t.suspension_stiffness, &t.damper_front, &t.damper_rear, &t.diff_lock, &t.wheelie_bar}) bits.Number(*v, 0.0f, 1.0f, 5);
    }
    Choice(bits, t.fuel_id, db.Fuels(), 3, ok, own_id);
    bool map = t.ignition_deg != 0.0f || t.lambda != factory.lambda || t.antilag != 0 || t.vtec_rpm > 0.0f || t.stall_rpm != factory.stall_rpm;
    bits.Flag(map);
    if (map) {
        bits.Number(t.ignition_deg, -10.0f, 10.0f, 6);
        bits.Number(t.lambda, 0.70f, 1.05f, 6);
        uint32_t antilag = static_cast<uint32_t>(std::clamp(t.antilag, 0, 2));
        bits.Field(antilag, 2);
        t.antilag = std::min(2, static_cast<int>(antilag));
        bits.Number(t.vtec_rpm, 0.0f, 12700.0f, 7);
        bits.Number(t.stall_rpm, 1500.0f, 7800.0f, 6);
    }
    return ok && !bits.Short();
}

uint32_t Checksum(const std::vector<bool>& data, size_t count) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < count; ++i) h = (h ^ (data[i] ? 97u : 31u)) * 16777619u;
    return (h ^ (h >> 15)) & 0x3FFu;
}

}  // namespace

std::string EncodeSetup(const GameDatabase& db, const OwnedCar& car) {
    Bits bits(true);
    OwnedCar copy = car;
    if (!Pass(db, bits, copy)) return std::string();
    uint32_t sum = Checksum(bits.data_, bits.data_.size());
    bits.Field(sum, 10);
    std::string out;
    for (size_t i = 0; i < bits.data_.size(); i += 5) {
        int n = 0;
        for (size_t b = 0; b < 5 && i + b < bits.data_.size(); ++b) n |= bits.data_[i + b] ? 1 << b : 0;
        if (i > 0 && (i / 5) % 5 == 0) out += '-';
        out += kShareAlphabet[n];
    }
    return out;
}

bool DecodeSetup(const GameDatabase& db, const std::string& code, OwnedCar& out) {
    const std::string alphabet = kShareAlphabet;
    Bits bits(false);
    for (char c : code) {
        if (c == '-' || c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        if (c == 'O') c = '0';
        if (c == 'I' || c == 'L') c = '1';
        const size_t n = alphabet.find(c);
        if (n == std::string::npos) return false;
        for (size_t b = 0; b < 5; ++b) bits.data_.push_back(((n >> b) & 1u) != 0);
    }
    OwnedCar car;
    car.tuning.gear_ratios.clear();
    if (!Pass(db, bits, car)) return false;
    // Whatever was read has to be what was written: the same code comes out of it
    const std::string again = EncodeSetup(db, car);
    std::string plain, given;
    for (char c : again) if (c != '-') plain += c;
    for (char c : code) {
        if (c == '-' || c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        given += c == 'O' ? '0' : (c == 'I' || c == 'L' ? '1' : c);
    }
    if (plain != given) return false;
    out = car;
    return true;
}

}  // namespace drag
