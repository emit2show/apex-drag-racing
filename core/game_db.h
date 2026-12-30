#pragma once

#include "start_sounds.h"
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
    const IconSheet& Icons() const { return icons_; }
    const BrandSheet& Brands() const { return brands_; }
    const SpoilerSheet& Spoilers() const { return spoilers_; }
    const SpoilerItem* FindSpoilerFor(const CarDef& car, int style) const;
    const SpoilerSheet& AeroParts() const { return aero_parts_; }
    const SpoilerItem* FindAeroPart(const std::string& group, int style) const;
    const HudSheet& Hud() const { return hud_; }
    const std::vector<VisualPartDef>& VisualParts(const std::string& category) const;
    const BodyKitDef* FindBodyKit(int style) const;
    // The kit this car shows for a kit number: one that its artwork no longer has becomes the Time Attack
    int BodyKitOn(const CarDef& car, int kit) const;
    const std::vector<DrivetrainDef>& Drivetrains() const { return drivetrains_; }
    const DrivetrainDef* FindDrivetrain(const std::string& type) const {
        for (const auto& d : drivetrains_) {
            if (d.type == type) return &d;
        }
        return nullptr;
    }
    const std::vector<FuelDef>& Fuels() const { return fuels_; }
    const StartSounds& Starts() const { return starts_; }
    // Where the rooms of the online races are, empty = nowhere
    const std::string& OnlineServer() const { return online_server_; }
    // What is really in the tank: petrol for petrol engines and Diesel for the others, whatever the setup says
    // Cars before the versions of them with other engines, which come after
    size_t BaseCars() const { return base_cars_; }
    const FuelDef& FuelOf(const OwnedCar& owned) const;
    // What a part does to the torque of this engine
    static float PartTorque(const EngineDef& eng, const MechPartDef& part);
    static float PartRevs(const EngineDef& eng, const MechPartDef& part) { return part.rpm_bonus * (eng.diesel ? 0.45f : 1.0f); }
    const FuelDef* FindFuel(const std::string& id) const {
        for (const auto& f : fuels_) {
            if (f.id == id) return &f;
        }
        return nullptr;
    }
    const std::vector<HelpSection>& Help() const { return help_; }
    const std::vector<TrophyDef>& Trophies() const { return trophies_; }
    const std::vector<FaultDef>& Faults() const { return faults_; }
    // Drivers of the night races, each with a car that is not for sale anywhere
    const std::vector<RivalDef>& StreetRivals() const { return street_rivals_; }
    const std::vector<TrackPlace>& Places() const { return places_; }
    // Weather of a race: the same number always gives the same day
    RaceConditions RollConditions(uint32_t day) const;

    static constexpr int kMaxBottles = 4;
    // Cost of going from the bottles a car has to this number of them; each extra one costs a lot more
    int BottlePrice(int owned, int wanted) const {
        int total = 0;
        for (const auto& [count, price] : bottle_prices_) total += (count > owned && count <= wanted) ? price : 0;
        return total;
    }
    const VinylCatalog& Vinyls() const { return vinyls_; }
    const std::vector<LiveryDef>& Liveries() const { return liveries_; }
    const LiveryDef* FindLivery(const std::string& id) const;
    static void PaintWith(OwnedCar& car, const LiveryDef& livery);
    const std::vector<RollClassDef>& RollClasses() const { return roll_classes_; }
    const std::vector<NamedColor>& Palette() const { return palette_; }
    const VisualPartDef* FindVisualPart(const std::string& category, int style_index) const;

    std::vector<const MechPartDef*> GetMechPartsByCategory(const std::string& category) const;
    const std::vector<ForcedInductionDef>& ForcedInductions() const { return forced_inductions_; }
    const std::vector<NitrousDef>& NitrousKits() const { return nitrous_kits_; }
    const std::vector<VisualPartDef>& GetVisualParts(const std::string& category) const;

    OwnedCar CreateStockOwnedCar(const CarDef& car_def, int uid) const;
    OwnedCar BuildRivalOwnedCar(const RivalDef& rival) const;
    // The same rival on a given day: in the rain he leaves the slicks at home
    OwnedCar BuildRivalOnDay(const RivalDef& rival, const RaceConditions& day) const;
    ComputedCarStats ComputeCarStats(const OwnedCar& owned) const;
    float SampleEngineTorqueNm(const OwnedCar& owned, float rpm, float current_boost_bar, bool nitro_active, float air_density = 1.0f, CamProfile cam = CamProfile::AUTO) const;
    // Engine speed at which this car changes to the hot cam, 0 if it has only one
    float VtecPoint(const OwnedCar& owned) const;
    // Octane that is missing for this map at full load; above zero the engine detonates
    float KnockExcess(const OwnedCar& owned, float boost_bar, bool nitro_active, float air_c = 20.0f, float engine_c = 90.0f) const;
    int PartStage(const std::string& id) const {
        const MechPartDef* mp = FindMechPart(id);
        return mp != nullptr ? mp->stage : 0;
    }

private:
    static float CamFactor(const EngineDef& eng, float lookup_rpm, bool hot);
    float InterpolateRawTorque(const EngineDef& eng, float rpm) const;

    std::vector<CarDef> cars_;
    size_t base_cars_ = 0;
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
    std::vector<FuelDef> fuels_;
    std::vector<TrackPlace> places_;
    std::vector<HelpSection> help_;
    std::vector<TrophyDef> trophies_;
    std::vector<FaultDef> faults_;
    std::vector<RivalDef> street_rivals_;
    std::string online_server_;
    StartSounds starts_;
    VinylCatalog vinyls_;
    std::vector<LiveryDef> liveries_;
    std::vector<RollClassDef> roll_classes_;
    std::vector<NamedColor> palette_;
    WheelArtSheet wheel_art_;
    IconSheet icons_;
    BrandSheet brands_;
    SpoilerSheet spoilers_;
    SpoilerSheet aero_parts_;
    HudSheet hud_;

    std::unordered_map<std::string, size_t> car_index_;
    std::unordered_map<std::string, size_t> engine_index_;
    std::unordered_map<std::string, size_t> mech_index_;
    std::unordered_map<std::string, size_t> fi_index_;
    std::unordered_map<std::string, size_t> nos_index_;
};

}  // namespace drag
