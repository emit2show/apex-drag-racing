#pragma once

#include "types.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace drag {

class GameDatabase {
public:
    bool LoadAll(std::string& out_error);
    std::string ResolveDataFilePath(const std::string& filename) const;

    const std::vector<CarDef>& Cars() const { return cars_; }
    const std::vector<EngineDef>& Engines() const { return engines_; }
    const std::vector<StarterDef>& Starters() const { return starters_; }
    const std::vector<CareerDef>& Careers() const { return careers_; }

    const CarDef* FindCar(const std::string& id) const;
    const EngineDef* FindEngine(const std::string& id) const;
    const MechPartDef* FindMechPart(const std::string& id) const;
    const ForcedInductionDef* FindForcedInduction(const std::string& id) const;
    const NitrousDef* FindNitrous(const std::string& id) const;
    const GearboxDef* FindGearbox(const std::string& id) const;
    const std::vector<GearboxDef>& Gearboxes() const { return gearboxes_; }
    // Fits a gearbox: loads its ratios and a final drive matched to the car's top speed
    void InstallGearbox(OwnedCar& car, const std::string& gearbox_id) const;
    const WheelArtSheet& WheelArt() const { return wheel_art_; }
    const std::vector<VisualPartDef>& VisualParts(const std::string& category) const;
    const BodyKitDef* FindBodyKit(int style) const;
    const std::vector<DrivetrainDef>& Drivetrains() const { return drivetrains_; }
    const DrivetrainDef* FindDrivetrain(const std::string& type) const {
        for (const auto& d : drivetrains_) {
            if (d.type == type) return &d;
        }
        return nullptr;
    }
    static constexpr int kMaxBottles = 4;
    // Cost of going from the bottles a car has to this number of them; each extra one costs a lot more
    int BottlePrice(int owned, int wanted) const {
        int total = 0;
        for (const auto& [count, price] : bottle_prices_) total += (count > owned && count <= wanted) ? price : 0;
        return total;
    }
    const VinylCatalog& Vinyls() const { return vinyls_; }
    const std::vector<NamedColor>& Palette() const { return palette_; }
    const VisualPartDef* FindVisualPart(const std::string& category, int style_index) const;

    std::vector<const MechPartDef*> GetMechPartsByCategory(const std::string& category) const;
    const std::vector<ForcedInductionDef>& ForcedInductions() const { return forced_inductions_; }
    const std::vector<NitrousDef>& NitrousKits() const { return nitrous_kits_; }
    const std::vector<VisualPartDef>& GetVisualParts(const std::string& category) const;

    OwnedCar CreateStockOwnedCar(const CarDef& car_def, int uid) const;
    OwnedCar BuildRivalOwnedCar(const RivalDef& rival) const;
    ComputedCarStats ComputeCarStats(const OwnedCar& owned) const;
    float SampleEngineTorqueNm(const OwnedCar& owned, float rpm, float current_boost_bar, bool nitro_active) const;

private:
    float InterpolateRawTorque(const EngineDef& eng, float rpm) const;

    std::vector<CarDef> cars_;
    std::vector<EngineDef> engines_;
    std::vector<MechPartDef> mech_parts_;
    std::vector<ForcedInductionDef> forced_inductions_;
    std::vector<NitrousDef> nitrous_kits_;
    std::vector<GearboxDef> gearboxes_;
    std::unordered_map<std::string, std::vector<VisualPartDef>> visual_parts_;
    std::vector<CareerDef> careers_;
    std::vector<StarterDef> starters_;
    std::vector<BodyKitDef> body_kits_;
    std::vector<DrivetrainDef> drivetrains_;
    std::vector<std::pair<int, int>> bottle_prices_;
    VinylCatalog vinyls_;
    std::vector<NamedColor> palette_;
    WheelArtSheet wheel_art_;

    std::unordered_map<std::string, size_t> car_index_;
    std::unordered_map<std::string, size_t> engine_index_;
    std::unordered_map<std::string, size_t> mech_index_;
    std::unordered_map<std::string, size_t> fi_index_;
    std::unordered_map<std::string, size_t> nos_index_;
};

}  // namespace drag
