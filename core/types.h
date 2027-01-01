#pragma once

#include <raylib.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace drag {

enum class PaintFinish : int {
    SOLID = 0,
    METALLIC = 1,
    PEARL = 2,
    MATTE = 3
};

enum class HudStyle : int {
    PRO_DRAG = 0,
    PERFORMANCE,
    RACE_DASH,
    NEO_TUNER,
    MUSCLE,
    TUNER,
    LCD_DASH,
    HYPERCAR,
    GLASS_DRAG,      // these four are projected, with nothing behind but a thin glass
    GLASS_JET,
    GLASS_TUNER,
    GLASS_MINIMAL,
    THERMAL,
    WAVE,
    FLUID,
    RIBBON,
    VTWELVE,
    TOURER,
    TRACK,
    ANGULAR,
    EIGHTIES
};
inline constexpr int kHudStyles = 21;

// How the player wants each gauge. 0 = as it comes, otherwise one of the colours of HudRenderer
struct HudColors {
    int ink = 0;                    // numbers and marks
    int accent = 0;                 // needle, bar and gear
    int face = 0;                   // what is behind
};

// Where a piece of the race screen goes. Until the player moves it, it follows the gauge
struct HudSpot {
    bool moved = false;
    float x = 0.0f;                 // its middle, on a screen of 1280 x 720
    float y = 0.0f;
    float scale = 1.0f;
};

inline constexpr float kHudMinScale = 0.6f;
inline constexpr float kHudMaxScale = 1.4f;

enum class LightStyle : int { THREE = 0, ROW, TO_MIDDLE, LAMP };
inline constexpr int kLightStyles = 4;
enum class LightsShown : int { AUTO = 0, ALWAYS, NEVER };  // AUTO: only when the gauge has none of its own

struct HudSettings {
    std::array<HudColors, kHudStyles> colors{};
    HudSpot gauge, lights, cam;
    LightStyle light_style = LightStyle::THREE;
    LightsShown shown = LightsShown::AUTO;
    int light_colors = 0;
    int cam_color = 0;
};

// Pictures of the gauges and where each piece is (data/hud.json)
struct HudGlyph {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    float ox = 0.0f, oy = 0.0f, advance = 0.0f;
    float gx = 0.0f, gy = 0.0f, gw = 0.0f, gh = 0.0f;   // its blurred copy, for the light round it
};
struct HudFont {
    float tall = 1.0f;
    std::map<int, HudGlyph> glyphs;
};
struct HudSheet {
    std::map<std::string, std::array<float, 4>> cases, parts;
    std::map<std::string, int> sheet;   // where each housing is, when not in the first sheet: 1 = with the parts, 2 = second sheet
    std::map<std::string, HudFont> fonts;
};

struct RGBAColor {
    uint8_t r = 200;
    uint8_t g = 200;
    uint8_t b = 200;
    uint8_t a = 255;

    Color ToRaylib() const { return Color{r, g, b, a}; }
    static RGBAColor FromRaylib(Color c) { return RGBAColor{c.r, c.g, c.b, c.a}; }
};

enum class EngineLayout : int { INLINE, BOXER4, BANKED, V8_CROSS, V10_ODD, ROTARY };

// How a Diesel gets its fuel, which decides how it sounds when a remapped ECU cuts it: a distributor pump, a pump in each
// injector or a common rail
enum class Injection { PUMP, UNIT, RAIL };

struct SoundProfile {
    int cylinders = 4;
    float unevenness = 0.1f;  // how different the cylinders are from each other
    float rasp = 0.5f;
    EngineLayout layout = EngineLayout::INLINE;
    float displacement_l = 2.0f;
    bool diesel = false;
    Injection injection = Injection::RAIL;
    uint32_t seed = 1;        // small fixed differences, so that no two engines sound the same
};

struct EngineDef {
    std::string id;
    std::string code;
    std::string name;
    std::string layout;
    float displacement_l = 2.0f;
    float weight_kg = 160.0f;
    float idle_rpm = 850.0f;
    float redline_rpm = 7000.0f;
    float max_rpm = 7300.0f;
    std::string stock_aspiration = "NA";
    float stock_boost_bar = 0.0f;
    float peak_torque_nm = 200.0f;
    float peak_hp = 150.0f;
    float thermal_capacity = 1.25f;
    float max_temp_c = 130.0f;
    bool swappable = false;
    int swap_price = 5000;
    std::vector<std::pair<float, float>> torque_curve;   // with the right cam at each speed
    // Honda engines with two cam profiles: the speed the factory changes to the hot one, 0 = a single profile, and the
    // share of the torque the mild one has lost by then
    float vtec_rpm = 0.0f;
    float vtec_step = 0.0f;
    // Burns when it is injected: no spark, no knock, short revs, and black smoke when there is more fuel than air
    bool diesel = false;
    float smoke = 0.0f;          // 0..1, how much it smokes as it left the factory
    float shortfall = 0.0f;      // how far it breathes behind the strongest engines, as a logarithm. 0 = one of them
    SoundProfile sound;
};

struct MechPartDef {
    std::string id;
    std::string category;
    std::string name;
    int stage = 0;
    int price = 0;
    std::string min_class;          // only for cars of this class or above, empty = for any car
    float torque_mult = 1.0f;
    float catch_up = 0.0f;          // share of the distance to the strongest engines that it makes up for
    float weight_delta_kg = 0.0f;
    float weight_mult = 1.0f;
    float light_share = 0.0f;       // share of what the car weighs over a bare tube chassis that it takes away
    float rpm_bonus = 0.0f;
    float heat_mult = 1.0f;
    float max_temp_bonus_c = 0.0f;
    float shift_time_mult = 1.0f;
    float grip_bonus = 0.0f;
    float opt_temp_c = 70.0f;
    float brake_force_mult = 1.0f;
    RGBAColor caliper_color{150, 155, 160, 255};
    float exhaust_bass = 0.0f;
    float clutch_capacity_mult = 1.0f;
    float clutch_min_nm = 0.0f;     // what it holds at least, however small the car it goes in
    float flywheel_mult = 1.0f;
    float traction_control = 0.0f;
    float slip_peak = 0.10f;
    float slide_ratio = 0.78f;
    float width_mult = 1.0f;
    float tread_mult = 1.0f;        // how much heat the rubber takes in before it gets hot
    float boost_heat_mult = 1.0f;   // heat the turbo or blower puts into the engine
    float boost_torque = 0.0f;      // denser air at 1 bar of boost
    float airflow_mult = 1.0f;      // how much heat the moving air takes away
    float diff_lock = 0.0f;         // most a differential can tie both wheels together
    float wet_grip = 0.80f;         // share of its grip a tyre keeps in the rain
    float slide_bonus = 0.0f;       // grip won by a tyre that is already spinning
    float spool_mult = 1.0f;        // how fast the turbo wakes up
    float spool_lag = 1.0f;         // share of the revs it needs before that
    float octane_bonus = 0.0f;      // knock it keeps away, as octane
    float drag_mult = 1.0f;
    float driveline_mult = 1.0f;    // share of the power that is not lost on the way to the wheels
    float power_cut_mult = 1.0f;    // drive lost in each shift
    float gear_whine = 0.0f;        // 0..1, song of straight-cut teeth
    std::string text;               // empty = described by the shop
};

struct FuelDef {
    std::string id;
    std::string name;
    std::string description;
    float octane = 98.0f;           // resistance to detonation
    float power = 1.0f;
    float heat = 1.0f;
    int run_price = 0;              // what one run costs
    int min_ecu = 0;                // stage of the ECU it needs
    bool diesel = false;            // for engines of that kind only
};

struct ForcedInductionDef {
    std::string id;
    std::string name;
    std::string type;  // STOCK, SINGLE_TURBO, TWIN_TURBO, SUPERCHARGER
    int price = 0;
    float max_boost_bar = 0.0f;
    float spool_rate = 4.0f;
    float min_spool_rpm_ratio = 0.30f;
    float efficiency = 0.55f;
    float weight_kg = 0.0f;
    float heat_factor = 1.0f;
    float whistle_gain = 0.35f;
};

struct NitrousDef {
    std::string id;
    std::string name;
    int price = 0;
    float power_kw_bonus = 0.0f;
    float torque_nm_bonus = 0.0f;
    float capacity_sec = 0.0f;
    float heat_per_sec = 0.0f;
    float weight_kg = 0.0f;
};

struct GearboxDef {
    std::string id;
    std::string name;
    std::string type;             // STOCK, H, DOG, SEQ, DCT, AUTO
    std::string description;
    int gears = 0;
    int price = 0;
    float shift_time_sec = 0.28f;
    float power_cut = 1.0f;       // share of drive lost while shifting (1 = clutch in, 0 = seamless)
    float efficiency = 0.91f;
    float weight_kg = 0.0f;
    int top_speed_gear = 0;       // gear that reaches the car's top speed; the ones above are overdrives
    float stall_max = 0.0f;       // highest stall speed its converter comes with, 0 = not adjustable. By hand it goes up to the limiter
    bool transbrake = false;      // holds the car on the line against the engine and lets go at once
    std::vector<float> ratios;
};

struct VisualPartDef {
    std::string id;
    std::string category;
    int style_index = 0;
    std::string name;
    int price = 0;
};

// Wheels cut from artwork (data/assets/wheels.png + data/wheels.json), indexed by car number - 1
struct WheelArtDef {
    bool valid = false;
    float metal = 0.6f;       // typical brightness of the rim, so any wheel can be painted any colour
    RGBAColor average;
};

struct WheelArtSheet {
    int cell = 128;
    int columns = 16;
    int rim_px = 60;
    std::vector<WheelArtDef> wheels;
};

// Pictures of parts and menu icons, all in one image
struct IconSheet {
    int cell = 192;
    int columns = 12;
    std::map<std::string, int> index;
};

// Manufacturer emblems atlas (data/assets/brands.png + data/brands.json)
struct BrandSheet {
    int cell_w = 256;
    int cell_h = 160;
    int columns = 6;
    std::map<std::string, int> index;
};

// Chassis-matched 2.5D PNG spoilers atlas (data/assets/spoilers.png + data/spoilers.json)
struct SpoilerItem {
    int style = 2;
    int cell = 0;
    std::string name;
    int price = 0;
    float ax = 0.5f;
    float ay = 0.92f;
    std::array<float, 4> box{};     // what is painted of the cell, in pixels; empty = all of it
    bool flush = false;             // lies along the bodywork, instead of standing on supports
    bool painted = false;           // bodywork: comes in the colour of the car
};

struct SpoilerSheet {
    int cell_w = 240;
    int cell_h = 160;
    int columns = 10;
    std::map<std::string, std::vector<SpoilerItem>> groups;
};

inline std::string SpoilerGroupFor(const std::string& archetype) {
    if (archetype == "hatchback_90s" || archetype == "boxy_hatch" || archetype == "wagon_sleeper" || archetype == "mini_classic") return "hatch";
    if (archetype == "muscle_classic" || archetype == "muscle_modern" || archetype == "pickup_sleeper") return "muscle";
    if (archetype == "supercar_modern" || archetype == "mid_engine_wedge" || archetype == "porsche_911") return "supercar";
    return "coupe";
}

// Attachment points measured on each car's own artwork (data/car_anchors.json, built by tools/build_sheet_art.py).
// X is a fraction of the car length (0 = rear), heights are fractions of the car height above the ground.
struct CarAnchors {
    std::vector<float> top;       // 51 samples of the body's upper outline
    float hood_x0 = 0.69f;        // base of the windshield
    float front_bottom = 0.15f;
    float rear_bottom = 0.18f;
    float sill = 0.15f;
    std::array<float, 4> glass{0.30f, 0.62f, 0.60f, 0.92f};  // x0, x1, bottom, top
    float arch = 1.045f;          // radius of the wheel arch, in tyre radii
    std::array<float, 2> head{0.968f, -1.0f};  // headlight and taillight centres; height < 0 = estimated
    std::array<float, 2> tail{0.014f, -1.0f};
    bool has_oem_wing = false;

    bool Valid() const { return top.size() > 1; }
    // Where the roof ends at the back, for the cars whose spoiler sits there
    float RoofEnd() const {
        const float high = *std::max_element(top.begin(), top.end()) - 0.075f;
        for (size_t i = 0; i < top.size(); ++i) {
            if (top[i] >= high) return static_cast<float>(i) / static_cast<float>(top.size() - 1);
        }
        return 0.165f;
    }
    float TopAt(float nx) const {
        float f = (nx < 0.0f ? 0.0f : (nx > 1.0f ? 1.0f : nx)) * static_cast<float>(top.size() - 1);
        size_t i = static_cast<size_t>(f);
        if (i + 1 >= top.size()) return top.back();
        float t = f - static_cast<float>(i);
        return top[i] * (1.0f - t) + top[i + 1] * t;
    }
};

// Complete body kits (data/bodykits.json). Which ones a car has depends on its artwork (CarVisualProfile::kits)
struct BodyKitDef {
    int style = 1;
    std::string name;
    int price = 0;
};

struct CarVisualProfile {
    std::string archetype;
    float length_m = 4.4f;
    float height_m = 1.35f;
    float front_axle_x = 0.80f;
    float rear_axle_x = 0.21f;
    float wheel_radius_m = 0.32f;
    int default_spoiler_style = 0;
    bool has_side_scoop = false;
    bool has_popup_headlights = false;
    std::vector<Vector2> body_points;
    std::vector<Vector2> window_points;
    CarAnchors anchors;
    std::map<int, CarAnchors> kits;  // body kit style -> anchors measured on that kit's artwork
};

// Where each kind of exhaust comes out of the car before the player moves it: shares of the length and of the height
struct ExhaustPlace {
    float x = 0.025f, y = 0.0f;
    float width_m = 0.56f;
    float tip_x = -0.42f, tip_y = 0.0f;  // the mouth of the pipe, in widths from its middle
    float aim_deg = 0.0f;                // 0 = straight back

    // The round and square outlets go on the side skirt, ahead of the rear wheel; only the one made for the wing stays there
    static bool OnSkirt(int style) { return style >= 40 && style <= 48; }

    static ExhaustPlace Of(const CarVisualProfile& vis, const CarAnchors& an, int style) {
        const float mx = 1.0f / vis.length_m, mv = 1.0f / vis.height_m;
        const float between = vis.front_axle_x - vis.rear_axle_x;
        if (style == 25) return {0.02f, an.rear_bottom + 0.22f * mv, 0.68f, -0.25f, -0.35f, 65.0f};
        if (style == 27) {
            const float x = an.hood_x0 + (0.94f - an.hood_x0) * 0.45f;
            return {x, an.TopAt(x) + 0.06f * mv, 0.44f, -0.20f, -0.28f, 62.0f};
        }
        if (style == 28 || style == 29) return {vis.front_axle_x - 0.09f, an.sill + 0.22f * mv, style == 29 ? 0.56f : 0.46f, -0.26f, -0.18f, 32.0f};
        if (style == 34 || style == 37) return {vis.rear_axle_x + 0.14f, an.sill + 0.04f * mv, 0.58f, -0.44f, 0.0f, 0.0f};
        if (style >= 30 && style <= 39) return {(vis.rear_axle_x + vis.front_axle_x) * 0.5f, an.sill + 0.04f * mv, std::max(0.92f, between * vis.length_m * 0.58f), -0.44f, 0.0f, 0.0f};
        if (OnSkirt(style)) return {vis.rear_axle_x + (vis.wheel_radius_m * 1.35f + 0.14f) * mx, an.sill + 0.075f * mv, 0.28f, -0.18f, 0.0f, 12.0f};
        if (style >= 40) return OnWing(vis, an);
        return {0.025f, an.rear_bottom + 0.02f * mv, 0.56f, -0.42f, 0.0f, 0.0f};
    }
    static ExhaustPlace OnWing(const CarVisualProfile& vis, const CarAnchors& an) { return {vis.front_axle_x + 0.115f, an.front_bottom + 0.18f / vis.height_m, 0.28f, -0.18f, 0.0f, 12.0f}; }
};

// Real-world chassis data used by the physics
struct ChassisDef {
    std::string tire = "205/55R16";
    float rim_inch = 17.0f;       // both read from the tyre size
    float tire_aspect = 0.45f;
    float tire_width_mm = 205.0f;
    float tire_radius_m = 0.31f;
    float wheelbase_m = 2.55f;
    float front_weight_pct = 55.0f;
    float width_m = 1.72f;
    float height_m = 1.36f;
    std::string gearbox_type = "H";
    float shift_time_sec = 0.28f;

    // The rim has a fixed size: the profile only sets how much rubber stands around it
    static constexpr float kMinProfile = 0.25f;
    static constexpr float kMaxProfile = 0.85f;
    float RimRadius(int inch) const { return static_cast<float>(inch) * 0.0127f; }
    float StockTireRadius() const { return rim_inch * 0.0127f + tire_width_mm * 0.001f * tire_aspect; }
    // Outer radius of a wheel in metres, on the same scale as tire_radius_m
    float TireRadius(int inch, float profile) const {
        return tire_radius_m * (RimRadius(inch) + tire_width_mm * 0.001f * profile) / StockTireRadius();
    }
    // Profiles that still fit under the arches of this car with a given rim
    float MinProfile(int inch) const { return FitProfile(inch, 0.90f); }
    float MaxProfile(int inch) const { return FitProfile(inch, 1.06f); }
    int MaxRim() const {
        int inch = 21;
        while (inch > 10 && RimRadius(inch) + tire_width_mm * 0.001f * kMinProfile > StockTireRadius() * 1.06f) --inch;
        return inch;
    }

private:
    float FitProfile(int inch, float share) const {
        const float p = (StockTireRadius() * share - RimRadius(inch)) / (tire_width_mm * 0.001f);
        return p < kMinProfile ? kMinProfile : (p > kMaxProfile ? kMaxProfile : p);
    }
};

struct CarDef {
    int number = 1;
    std::string id;
    std::string version_of;  // the same model with another engine: the id of the car that lends it the body, the wheels and the kits
    const std::string& ArtId() const { return version_of.empty() ? id : version_of; }
    std::string name;
    std::string manufacturer;
    std::string category;
    std::string drivetrain;  // FWD, RWD, AWD
    int year = 2000;
    float weight_kg = 1300.0f;
    std::string stock_engine_id;
    std::string stock_tires_id = "tires_stock";
    int price = 10000;
    float traction_control = 0.0f;  // what the factory electronics do, 0 = none
    float drag_cd = 0.32f;
    std::vector<float> gear_ratios;
    float final_drive = 3.90f;
    RGBAColor default_color{180, 185, 192, 255};
    CarVisualProfile visual;
    ChassisDef chassis;
};

// How far each corner of a vinyl is from where a rectangle would have it, as a share of its width and height
struct VinylCorners {
    enum : int { TOP_LEFT, TOP_RIGHT, BOTTOM_RIGHT, BOTTOM_LEFT, COUNT };
    std::array<float, COUNT> dx{};  // to the right
    std::array<float, COUNT> dy{};  // down

    bool Square() const {
        for (size_t i = 0; i < dx.size(); ++i) {
            if (dx[i] != 0.0f || dy[i] != 0.0f) return false;
        }
        return true;
    }
    // Where the corner is, with the middle of the vinyl at 0 and its sides at -0.5 and 0.5
    float X(int corner) const { return ((corner == TOP_LEFT || corner == BOTTOM_LEFT) ? -0.5f : 0.5f) + dx[static_cast<size_t>(corner)]; }
    float Y(int corner) const { return (corner <= TOP_RIGHT ? -0.5f : 0.5f) + dy[static_cast<size_t>(corner)]; }
    // The same seen in a mirror
    VinylCorners Mirrored() const {
        return VinylCorners{{-dx[TOP_RIGHT], -dx[TOP_LEFT], -dx[BOTTOM_LEFT], -dx[BOTTOM_RIGHT]}, {dy[TOP_RIGHT], dy[TOP_LEFT], dy[BOTTOM_LEFT], dy[BOTTOM_RIGHT]}};
    }
    static constexpr float kFarthest = 8.0f;    // how far a corner goes from its place, in sizes of the vinyl

    // Whether it is a plain shape with four corners or a triangle, instead of one that crosses itself or folds inwards
    bool Convex() const {
        for (int i = 0; i < COUNT; ++i) {
            const int b = (i + 1) % COUNT, c = (i + 2) % COUNT;
            if ((X(b) - X(i)) * (Y(c) - Y(b)) - (Y(b) - Y(i)) * (X(c) - X(b)) < -1e-4f) return false;
        }
        return true;
    }
};

// One pass of a brush over a layer painted by hand, from pressing to letting go
struct BrushStroke {
    int brush = 0;              // of kBrushes (render/hand_paint.h)
    int size = 40;              // across, on the canvas
    bool rub = false;           // takes paint away instead
    std::vector<std::array<int16_t, 2>> path;
};

// A layer painted by hand. The canvas is a box twice as long as it is high, kWide by kTall.
struct HandPainting {
    static constexpr int kWide = 2048;
    static constexpr int kTall = 1024;
    static constexpr size_t kMaxStrokes = 400;
    static constexpr size_t kMaxPoints = 8000;

    int id = 0;                 // every painting in memory has its own
    int redo = 0;               // goes up when strokes are taken back: the picture has to start again
    bool live = false;          // under the brush right now
    std::vector<BrushStroke> strokes;

    size_t Points() const {
        size_t n = 0;
        for (const BrushStroke& s : strokes) n += s.path.size();
        return n;
    }
    static int NewId() {
        static int last = 0;
        return ++last;
    }
};

struct VinylLayer {
    static constexpr const char* kByHand = "manual";    // the shape of a layer that has a painting
    static constexpr int kMaxGroups = 9;
    static constexpr int kMaxCuts = 8;  // layers that may rub out the same group

    std::string shape = "bar";  // VinylShapeDef::id
    float pos_x = 0.50f;        // centre, as a share of the body length
    float pos_y = 0.42f;        // centre, as a share of the body height (0 = ground)
    float scale_x = 0.35f;      // size, as a share of the body length and height
    float scale_y = 0.16f;
    float rotation_deg = 0.0f;
    VinylCorners corners;
    std::shared_ptr<const HandPainting> painting;   // copies of the layer share it
    bool mirrored = false;
    int group = 0;              // layers with the same number are handled together; 0 = none
    bool erase = false;         // rubs out the layers under it
    int erase_group = 0;        // which ones: 0 = all of them, showing the paint of the car; else only those of this group
    RGBAColor color{240, 240, 240, 255};
};

// Shapes that can be put on a car (data/vinyls.json)
struct VinylShapeDef {
    std::string id;
    std::string name;
    std::string category;
    int cell = 0;
    float width_m = 0.4f;       // size when it is first placed
    float height_m = 0.4f;
};

// A whole car painted at once: its paint and the layers over it (data/liveries.json)
struct LiveryDef {
    std::string id;
    std::string name;
    std::string text;
    RGBAColor paint;
    PaintFinish finish = PaintFinish::METALLIC;
    RGBAColor pearl;
    std::vector<VinylLayer> layers;
    bool free = false;              // everybody has it from the start
    std::string pack;               // optional themed pack tab ("rua", "neon")
};

struct AeroMaskLayer {
    static constexpr int kMaxMasks = 8;
    int target = 0;                 // 0=front, 1=rear, 2=skirt, 3=spoiler, 4=exhaust
    std::string shape = "rect";     // shape ID from vinyls.json
    float pos_x = 0.50f;            // centre along body length (0=rear, 1=front)
    float pos_y = 0.25f;            // centre along body height (0=ground)
    float scale_x = 0.16f;
    float scale_y = 0.16f;
    float rotation_deg = 0.0f;
    bool positive = false;          // false = negative (erase part), true = positive (reveal only inside)
};

struct VinylCatalog {
    int cell = 160;
    int columns = 12;
    int margin = 9;             // empty pixels around each shape
    bool has_custom = false;    // the shapes of the player (tools/VinisCustomizados.cs) come in a second picture, below the first
    std::vector<std::pair<std::string, std::string>> categories;  // id, name
    std::vector<VinylShapeDef> shapes;

    const VinylShapeDef* Find(const std::string& id) const {
        for (const auto& s : shapes) {
            if (s.id == id) return &s;
        }
        return nullptr;
    }
};

struct NamedColor {
    std::string name;
    RGBAColor color;
};

inline constexpr float kLongestFinal = 1.00f;   // for engines that turn slowly and still want to go fast

struct CarTuning {
    std::vector<float> gear_ratios;
    float final_drive = 3.90f;
    float ride_height_offset_mm = 0.0f;   // -45mm to +25mm
    float suspension_stiffness = 0.55f;   // 0.1 (soft drag squat) to 1.0 (stiff track)
    float tire_pressure_psi = 28.0f;      // 12 PSI (drag radial hook) to 44 PSI
    float boost_target_bar = 0.0f;        // 0.0 to max allowed by turbo/stock
    float launch_control_rpm = 4200.0f;   // 2500 to redline
    float stall_rpm = 3200.0f;            // converter of the gearboxes that let it be chosen

    // Engine map
    std::string fuel_id = "gas98";
    float ignition_deg = 0.0f;            // advance over the safe factory map
    float lambda = 0.84f;                 // mixture at full load: below 0.8 rich and cool, above 0.9 lean and hot
    int antilag = 0;                      // 0 off, 1 soft, 2 hard
    int bov_style = 0;                    // 0 = classic psssh, 1 = turbo flutter (stututu), 2 = race whistle
    float vtec_rpm = 0.0f;                // where the hot cam comes in, 0 = the factory point

    // Chassis
    float damper_front = 0.45f;           // 0 lets the nose rise freely, 1 holds it down
    float damper_rear = 0.55f;            // 0 bounces, 1 is slow to settle
    float diff_lock = 0.60f;              // share of what the differential allows
    float wheelie_bar = 0.50f;            // 0 touches early, 1 lets the nose climb
    int weight_balance = 0;               // 0=Stock, 1=Front(+6%), 2=FrontMax(+11%), 3=Mid(50/50), 4=Rear(+6%), 5=RearMax(+11%)
    // Shift lights over the gauges: automatic ones follow the best point of each gear
    bool shift_light_custom = false;
    float shift_yellow_rpm = 5500.0f;
    float shift_green_rpm = 6200.0f;
    float shift_red_rpm = 6700.0f;
};

struct BallastPreset {
    int id;
    const char* key;
    const char* name;
    const char* desc;
    int price;
    float weight_kg;
    float front_pct_delta;
    bool target_mid;
};

inline constexpr BallastPreset kBallastPresets[6] = {
    {0, "ballast_0", "De origem",        "Distribuição natural de fábrica sem lastro extra.",                                     0,    0.0f,   0.0f, false},
    {1, "ballast_1", "Lastro Frontal",   "Placas à frente (+6% frente, +14 kg). Ajuda FWD a agarrar e trava cavalinhos.",       1400, 14.0f,  +6.0f, false},
    {2, "ballast_2", "Frontal Extremo",  "Lastro pesado à frente (+11% frente, +28 kg). Máxima tração em FWD extremos.",        3200, 28.0f, +11.0f, false},
    {3, "ballast_3", "Centro 50/50",     "Bateria e lastro ao centro (tende para 50/50, +10 kg). Ideal para AWD.",              2200, 10.0f,   0.0f, true},
    {4, "ballast_4", "Lastro Traseiro",  "Placas atrás (+6% trás, +14 kg). Esmaga os pneus traseiros em arranques RWD.",        1400, 14.0f,  -6.0f, false},
    {5, "ballast_5", "Traseiro Extremo", "Lastro pesado atrás (+11% trás, +28 kg). Arranque máximo RWD (pede anti-cavalinho).", 3200, 28.0f, -11.0f, false},
};

inline float EffectiveFrontPct(float stock_front_pct, float drive_shift_pct, int weight_balance) {
    const int wb = weight_balance < 0 ? 0 : (weight_balance > 5 ? 5 : weight_balance);
    const BallastPreset& bp = kBallastPresets[wb];
    float pct = stock_front_pct + drive_shift_pct;
    if (bp.target_mid) pct += (50.0f - pct) * 0.72f;
    else pct += bp.front_pct_delta;
    return pct < 28.0f ? 28.0f : (pct > 74.0f ? 74.0f : pct);
}

enum class Weather : int { CLEAR = 0, CLOUDY = 1, RAIN = 2, FOG = 3, SAND = 4 };
enum class Hour : int { DAY = 0, SUNSET = 1, NIGHT = 2 };
const char* WeatherName(Weather w);
const char* HourName(Hour h);

// Air and asphalt of one race. The defaults are the reference the cars were measured in
struct RaceConditions {
    std::string place;
    std::string where;
    std::string scene;            // artwork in data/assets/scenery
    Weather weather = Weather::CLEAR;
    Hour hour = Hour::NIGHT;
    float air_c = 20.0f;
    float altitude_m = 0.0f;
    float track_c = 28.0f;
    float prep = 1.0f;            // rubber and glue on the strip

    float AirDensity() const;     // relative to the reference
    float SurfaceGrip() const;    // the same, for a dry tyre on a dry strip
    // What the weather leaves of it for a tyre that keeps wet_grip of its grip in the rain
    float WeatherGrip(float wet_grip) const;
};

struct HelpTopic {
    std::string title;
    std::string text;
};

struct HelpSection {
    std::string title;
    std::vector<HelpTopic> topics;
};

// One of the pictures a place is made of, from what is behind to what is beside the track. All of them are strips of one sheet
struct SceneLayer {
    float src_y = 0.0f, src_h = 0.0f;       // on the sheet
    float fast_y = -1.0f;                   // the same one smeared by the speed, below 0 = there is none
    float y = 0.0f, h = 0.0f;               // on the screen
    float px_per_m = 0.0f;                  // how fast it goes by: the nearer, the faster
    float light_y = 0.0f, light_h = 0.0f;   // its windows at night, on the sheet of the lights. No height = none
};
struct SceneDepth {
    float tile_px = 0.0f;                   // width on the screen until it repeats
    std::vector<SceneLayer> layers;         // the last one stands where the wall of the track is
    std::vector<std::array<float, 2>> lamps;  // heads of the street lamps on the last strip, on the sheet
};

struct TrackPlace {
    std::string id;
    std::string name;
    std::string where;
    std::array<int, 5> weather{1, 0, 0, 0, 0};  // how often each Weather and Hour happens here
    std::array<int, 3> hours{0, 0, 1};
    float altitude_m = 0.0f;
    float air_min_c = 10.0f;
    float air_max_c = 25.0f;
    float prep_min = 0.95f;
    float prep_max = 1.0f;
    SceneDepth depth;                       // without layers it has the plain picture
};

// Which wheels push the car. Every car can be converted; the differences between two of them are what the conversion changes
struct DrivetrainDef {
    std::string type;             // FWD, RWD, AWD
    std::string name;
    std::string description;
    int price = 0;
    float weight_kg = 0.0f;
    float front_pct = 0.0f;       // share of the weight that moves to the front axle
    float efficiency = 1.0f;      // relative to a rear-wheel-drive car
};

// The parts that are bolted to one particular engine: they do not fit another one
struct EngineKit {
    std::string intake_id = "intake_stock";
    std::string exhaust_id = "exhaust_stock";
    std::string camshaft_id = "cam_stock";
    std::string internals_id = "internals_stock";
    std::string ecu_id = "ecu_stock";
    std::string fi_id = "fi_stock";
    std::string intercooler_id = "intercooler_stock";
    std::string oil_cooler_id = "oil_cooler_stock";
    std::string fuel_cooler_id = "fuel_cooler_stock";
    std::string head_id = "head_stock";
    std::string stroke_id = "stroke_stock";
    std::string ignition_id = "ignition_stock";
    std::string pulleys_id = "pulleys_stock";
    std::string wastegate_id = "wastegate_stock";
    std::string water_id = "water_meth_stock";
};

struct VisualLook {
    bool saved = false;
    int bodykit_preset = 0;
    int front_bumper_style = 0;
    float front_dx = 0.0f;
    float front_dy = 0.0f;
    float front_scale = 1.0f;
    int rear_bumper_style = 0;
    float rear_dx = 0.0f;
    float rear_dy = 0.0f;
    float rear_scale = 1.0f;
    int side_skirt_style = 0;
    float skirt_dx = 0.0f;
    float skirt_dy = 0.0f;
    float skirt_scale = 1.0f;
    int hood_style = 0;
    int spoiler_style = 0;
    float spoiler_dx = 0.0f;
    float spoiler_dy = 0.0f;
    float spoiler_scale = 1.0f;
    float spoiler_rot = 0.0f;
    int headlights_style = 0;
    int taillights_style = 0;
    int rims_style = 0;
    int exhaust_visual_style = 0;
    float exhaust_dx = 0.0f;
    float exhaust_dy = 0.0f;
    float exhaust_scale = 1.0f;
    float exhaust_rot = 0.0f;
    int spoiler_paint = 0;
    int front_paint = 0;
    int rear_paint = 0;
    int skirt_paint = 0;
    int exhaust_paint = 0;
    int aero_behind_mask = 0;
    int headlight_color = 0;
    int caliper_style = 0;
    int neon_mode = 0;
    int flame_style = 0;
    float drop_mm = 0.0f;
    int rim_size_inch = 17;
    float tire_profile = 0.45f;
    int tire_style = 0;
    bool rim_painted = false;
    RGBAColor rim_color{210, 214, 220, 255};
    RGBAColor paint_color{180, 185, 190, 255};
    RGBAColor pearl_color{235, 240, 255, 255};
    PaintFinish paint_finish = PaintFinish::METALLIC;
    float window_tint = 0.72f;
    bool neon_enabled = false;
    RGBAColor neon_color{0, 225, 255, 220};
    std::vector<VinylLayer> vinyls;
    std::vector<AeroMaskLayer> aero_masks;
};

struct OwnedCar {
    int uid = 1;
    std::string nickname;         // one-off cars have a name of their own
    std::string car_id;
    std::string engine_id;

    // Mechanical parts by category
    std::string intake_id = "intake_stock";
    std::string exhaust_id = "exhaust_stock";
    std::string camshaft_id = "cam_stock";
    std::string internals_id = "internals_stock";
    std::string ecu_id = "ecu_stock";
    std::string weight_id = "weight_stock";
    std::string brakes_id = "brakes_stock";
    std::string clutch_id = "clutch_stock";
    std::string tires_id = "tires_stock";
    std::string gearbox_id = "gearbox_stock";
    std::string drive;            // converted drivetrain, empty = as it left the factory

    std::string diff_id = "diff_stock";
    std::string suspension_id = "susp_stock";
    std::string wheelie_id = "wheelie_none";

    // Cooling
    std::string intercooler_id = "intercooler_stock";
    std::string oil_cooler_id = "oil_cooler_stock";
    std::string fuel_cooler_id = "fuel_cooler_stock";

    std::string head_id = "head_stock";
    std::string stroke_id = "stroke_stock";
    std::string ignition_id = "ignition_stock";
    std::string pulleys_id = "pulleys_stock";
    std::string wastegate_id = "wastegate_stock";
    std::string water_id = "water_meth_stock";
    std::string driveshaft_id = "driveshaft_stock";
    std::string bars_id = "bars_stock";
    std::string undertray_id = "undertray_stock";
    std::string shifter_id = "shifter_stock";
    std::string gearset_id = "gearset_stock";

    // Forced induction & nitrous
    std::string fi_id = "fi_stock";
    std::string nos_id = "nos_none";
    int nos_bottles = 1;          // each one is a single shot

    // Visual part style indices (0..9) & full Body Kit preset (0..4)
    int bodykit_preset = 0;       // 0 = stock body, otherwise a BodyKitDef style
    int front_bumper_style = 0;
    float front_dx = 0.0f;
    float front_dy = 0.0f;
    float front_scale = 1.0f;
    int rear_bumper_style = 0;
    float rear_dx = 0.0f;
    float rear_dy = 0.0f;
    float rear_scale = 1.0f;
    int side_skirt_style = 0;
    float skirt_dx = 0.0f;
    float skirt_dy = 0.0f;
    float skirt_scale = 1.0f;
    int hood_style = 0;
    int spoiler_style = 0;
    float spoiler_dx = 0.0f;      // horizontal fitment offset in metres (-0.30..+0.30)
    float spoiler_dy = 0.0f;      // vertical fitment offset in metres (-0.22..+0.22)
    float spoiler_scale = 1.0f;   // size multiplier (0.65..1.45)
    float spoiler_rot = 0.0f;     // tilt angle in degrees (-20..+20)
    int headlights_style = 0;
    int taillights_style = 0;
    int rims_style = 0;
    int exhaust_visual_style = 0;
    float exhaust_dx = 0.0f;
    float exhaust_dy = 0.0f;
    float exhaust_scale = 1.0f;
    float exhaust_rot = 0.0f;
    int spoiler_paint = 0;        // 0=Original, 1=Body, 2=Matte Black, 3=White, 4=Gold, 5=Red, 6=Volt, 7=Ice
    int front_paint = 0;
    int rear_paint = 0;
    int skirt_paint = 0;
    int exhaust_paint = 0;
    int aero_behind_mask = 0;     // bits 0..4: front, rear, skirt, spoiler, exhaust drawn behind bodywork
    int headlight_color = 0;      // 0=Auto, 1=Xenon, 2=JDM Yellow, 3=Ice Blue, 4=Demon Red, 5=Acid Volt, 6=UV Purple
    int caliper_style = 0;        // 0=Auto, 1=Brembo Red, 2=Ceramic Yellow, 3=Acid Volt, 4=Blue, 5=Gold, 6=Purple, 7=White
    int neon_mode = 0;            // 0=Fixed, 1=Breathing, 2=RPM Reactive, 3=Strobe
    int flame_style = 0;          // 0=Realista, 1=Metanol Azul, 2=Titânio Violeta, 3=Verde Tóxico, 4=Diesel Fumo Extra
    int interior_style = 0;

    // Only for the looks: neither the physics nor the class of the car know about it
    float drop_mm = 0.0f;         // how much lower the body sits, on top of the suspension height of the tuning

    // Wheel, paint, tint, neon & vinyl customization
    int rim_size_inch = 17;       // 10..ChassisDef::MaxRim()
    float tire_profile = 0.45f;   // sidewall height as a share of the tyre width
    int tire_style = 0;           // 0=Auto, 1=Stealth, 2=White letters, 3=Yellow, 4=Volt, 5=Red, 6=Whitewall, 7=Redline, 8=Voltline
    bool rim_painted = false;     // false = factory finish of the wheel
    RGBAColor rim_color{210, 214, 220, 255};

    RGBAColor paint_color{180, 185, 190, 255};
    RGBAColor pearl_color{235, 240, 255, 255};
    PaintFinish paint_finish = PaintFinish::METALLIC;

    float window_tint = 0.72f;    // 0.10 (smoked) to 0.92 (limo dark)
    bool neon_enabled = false;
    RGBAColor neon_color{0, 225, 255, 220};

    std::vector<VinylLayer> vinyls;
    std::vector<AeroMaskLayer> aero_masks;
    std::array<VisualLook, 3> looks{};
    CarTuning tuning;

    VisualLook CaptureLook() const {
        VisualLook lk;
        lk.saved = true;
        lk.bodykit_preset = bodykit_preset;
        lk.front_bumper_style = front_bumper_style;
        lk.front_dx = front_dx; lk.front_dy = front_dy; lk.front_scale = front_scale;
        lk.rear_bumper_style = rear_bumper_style;
        lk.rear_dx = rear_dx; lk.rear_dy = rear_dy; lk.rear_scale = rear_scale;
        lk.side_skirt_style = side_skirt_style;
        lk.skirt_dx = skirt_dx; lk.skirt_dy = skirt_dy; lk.skirt_scale = skirt_scale;
        lk.hood_style = hood_style;
        lk.spoiler_style = spoiler_style;
        lk.spoiler_dx = spoiler_dx; lk.spoiler_dy = spoiler_dy; lk.spoiler_scale = spoiler_scale; lk.spoiler_rot = spoiler_rot;
        lk.headlights_style = headlights_style;
        lk.taillights_style = taillights_style;
        lk.rims_style = rims_style;
        lk.exhaust_visual_style = exhaust_visual_style;
        lk.exhaust_dx = exhaust_dx; lk.exhaust_dy = exhaust_dy; lk.exhaust_scale = exhaust_scale; lk.exhaust_rot = exhaust_rot;
        lk.spoiler_paint = spoiler_paint; lk.front_paint = front_paint; lk.rear_paint = rear_paint;
        lk.skirt_paint = skirt_paint; lk.exhaust_paint = exhaust_paint;
        lk.aero_behind_mask = aero_behind_mask;
        lk.headlight_color = headlight_color; lk.caliper_style = caliper_style;
        lk.neon_mode = neon_mode; lk.flame_style = flame_style;
        lk.drop_mm = drop_mm;
        lk.rim_size_inch = rim_size_inch; lk.tire_profile = tire_profile; lk.tire_style = tire_style;
        lk.rim_painted = rim_painted; lk.rim_color = rim_color;
        lk.paint_color = paint_color; lk.pearl_color = pearl_color; lk.paint_finish = paint_finish;
        lk.window_tint = window_tint; lk.neon_enabled = neon_enabled; lk.neon_color = neon_color;
        lk.vinyls = vinyls;
        lk.aero_masks = aero_masks;
        return lk;
    }

    void ApplyLook(const VisualLook& lk) {
        if (!lk.saved) return;
        bodykit_preset = lk.bodykit_preset;
        front_bumper_style = lk.front_bumper_style;
        front_dx = lk.front_dx; front_dy = lk.front_dy; front_scale = lk.front_scale;
        rear_bumper_style = lk.rear_bumper_style;
        rear_dx = lk.rear_dx; rear_dy = lk.rear_dy; rear_scale = lk.rear_scale;
        side_skirt_style = lk.side_skirt_style;
        skirt_dx = lk.skirt_dx; skirt_dy = lk.skirt_dy; skirt_scale = lk.skirt_scale;
        hood_style = lk.hood_style;
        spoiler_style = lk.spoiler_style;
        spoiler_dx = lk.spoiler_dx; spoiler_dy = lk.spoiler_dy; spoiler_scale = lk.spoiler_scale; spoiler_rot = lk.spoiler_rot;
        headlights_style = lk.headlights_style;
        taillights_style = lk.taillights_style;
        rims_style = lk.rims_style;
        exhaust_visual_style = lk.exhaust_visual_style;
        exhaust_dx = lk.exhaust_dx; exhaust_dy = lk.exhaust_dy; exhaust_scale = lk.exhaust_scale; exhaust_rot = lk.exhaust_rot;
        spoiler_paint = lk.spoiler_paint; front_paint = lk.front_paint; rear_paint = lk.rear_paint;
        skirt_paint = lk.skirt_paint; exhaust_paint = lk.exhaust_paint;
        aero_behind_mask = lk.aero_behind_mask;
        headlight_color = lk.headlight_color; caliper_style = lk.caliper_style;
        neon_mode = lk.neon_mode; flame_style = lk.flame_style;
        drop_mm = lk.drop_mm;
        rim_size_inch = lk.rim_size_inch; tire_profile = lk.tire_profile; tire_style = lk.tire_style;
        rim_painted = lk.rim_painted; rim_color = lk.rim_color;
        paint_color = lk.paint_color; pearl_color = lk.pearl_color; paint_finish = lk.paint_finish;
        window_tint = lk.window_tint; neon_enabled = lk.neon_enabled; neon_color = lk.neon_color;
        vinyls = lk.vinyls;
        aero_masks = lk.aero_masks;
    }

    // Per-car owned upgrades unlocked for free re-equip. Engine parts are stored per engine, see EnginePartKey()
    std::set<std::string> unlocked_items;
    // Kits of the engines this car owns that are not fitted now
    std::map<std::string, EngineKit> engine_kits;

    // Bottles paid for so far
    int OwnedBottles() const {
        int n = 1;
        for (int k = 2; k <= 4; ++k) {
            if (unlocked_items.count("nos_bottles_" + std::to_string(k)) > 0) n = k;
        }
        return n;
    }

    const std::string& Drive(const CarDef& def) const { return drive.empty() ? def.drivetrain : drive; }

    static std::string EnginePartKey(const std::string& engine, const std::string& part) { return engine + "/" + part; }
    bool OwnsEnginePart(const std::string& engine, const std::string& part) const { return unlocked_items.count(EnginePartKey(engine, part)) > 0; }

    EngineKit Kit() const;
    void SetKit(const EngineKit& k);
    // The kit an engine has when it goes into this car: the one it was taken out with, or stock
    EngineKit KitOf(const std::string& engine) const {
        if (engine == engine_id) return Kit();
        const auto it = engine_kits.find(engine);
        return it != engine_kits.end() ? it->second : EngineKit{};
    }

    // Telemetry records
    int wins = 0;
    int losses = 0;
    float best_quarter_sec = 0.0f;
    float best_half_sec = 0.0f;
    float best_mile_sec = 0.0f;
    float best_two_mile_sec = 0.0f;
    float best_0_100_sec = 0.0f;
    float best_trap_kmh = 0.0f;

    // Car Mastery (4 goals -> Bronze / Prata / Ouro / Lenda +10% cash)
    bool mastery_sub_et = false;
    bool mastery_speed = false;
    bool mastery_giant_killer = false;

    int MasteryGoals() const {
        return (wins >= 5 ? 1 : 0) + (mastery_sub_et ? 1 : 0) + (mastery_speed ? 1 : 0) + (mastery_giant_killer ? 1 : 0);
    }
    bool IsLegend() const { return MasteryGoals() >= 4; }
    const char* MasteryLabel() const {
        switch (MasteryGoals()) {
            case 1: return "BRONZE";
            case 2: return "PRATA";
            case 3: return "OURO";
            case 4: return "LENDA";
            default: return "";
        }
    }
};

// Every place that takes one part of data/parts.json. Whatever has to go through all the parts of a car uses this list.
// The share codes write the parts in this order: new places go at the end
struct MechSlot {
    const char* category;
    const char* key;                  // in the save
    const char* label;
    std::string OwnedCar::*car;
    std::string EngineKit::*kit;      // null = it belongs to the car and not to the engine
};

inline constexpr MechSlot kMechSlots[] = {
    {"intake", "intake_id", "Admissão", &OwnedCar::intake_id, &EngineKit::intake_id},
    {"exhaust", "exhaust_id", "Escape", &OwnedCar::exhaust_id, &EngineKit::exhaust_id},
    {"camshaft", "camshaft_id", "Cames", &OwnedCar::camshaft_id, &EngineKit::camshaft_id},
    {"internals", "internals_id", "Internos", &OwnedCar::internals_id, &EngineKit::internals_id},
    {"ecu", "ecu_id", "ECU", &OwnedCar::ecu_id, &EngineKit::ecu_id},
    {"weight_reduction", "weight_id", "Peso", &OwnedCar::weight_id, nullptr},
    {"brakes", "brakes_id", "Travões", &OwnedCar::brakes_id, nullptr},
    {"clutch", "clutch_id", "Embraiagem", &OwnedCar::clutch_id, nullptr},
    {"tires", "tires_id", "Pneus", &OwnedCar::tires_id, nullptr},
    {"intercooler", "intercooler_id", "Intercooler", &OwnedCar::intercooler_id, &EngineKit::intercooler_id},
    {"oil_cooler", "oil_cooler_id", "Radiador óleo", &OwnedCar::oil_cooler_id, &EngineKit::oil_cooler_id},
    {"fuel_cooler", "fuel_cooler_id", "Rad. combustível", &OwnedCar::fuel_cooler_id, &EngineKit::fuel_cooler_id},
    {"differential", "diff_id", "Diferencial", &OwnedCar::diff_id, nullptr},
    {"suspension", "suspension_id", "Suspensão", &OwnedCar::suspension_id, nullptr},
    {"wheelie_bar", "wheelie_id", "Anti-cavalinho", &OwnedCar::wheelie_id, nullptr},
    {"head", "head_id", "Cabeça", &OwnedCar::head_id, &EngineKit::head_id},
    {"stroke", "stroke_id", "Cilindrada", &OwnedCar::stroke_id, &EngineKit::stroke_id},
    {"ignition", "ignition_id", "Ignição", &OwnedCar::ignition_id, &EngineKit::ignition_id},
    {"pulleys", "pulleys_id", "Acessórios", &OwnedCar::pulleys_id, &EngineKit::pulleys_id},
    {"wastegate", "wastegate_id", "Coletor do turbo", &OwnedCar::wastegate_id, &EngineKit::wastegate_id},
    {"water_meth", "water_id", "Água-metanol", &OwnedCar::water_id, &EngineKit::water_id},
    {"driveshaft", "driveshaft_id", "Veios", &OwnedCar::driveshaft_id, nullptr},
    {"traction_bars", "bars_id", "Barras de tração", &OwnedCar::bars_id, nullptr},
    {"undertray", "undertray_id", "Fundo", &OwnedCar::undertray_id, nullptr},
    {"shifter", "shifter_id", "Comando da caixa", &OwnedCar::shifter_id, nullptr},
    {"gearset", "gearset_id", "Carretos", &OwnedCar::gearset_id, nullptr},
};
inline constexpr size_t kFirstMechSlots = 15;   // the ones that share codes knew at first
inline constexpr size_t kSecondMechSlots = 25;  // and in their second version

inline EngineKit OwnedCar::Kit() const {
    EngineKit k;
    k.fi_id = fi_id;
    for (const MechSlot& s : kMechSlots) {
        if (s.kit != nullptr) k.*s.kit = this->*s.car;
    }
    return k;
}

inline void OwnedCar::SetKit(const EngineKit& k) {
    fi_id = k.fi_id;
    for (const MechSlot& s : kMechSlots) {
        if (s.kit != nullptr) this->*s.car = k.*s.kit;
    }
}

struct RivalDef {
    std::string id;
    std::string name;
    std::string title;
    bool is_boss = false;
    std::string car_id;
    std::string car_name;         // of a one-off, empty = the name of the model
    std::string livery;           // LiveryDef::id, won by whoever beats this rival
    std::string engine_swap_id;
    std::string gearbox_id;
    float final_drive = 0.0f;     // 0 = whatever the gearbox brings
    int mech_stage = 1;
    std::string fi_id = "fi_stock";
    std::string nos_id = "nos_none";
    float boost_bar = 0.0f;
    RGBAColor paint_color{200, 40, 40, 255};
    PaintFinish paint_finish = PaintFinish::METALLIC;
    RGBAColor neon_color{0, 0, 0, 0};
    int rims_style = 0;
    int spoiler_style = 0;
    int exhaust_style = 0;
    int hood_style = 0;
    int front_bumper_style = 0;
    int bodykit = 0;
    int cash_bet = 1000;
    int cash_reward = 2000;
    float ai_skill = 0.80f;
};

// The bosses of the rolling starts, a ladder for each class (data/roll.json)
struct RollBossDef {
    RivalDef rival;
    float distance_m = 804.672f;
    float roll_kmh = 60.0f;
};

struct RollClassDef {
    std::string class_name;
    std::string name;
    std::string description;
    std::vector<std::string> places;  // ids of the roads they use
    bool night = false;             // and only after dark
    std::vector<RollBossDef> bosses;
};

struct CareerTierDef {
    int tier = 1;
    std::string name;
    std::string description;
    std::string class_name;       // the only class that may race here, empty = any car
    std::vector<RivalDef> rivals;
};

// One career per race distance, each with its own ladder of rivals
struct CareerDef {
    std::string id;
    std::string name;
    std::string description;
    float distance_m = 402.336f;
    int boss_after = 5;           // rivals to beat in a tier before its boss accepts a race
    std::vector<CareerTierDef> tiers;
    bool ByClass() const { return !tiers.empty() && !tiers.front().class_name.empty(); }
};

struct StarterDef {
    std::string car_id;
    std::string tagline;
    int money = 2500;
};

// Everything done to a car, kept to be put on another one of the same model
struct SavedSetup {
    std::string name;
    OwnedCar car;
};

// The best run of a car over a distance, kept to race against
struct GhostRun {
    OwnedCar car;                       // as it was that day
    float distance_m = 0.0f;
    float et_sec = 0.0f;
    RaceConditions conditions;          // where it was done. Without a place in the ones of old versions
    std::vector<float> position_m;      // 20 times a second since the car left the line
    std::vector<float> pitch_deg;
};

// Something to win once, for reaching a mark. What is counted has a name in PlayerSaveData::counters
struct TrophyDef {
    std::string id;
    std::string name;
    std::string text;
    std::string counter;
    int value = 1;
    bool at_most = false;               // reached from above: a reaction time
    int prize = 0;
};

// Something broken in a car that is bought as a wreck, and how many races the workshop needs for it
struct FaultDef {
    std::string id;
    std::string text;
    int races = 1;
    bool needs_boost = false;           // only cars with a turbo or a blower
};

// Best run of a class over a distance
struct ClassRecord {
    float et_sec = 0.0f;
    float speed_kmh = 0.0f;
    std::string car;
};

// Where the buttons of the race are on a touch screen: moved from their usual place and made larger or smaller
struct TouchSpot {
    float dx = 0.0f;
    float dy = 0.0f;
    float scale = 1.0f;
};
inline constexpr int kTouchButtons = 7;

// How loud each kind of sound is: 0 = silent, 1 = as it was made
struct SoundLevels {
    static constexpr float kMost = 1.5f;
    float master = 1.0f;
    float music = 1.0f;
    float engine = 1.0f;
    float pops = 1.0f;
    float gears = 1.0f;     // the whine of straight teeth and the thump of each change
    float turbo = 1.0f;     // whistle, blow-off valve and blower
    float tires = 1.0f;
    float world = 1.0f;     // wind, rain and the stands
    float effects = 1.0f;   // lights, horns and buttons
    bool gear_whine = true;
};

struct GameSettings {
    std::string pilot;              // how friends see this player in the online races
    std::string language;           // "" = show animated flag picker on first launch; "pt_pt","pt_br","en","es","fr","de"
    SoundLevels sound;
    bool vibration = true;
    bool chutes = true;             // the quickest classes carry a parachute
    bool manual_staging = false;    // creep into the beams instead of being taken there
    std::array<bool, 2> versus_kid{};        // two players: who is a small child
    std::array<TouchSpot, kTouchButtons> touch{};
    HudSettings hud;
};

// A wreck in the workshop: it joins the garage when enough races have been run
struct WorkshopCar {
    OwnedCar car;
    std::vector<std::string> faults;
    int races_left = 0;
    int races_total = 0;
};

struct PlayerSaveData {
    bool choosing_starter = false;  // new game: the first car has not been picked yet
    int64_t money = 2500;
    int64_t played_at = 0;          // when the last race started, in seconds since 1970
    int active_car_uid = 1;
    int next_uid = 2;
    std::map<std::string, int> career_tier;  // career id -> highest open tier
    int daily_done = 0;                         // day of the last daily challenge that was won
    std::string last_career = "class_quarter";  // the career page opens where it was left
    int total_wins = 0;
    int total_losses = 0;
    int pinkslips_won = 0;
    int pinkslips_lost = 0;
    HudStyle hud_style = HudStyle::PRO_DRAG;
    int garage_theme = 0;           // 0=Betão, 1=Oficina JDM Néon, 2=Hangar Pôr-do-Sol, 3=Estúdio Escuro
    bool traction_help = false;     // the driver aid that eases off the throttle when the tyres let go
    GameSettings settings;
    std::map<std::string, int> counters;        // what the trophies look at
    std::set<std::string> trophies;
    std::map<std::string, ClassRecord> records; // class and distance -> best run
    std::set<std::string> market_bought;        // used cars that are no longer for sale
    int bracket_round = 0;          // rounds won in a row in the handicap races
    int koth_best_streak = 0;       // Rei da Noite: best streak ever
    int koth_streak = 0;            // Rei da Noite: active streak
    int koth_pot = 0;               // Rei da Noite: active unbanked pot
    std::string nemesis_rival_id;   // rival that beat the player twice -> 2x rematch
    std::map<std::string, int> rival_losses;
    int online_respect = 0;         // garage respect stars received online
    std::set<std::string> defeated_rivals;
    std::set<std::string> liveries;             // the ones already won
    std::vector<LiveryDef> own_liveries;        // drawn and kept by the player
    std::vector<OwnedCar> garage;
    std::vector<WorkshopCar> workshop;          // not in the garage yet, so they cannot be raced, sold or lost
    std::vector<SavedSetup> setups;

    int UnlockedTier(const std::string& career_id) const {
        const auto it = career_tier.find(career_id);
        return it == career_tier.end() ? 1 : it->second;
    }
};

// Cam profile of the engines that have two: AUTO is the one the ECU would have chosen at that speed
enum class CamProfile : int { AUTO = 0, MILD = 1, HOT = 2 };

struct ComputedCarStats {
    float vtec_rpm = 0.0f;              // where this car changes to the hot cam, 0 = it has only one
    float total_weight_kg = 1300.0f;
    float peak_hp = 150.0f;
    float peak_hp_rpm = 6000.0f;
    float peak_torque_nm = 200.0f;
    float peak_torque_rpm = 4500.0f;
    float idle_rpm = 850.0f;
    float redline_rpm = 7000.0f;
    float max_rpm = 7300.0f;
    float max_safe_temp_c = 130.0f;
    float max_boost_bar = 0.0f;
    float shift_duration_sec = 0.19f;
    float base_tire_grip = 1.05f;
    float optimal_tire_temp_c = 70.0f;
    float brake_force_n = 12000.0f;
    float exhaust_bass = 0.0f;
    bool has_turbo = false;
    bool has_supercharger = false;

    float clutch_capacity_nm = 400.0f;
    float tire_tread_mult = 1.0f;
    float engine_inertia = 0.16f;       // kg*m2 at the crankshaft, flywheel included
    float traction_control = 0.0f;      // 0..1 share of wheelspin the ECU trims away
    float tire_slip_peak = 0.10f;       // slip ratio with the most grip
    float tire_slide_ratio = 0.78f;     // grip left once the tyre is fully spinning
    float tire_width_mm = 205.0f;
    float wet_grip = 0.86f;
    float shift_power_cut = 1.0f;
    float driveline_efficiency = 0.91f;
    bool torque_converter = false;
    bool transbrake = false;
    float stall_rpm = 2400.0f;          // engine speed the converter holds a full-throttle engine at
    float diff_gain = 0.0f;             // grip won by tying the driven wheels together
    float boost_heat_mult = 1.0f;
    float airflow_mult = 1.0f;
    bool diesel = false;
    float smoke = 0.0f;                 // 0..1 how much more fuel than air this Diesel can be given
    float crackle = 0.0f;              // 0..1 how much unburnt fuel goes off in the exhaust
    bool hard_cut = false;              // a remapped ECU stops the fuel at once on the limiter, and gives it back at once
    float gear_whine = 0.0f;            // 0..1 how much the straight-cut gears sing
    float drag_mult = 1.0f;
    float spool_mult = 1.0f;
    float spool_lag = 1.0f;
    float front_weight_shift = 0.0f;    // % moved to the front axle by a drivetrain conversion

    // Where the limiter is. A Diesel runs out of fuel a little past the redline
    float LimiterRpm() const { return diesel ? redline_rpm + 0.45f * (max_rpm - redline_rpm) : max_rpm; }
};

}  // namespace drag
