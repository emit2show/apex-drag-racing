// The gauges of the race. Each one is a housing, the dials or displays inside it, and the lights on top
#include "hud_gauges.h"
#include "hud_art.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

using namespace hud;

constexpr Color kWhite{240, 244, 250, 255};
constexpr Color kPale{168, 180, 200, 255};
constexpr Color kRed{255, 52, 40, 255};
constexpr Color kAmber{255, 172, 48, 255};
constexpr Color kGreen{64, 236, 110, 255};
constexpr Color kCyan{70, 214, 255, 255};
constexpr Color kDark{24, 27, 34, 255};

constexpr LightColors kSchemes[kLightColors] = {
    {"Verde: muda já", {{255, 214, 50, 255}, {255, 190, 36, 255}, {255, 150, 24, 255}}, {52, 246, 108, 255}, {255, 44, 38, 255}},
    {"Competição", {{52, 236, 96, 255}, {255, 208, 40, 255}, {255, 48, 40, 255}}, {60, 130, 255, 255}, {255, 40, 36, 255}},
    {"Gelo", {{200, 240, 255, 255}, {90, 220, 255, 255}, {60, 140, 255, 255}}, {255, 255, 255, 255}, {190, 80, 255, 255}},
    {"Fogo", {{255, 226, 90, 255}, {255, 150, 30, 255}, {255, 70, 24, 255}}, {255, 250, 235, 255}, {255, 30, 60, 255}},
    {"Néon", {{40, 232, 255, 255}, {160, 100, 255, 255}, {255, 70, 200, 255}}, {90, 255, 130, 255}, {255, 40, 70, 255}},
    {"Âmbar", {{255, 170, 40, 255}, {255, 170, 40, 255}, {255, 170, 40, 255}}, {255, 246, 224, 255}, {255, 56, 30, 255}}};

constexpr GaugeColor kInks[kInkColors] = {{"De origem", {0, 0, 0, 0}},      {"Branco", {244, 247, 252, 255}}, {"Creme", {255, 232, 184, 255}}, {"Âmbar", {255, 172, 48, 255}},  {"Laranja", {255, 116, 32, 255}}, {"Vermelho", {255, 56, 44, 255}},
                                          {"Rosa", {255, 88, 178, 255}},    {"Violeta", {176, 116, 255, 255}}, {"Azul", {84, 150, 255, 255}},  {"Ciano", {70, 220, 255, 255}},  {"Verde", {76, 240, 122, 255}},   {"Lima", {190, 250, 70, 255}}};
constexpr GaugeColor kFaces[kFaceColors] = {{"De origem", {0, 0, 0, 0}},       {"Preto", {22, 24, 29, 255}},     {"Carvão", {58, 62, 70, 255}},   {"Branco", {236, 240, 246, 255}}, {"Creme", {238, 224, 190, 255}},
                                            {"Azul-noite", {22, 42, 84, 255}}, {"Bordéu", {92, 18, 28, 255}},    {"Verde inglês", {16, 62, 44, 255}}, {"Amarelo", {250, 204, 40, 255}}, {"Violeta", {58, 28, 96, 255}}};

float Light(Color c) { return (0.30f * static_cast<float>(c.r) + 0.59f * static_cast<float>(c.g) + 0.11f * static_cast<float>(c.b)) / 255.0f; }

// One of the things worth watching besides the engine speed
struct Info {
    int key = 0;
    const char* name = "";
    const char* icon = "";
    float value = 0.0f, low = 0.0f, high = 100.0f;
    float danger = 1.0e6f;          // from here on it is trouble
    std::string text;
    Color color = kCyan;

    float Share() const { return std::clamp((value - low) / std::max(0.01f, high - low), 0.0f, 1.0f); }
};

// What every gauge needs to know, already worked out
struct Reading {
    float rpm = 0.0f, redline = 7000.0f, dial = 8000.0f;
    int thousands = 8;
    float kmh = 0.0f;
    std::string gear, speed;
    int stage = 0;                  // 0 wait, 1 change now, 2 too late
    float fill = 0.0f;              // how near the change is
    bool blink = false;
    std::vector<Info> infos;
    const LightColors* lights = nullptr;
    float reaction = 0.0f, sixty = 0.0f, clock = 0.0f;
    float green_rpm = 0.0f, launch = 0.0f;
    int grade = 0;
    bool nitro_on = false, staged = false, off = false;
    float pull = 0.0f;              // in G
    int tree = 0;                   // lights of the start, as in DragRaceSession

    float Turn(float rpm_at) const { return std::clamp(rpm_at / dial, 0.0f, 1.0f); }
    Color Lit(int i, int n, bool& on) const {
        const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        on = !off && (stage == 2 ? blink : (stage == 1 || fill >= at));
        return stage == 2 ? lights->late : (stage == 1 ? lights->now : lights->prepare[std::clamp(static_cast<int>(at * 3.0f), 0, 2)]);
    }
    Color Signal() const { return stage == 2 ? lights->late : lights->now; }
};

std::vector<Info> Watch(const VehicleSimState& st, const ComputedCarStats& stats) {
    std::vector<Info> out;
    if (st.nos_capacity_sec > 0.01f) {
        const float left = st.nos_shot ? st.nos_remaining_sec / st.nos_capacity_sec : (st.nos_bottles > 0 ? 1.0f : 0.0f);
        Info i{INFO_NITRO, "NITRO", "flame", left * 100.0f, 0.0f, 100.0f, 1.0e6f, "", st.nos_shot ? Color{255, 110, 220, 255} : kCyan};
        i.text = st.nos_shot ? TextFormat("%.1f s", st.nos_remaining_sec) : (st.nos_bottles > 1 ? TextFormat("%d cheias", st.nos_bottles) : (st.nos_bottles == 1 ? "cheia" : "vazia"));
        out.push_back(i);
    }
    if (stats.max_boost_bar > 0.05f) {
        const float full = std::max(1.0f, std::ceil(stats.max_boost_bar * 1.04f / 0.4f) * 0.4f);
        Info i{INFO_BOOST, "TURBO", "turbo", std::max(0.0f, st.current_boost_bar), 0.0f, full, stats.max_boost_bar * 1.06f, "", kCyan};
        i.text = TextFormat("%.2f bar", i.value);
        out.push_back(i);
    }
    {
        Info i{INFO_ENGINE, "MOTOR", "heat", st.engine_temp_c, 40.0f, std::ceil((stats.max_safe_temp_c + 15.0f) / 20.0f) * 20.0f, stats.max_safe_temp_c - 6.0f, "", kGreen};
        i.text = TextFormat("%.0f°C", i.value);
        if (i.value >= i.danger) i.color = kRed;
        else if (i.value >= i.danger - 12.0f) i.color = kAmber;
        out.push_back(i);
    }
    {
        Info i{INFO_TYRES, "PNEUS", "tyre", st.tire_temp_c, 0.0f, std::ceil((stats.optimal_tire_temp_c + 60.0f) / 20.0f) * 20.0f, stats.optimal_tire_temp_c + 40.0f, "", kGreen};
        i.text = TextFormat("%.0f°C", i.value);
        const float off = st.tire_temp_c - stats.optimal_tire_temp_c;
        i.color = std::abs(off) <= 14.0f ? kGreen : (off < 0.0f ? Color{84, 168, 255, 255} : kRed);
        out.push_back(i);
    }
    {
        const bool hot = st.clutch_temp_c > 200.0f;
        Info i{INFO_CLUTCH, "EMBR.", "clutch", st.clutch_health * 100.0f, 0.0f, 100.0f, 1.0e6f, "", hot || st.clutch_health < 0.25f ? kRed : (st.clutch_health < 0.5f ? kAmber : kGreen)};
        i.text = st.clutch_health <= 0.01f ? "queimada" : (hot ? "quente" : TextFormat("%.0f%%", i.value));
        out.push_back(i);
    }
    {
        const bool slides = st.tire_slip > stats.tire_slip_peak * 2.2f;
        Info i{INFO_GRIP, "ADERÊNCIA", "tyre", std::min(1.0f, st.grip_use) * 100.0f, 0.0f, 100.0f, 1.0e6f, "", slides ? kRed : kAmber};
        i.text = slides ? "a patinar" : TextFormat("%.0f%%", i.value);
        out.push_back(i);
    }
    return out;
}

// How many of those each gauge has room for
int Room(HudStyle style) {
    switch (style) {
        case HudStyle::TUNER: return 3;
        case HudStyle::HYPERCAR: return 3;
        case HudStyle::RACE_DASH:
        case HudStyle::NEO_TUNER:
        case HudStyle::LCD_DASH:
        case HudStyle::GLASS_JET:
        case HudStyle::GLASS_TUNER:
        case HudStyle::THERMAL:
        case HudStyle::ANGULAR:
        case HudStyle::RIBBON: return 4;
        case HudStyle::TRACK:
        case HudStyle::FLUID: return 3;
        case HudStyle::GLASS_DRAG: return 3;
        case HudStyle::EIGHTIES: return 0;
        default: return 2;
    }
}

Reading Read(HudStyle style, const GaugeInput& in) {
    const VehicleSimState& st = in.st;
    const ComputedCarStats& stats = in.stats;
    Reading r;
    r.thousands = std::clamp(static_cast<int>(std::ceil((stats.max_rpm + 200.0f) / 1000.0f)), 5, 13);
    r.dial = static_cast<float>(r.thousands) * 1000.0f;
    r.rpm = std::clamp(st.rpm, 0.0f, r.dial);
    r.redline = stats.redline_rpm;
    r.kmh = std::abs(st.speed_mps) * 3.6f;
    r.speed = TextFormat("%.0f", r.kmh);
    r.gear = st.gear == 0 ? "N" : std::to_string(st.gear);
    r.stage = st.rpm >= st.lights.red ? 2 : (st.rpm >= st.lights.green ? 1 : 0);
    const float from = std::min(st.lights.yellow, st.lights.green * 0.86f) * 0.92f;
    r.fill = std::clamp((st.rpm - from) / std::max(100.0f, st.lights.green - from), 0.0f, 1.0f);
    r.blink = std::fmod(static_cast<float>(GetTime()), 0.14f) < 0.085f;
    r.lights = &LightScheme(in.light_colors);
    r.infos = Watch(st, stats);
    r.infos.resize(std::min(r.infos.size(), static_cast<size_t>(Room(style))));
    r.reaction = st.telemetry.reaction_recorded ? st.telemetry.reaction_time_sec : 0.0f;
    r.sixty = st.telemetry.time_60ft_sec;
    r.clock = in.clock;
    r.green_rpm = st.lights.green;
    r.launch = in.launch_rpm;
    r.grade = st.shift_grade_timer > 0.0f ? st.shift_grade : 0;
    r.nitro_on = st.nitro_firing || st.nos_shot;
    r.staged = st.staged;
    r.off = st.engine_blown;
    r.pull = st.accel_filtered / 9.81f;
    r.tree = in.tree;
    return r;
}

// The colours of a gauge once the choices of the player are applied
struct Paint {
    Color ink, accent, face;
    bool own_ink, own_accent, own_face;
};

Paint Mixed(const HudColors& c, Color ink, Color accent, Color face, bool opaque_face) {
    Paint p{ink, accent, face, c.ink == 0, c.accent == 0, c.face == 0};
    if (!p.own_face) p.face = FaceColor(c.face).color;
    if (!p.own_accent) p.accent = InkColor(c.accent).color;
    if (!p.own_ink) p.ink = InkColor(c.ink).color;
    // Numbers that came with another face behind them have to be read on this one
    else if (opaque_face && !p.own_face) p.ink = Light(p.face) > 0.5f ? kDark : (Light(ink) < 0.5f ? kWhite : ink);
    return p;
}

std::string Seconds(float s, int decimals) { return s > 0.0f ? std::string(TextFormat(decimals == 3 ? "%.3f" : "%.2f", s)) : std::string("-.--"); }

const char* Verdict(int grade) { return grade == 3 ? "PERFEITA" : (grade == 2 ? "BOA" : (grade == 1 ? "CEDO" : (grade < 0 ? "TARDE" : "--"))); }

// ---- Pieces that several of them share --------------------------------------------------------------------------------------
struct DialLook {
    const char* font = "speed";
    float tall = 15.0f;             // of the numbers
    float inset = 24.0f;            // from the edge to the middle of the numbers
    float tick = 11.0f;
    int minor = 5;                  // marks for each thousand
    Color red = kRed;
};

void Marks(Vector2 c, float rad, float a0, float a1, int count, const DialLook& look, Color ink, float red_from, float glow) {
    const int total = count * look.minor;
    for (int i = 0; i <= total; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(total);
        const bool big = i % look.minor == 0;
        const bool half = look.minor % 2 == 0 && i % (look.minor / 2) == 0;
        const Color col = t >= red_from - 0.001f ? look.red : ink;
        const float d = a0 + (a1 - a0) * t;
        const float len = big ? look.tick : (half ? look.tick * 0.72f : look.tick * 0.5f);
        Line(Polar(c, d, rad - len), Polar(c, d, rad), big ? 2.5f : 1.0f, big ? col : Dim(col, 0.82f));
        if (!big) continue;
        const Vector2 p = Polar(c, d, rad - look.inset);
        Text(look.font, std::to_string(i / look.minor), p.x, p.y, count > 10 ? look.tall * 0.86f : look.tall, col, 0, glow);
    }
}

// The screen behind takes the colour that was chosen
void Backlight(Rectangle to, Color c) {
    BeginBlendMode(BLEND_ADDITIVE);
    Part("bloom", to, c);
    Part("bloom", to, Dim(c, 0.6f));
    EndBlendMode();
}

// Behind writing that has no housing of its own, to be read against any sky
void Shade(Rectangle to, float corner = 7.0f, float much = 0.58f) { Panel("round", to, corner, Dim(Color{8, 11, 17, 255}, much)); }

void Led(Vector2 at, float size, bool on, Color c) {
    Part(on ? "led" : "ledoff", at, size, on ? c : Scale(Mix(c, WHITE, 0.25f), 0.9f));
    if (on) Bloom(at, size * 1.35f, Dim(c, 0.62f));
}

// A small clock for one of the things to watch
void SmallClock(Vector2 c, float rad, const Info& i, const Paint& p, const char* face, const char* font, const char* hub, bool lit) {
    const bool pale = Light(p.face) > 0.5f;
    Part(face, c, rad * 2.0f + 2.0f, p.face);
    if (lit) Bloom(c, rad * 0.95f, Color{255, 170, 70, 34});
    constexpr float a0 = 140.0f, a1 = 400.0f;
    for (int k = 0; k <= 20; ++k) {
        const float t = static_cast<float>(k) / 20.0f;
        const bool big = k % 5 == 0;
        const bool bad = i.low + (i.high - i.low) * t >= i.danger - 0.001f;
        Line(Polar(c, a0 + (a1 - a0) * t, rad - (big ? 8.0f : 5.0f)), Polar(c, a0 + (a1 - a0) * t, rad - 2.0f), big ? 1.7f : 0.8f, bad ? kRed : p.ink);
        if (!big) continue;
        const float v = i.low + (i.high - i.low) * t;
        const Vector2 at = Polar(c, a0 + (a1 - a0) * t, rad - 15.0f);
        Text(font, i.high < 10.0f ? TextFormat("%.1f", v) : TextFormat("%.0f", v), at.x, at.y, 6.6f, bad ? kRed : p.ink);
    }
    Text("text", i.name, c.x, c.y - rad * 0.40f, 6.4f, p.ink);
    Text("text", i.text, c.x, c.y + rad * 0.74f, 7.6f, i.color.r == kRed.r && i.color.g == kRed.g ? kRed : (pale ? Scale(p.ink, 1.0f) : WHITE));
    Needle(c, a0 + (a1 - a0) * i.Share(), rad - 6.0f, 9.0f, 5.0f, p.accent);
    Part(hub, c, rad * 0.42f);
    Part("glass", c, rad * 2.0f);
}

// A bar that follows a curve, cell by cell
struct Curve {
    float x0, x1;                   // ends
    float y;                        // of the flat part
    float drop;                     // how much lower it starts
    float bend;                     // share of the length that climbs
    float arch;                     // and how much the middle rises, for the ones that are a bow

    Vector2 At(float t) const {
        const float s = bend > 0.0f ? std::max(0.0f, 1.0f - t / bend) : 0.0f;
        const float m = 2.0f * t - 1.0f;
        return Vector2{x0 + (x1 - x0) * t, y + drop * s * s + arch * m * m};
    }
    Vector2 Up(float t) const {
        const Vector2 a = At(t - 0.004f);
        const Vector2 b = At(t + 0.004f);
        const float len = std::max(0.001f, std::hypot(b.x - a.x, b.y - a.y));
        return Vector2{(b.y - a.y) / len, -(b.x - a.x) / len};
    }
    Vector2 Off(float t, float up) const {
        const Vector2 p = At(t);
        const Vector2 n = Up(t);
        return Vector2{p.x + n.x * up, p.y + n.y * up};
    }
};

template <class F>
void CurveBar(const Curve& curve, int cells, float gap, float r0, float r1, float slant, F&& color) {
    const float step = 1.0f / static_cast<float>(cells);
    for (int i = 0; i < cells; ++i) {
        const float t0 = step * (static_cast<float>(i) + gap * 0.5f);
        const float t1 = step * (static_cast<float>(i) + 1.0f - gap * 0.5f);
        const Color col = color(step * (static_cast<float>(i) + 0.5f));
        if (gap > 0.0f) Block(curve.Off(t0 + slant, r1), curve.Off(t0, r0), curve.Off(t1, r0), curve.Off(t1 + slant, r1), col);
        else Flat(curve.Off(t0, r1), curve.Off(t0, r0), curve.Off(t1, r0), curve.Off(t1, r1), col);
    }
}

void CurveNumbers(const Curve& curve, const Reading& r, float off, const char* font, float tall, Color ink, Color red, float glow) {
    for (int k = 0; k <= r.thousands; ++k) {
        const float t = static_cast<float>(k) / static_cast<float>(r.thousands);
        const Vector2 p = curve.Off(t, off);
        Text(font, std::to_string(k), p.x, p.y, tall, static_cast<float>(k) * 1000.0f >= r.redline - 50.0f ? red : ink, 0, glow);
    }
}

// Cool at the start, hot at the end
Color Heat(float t, float red, const Paint& p, Color a, Color b, Color c) {
    if (t >= red) return kRed;
    const float k = t / std::max(0.2f, red);
    if (!p.own_accent) return Mix(Scale(p.accent, 0.72f), p.accent, k);
    return k < 0.62f ? Mix(a, b, k / 0.62f) : Mix(b, c, (k - 0.62f) / 0.30f);
}

// Slanted box with its level inside
void Level(float x, float y, float w, float h, float share, Color a, Color b, Color edge) {
    const float s = h * 0.7f;
    const Vector2 box[4] = {{x + s, y}, {x + w, y}, {x + w - s, y + h}, {x, y + h}};
    const float k = std::clamp(share, 0.0f, 1.0f);
    constexpr int kCells = 14;
    for (int i = 0; i < kCells; ++i) {
        const float t0 = (static_cast<float>(i) + 0.10f) / static_cast<float>(kCells);
        const float t1 = (static_cast<float>(i) + 0.90f) / static_cast<float>(kCells);
        const float in = w - s - 4.0f;
        const bool on = t0 < k;
        const Color c = on ? Mix(a, b, t0) : Dim(edge, 0.16f);
        Block({x + s + 1.0f + in * t0, y + 2.0f}, {x + 2.6f + in * t0, y + h - 2.0f}, {x + 2.6f + in * t1, y + h - 2.0f}, {x + s + 1.0f + in * t1, y + 2.0f}, c);
    }
    Path(box, 4, true, 1.1f, edge);
}

// ---- 1 and 5. The clock of a drag car: a big one, two small ones and the lamp ------------------------------------------------
void DrawPods(const Reading& r, const Paint& p, bool old) {
    const Vector2 c{240.0f, 150.0f};
    const char* face = old ? "worn" : "carbon";
    const char* small_font = old ? "muscle" : "text";
    Part(face, c, 206.0f, p.face);
    const float a1 = old ? 405.0f : 360.0f;
    const float red = r.Turn(r.redline);
    const float now = 135.0f + (a1 - 135.0f) * r.Turn(r.rpm);
    if (old) {
        Bloom(c, 96.0f, Color{255, 166, 64, 58});
        Arc(c, 60.0f, 95.0f, 135.0f + (a1 - 135.0f) * r.Turn(r.green_rpm), 135.0f + (a1 - 135.0f) * red, Color{196, 30, 22, 90}, Color{226, 34, 24, 210});
    }
    Arc(c, 90.0f, 96.5f, 135.0f + (a1 - 135.0f) * red, a1, Color{205, 30, 24, 255});
    DialLook look;
    look.font = old ? "muscle" : "wide";
    look.tall = old ? 16.5f : 12.5f;
    look.inset = old ? 25.0f : 26.0f;
    look.minor = 10;
    look.tick = 13.0f;
    look.red = old ? Color{255, 96, 72, 255} : Color{255, 74, 58, 255};
    Marks(c, 97.0f, 135.0f, a1, r.thousands, look, p.ink, red, old ? 0.30f : 0.0f);
    Text("text", old ? "RPM x1000" : "RPM", c.x, c.y - 33.0f, 9.0f, p.ink);

    const std::string digits = r.speed;
    if (old) {
        // Drums that turn, lit from behind
        for (int i = 0; i < 3; ++i) {
            const Rectangle d{c.x - 37.0f + static_cast<float>(i) * 24.5f, c.y + 44.0f, 26.0f, 31.0f};
            Part("drum", d);
            const int at = static_cast<int>(digits.size()) - 3 + i;
            if (at >= 0) Text("muscle", digits.substr(static_cast<size_t>(at), 1), d.x + 13.0f, d.y + 15.5f, 16.0f, Color{44, 26, 8, 255});
        }
        Text("text", "km/h", c.x, c.y + 81.0f, 7.0f, p.ink);
        const Rectangle g{c.x + 28.0f, c.y + 9.0f, 27.0f, 32.0f};
        Part("drum", g, r.stage > 0 ? Color{255, 150, 120, 255} : WHITE);
        Text("muscle", r.gear, g.x + 13.5f, g.y + 16.0f, 17.0f, Color{44, 26, 8, 255});
    } else {
        Panel("window", Rectangle{c.x - 41.0f, c.y + 36.0f, 82.0f, 46.0f}, 12.0f);
        Text("speed", digits, c.x, c.y + 53.0f, 21.0f, kWhite, 0, 0.35f);
        Text("text", "km/h", c.x, c.y + 71.5f, 7.0f, kPale);
        Panel("window", Rectangle{c.x + 43.0f, c.y + 17.0f, 40.0f, 46.0f}, 12.0f);
        Text("speed", r.gear, c.x + 63.0f, c.y + 40.0f, 25.0f, r.stage > 0 ? r.Signal() : kWhite, 0, 0.45f);
    }
    Needle(c, now, 89.0f, 24.0f, 9.0f, p.accent);
    Part(old ? "chromehub" : "hub", c, old ? 34.0f : 40.0f);
    Part("glass", c, 204.0f);

    const Vector2 small[2] = {{62.0f, 208.0f}, {418.0f, 208.0f}};
    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) SmallClock(small[i], 38.5f, r.infos[i], p, face, small_font, old ? "chromehub" : "hub", old);
    Case(old ? "muscle" : "prodrag");

    // The lamp
    const Vector2 lamp{old ? 88.0f : 392.0f, 47.0f};
    const bool on = !r.off && (r.stage == 1 || (r.stage == 2 && r.blink));
    const Color glass = r.Signal();
    Part("lens", lamp, 58.0f, on ? Mix(glass, WHITE, 0.10f) : Scale(glass, 0.30f));
    if (!old) Part("dots", lamp, 57.0f, on ? Mix(glass, WHITE, 0.78f) : Dim(Scale(glass, 0.55f), 0.8f));
    Text("text", "SHIFT", lamp.x, lamp.y, 9.5f, on ? (Light(glass) > 0.85f ? kDark : WHITE) : Color{214, 200, 190, 190}, 0, on ? 0.6f : 0.0f);
    if (on) {
        Bloom(lamp, 78.0f, Dim(glass, 0.75f));
        Bloom(lamp, 34.0f, Dim(glass, 0.55f));
    }
    if (old) {
        Led(Vector2{362.0f, 246.0f}, 15.0f, r.nitro_on, Color{255, 60, 48, 255});
    } else {
        Shade(Rectangle{53.0f, 93.0f, 45.0f, 14.0f}, 5.0f);
        Shade(Rectangle{382.0f, 109.0f, 34.0f, 14.0f}, 5.0f);
        Led(Vector2{113.0f, 116.0f}, 14.0f, r.staged, kGreen);
        Text("text", "NA LINHA", 92.0f, 100.0f, 7.6f, r.staged ? kWhite : Dim(kPale, 0.75f), 1);
        Led(Vector2{367.0f, 116.0f}, 14.0f, r.nitro_on, Color{255, 90, 220, 255});
        Text("text", "NITRO", 388.0f, 116.0f, 7.6f, r.nitro_on ? kWhite : Dim(kPale, 0.75f), -1);
    }
}

// ---- 2. Modern sports car: a clock with a display inside, and two windows -----------------------------------------------------
void DrawPerformance(const Reading& r, const Paint& p) {
    const Vector2 c{240.0f, 152.0f};
    Part("face", c, 204.0f, p.face);
    const float red = r.Turn(r.redline);
    auto deg = [&](float t) { return 135.0f + 270.0f * t; };
    Arc(c, 86.0f, 97.0f, deg(red), 405.0f, Color{120, 14, 14, 255}, Color{226, 30, 26, 255});
    DialLook look;
    look.font = "wide";
    look.tall = 12.0f;
    look.inset = 25.0f;
    look.tick = 12.0f;
    look.red = Color{255, 92, 78, 255};
    Marks(c, 97.0f, 135.0f, 405.0f, r.thousands, look, p.ink, red, 0.0f);
    // A thin ring that fills up with the engine speed
    const float t = r.Turn(r.rpm);
    const Color low = p.own_accent ? Color{54, 150, 255, 255} : Scale(p.accent, 0.8f);
    Arc(c, 50.0f, 56.0f, 135.0f, 405.0f, Color{38, 44, 56, 255});
    for (int i = 0; i < 54; ++i) {
        const float at = (static_cast<float>(i) + 0.5f) / 54.0f;
        if (at > t) break;
        Arc(c, 50.0f, 56.0f, deg(at) - 1.9f, deg(at) + 1.9f, at >= red ? kRed : low);
    }
    Arc(c, 58.5f, 59.6f, 135.0f, 405.0f, Dim(p.ink, 0.35f));
    // The needle only shows outside the display
    Needle(Polar(c, deg(t), 46.0f), deg(t), 45.0f, 0.0f, 6.0f, r.stage == 2 ? kRed : (p.own_accent ? Color{255, 96, 34, 255} : p.accent));
    Panel("window", Rectangle{c.x - 24.0f, c.y - 43.0f, 48.0f, 46.0f}, 12.0f);
    Text("speed", r.gear, c.x, c.y - 20.0f, 27.0f, r.stage > 0 ? r.Signal() : kWhite, 0, 0.55f);
    Text("speed", r.speed, c.x, c.y + 17.0f, 21.0f, p.own_ink ? kWhite : p.ink, 0, 0.30f);
    Text("text", "km/h", c.x, c.y + 35.0f, 7.4f, kPale);
    Text("speed", TextFormat("%.0f", r.rpm), c.x, c.y + 66.0f, 12.0f, p.own_ink ? kWhite : p.ink);
    Text("text", "RPM", c.x, c.y + 80.0f, 7.0f, kPale);
    Part("glass", c, 202.0f);
    Case("performance");

    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) {
        // Bow of cells down the outer side of each window
        const Info& in = r.infos[i];
        const float side = i == 0 ? -1.0f : 1.0f;
        const Vector2 m{240.0f + side * 92.0f, 152.0f};
        constexpr int kCells = 16;
        for (int k = 0; k < kCells; ++k) {
            const float at = (static_cast<float>(k) + 0.5f) / static_cast<float>(kCells);
            const float d = side < 0.0f ? 212.0f - 64.0f * (1.0f - at) : -32.0f + 64.0f * (1.0f - at);
            const bool on = at <= in.Share() + 0.01f;
            const bool bad = in.low + (in.high - in.low) * at >= in.danger;
            Arc(m, 97.0f, 107.0f, d - 1.6f, d + 1.6f, on ? (bad ? kRed : in.color) : Color{44, 50, 62, 255});
        }
        Arc(m, 109.0f, 110.2f, side < 0.0f ? 148.0f : -32.0f, side < 0.0f ? 212.0f : 32.0f, Dim(kWhite, 0.55f));
        const float x = 240.0f + side * 146.0f;
        Part(in.icon, Vector2{x, 118.0f}, 23.0f, in.color);
        Text("text", in.name, x, 140.0f, 8.4f, kPale);
        Text("text", in.text, x, 157.0f, 11.0f, kWhite);
    }
    Text("text", "ARRANQUE", 116.0f, 230.0f, 7.0f, kPale);
    Text("text", TextFormat("%.0f RPM", r.launch), 116.0f, 242.0f, 8.6f, kWhite);
    Text("text", "PASSAGEM", 364.0f, 230.0f, 7.0f, kPale);
    Text("text", Verdict(r.grade), 364.0f, 242.0f, 8.6f, r.grade == 3 ? kGreen : (r.grade == 2 ? kAmber : (r.grade == 0 ? kWhite : kRed)));
    for (int i = 0; i < 14; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 14, on);
        const float d = 219.0f + 102.0f * static_cast<float>(i) / 13.0f;
        const Color shown = on ? col : Scale(Mix(col, Color{60, 64, 72, 255}, 0.55f), 0.42f);
        Arc(c, 123.5f, 134.5f, d - 3.0f, d + 3.0f, shown);
        if (on) {
            Arc(c, 127.0f, 131.0f, d - 1.8f, d + 1.8f, Mix(col, WHITE, 0.72f));
            Bloom(Polar(c, d, 129.0f), 17.0f, Dim(col, 0.55f));
        }
    }
}

// ---- 3. Display of a race car ----------------------------------------------------------------------------------------------------
void DrawRaceDash(const Reading& r, const Paint& p) {
    Case("race");
    if (!p.own_face) Panel("round", Rectangle{56.0f, 58.0f, 368.0f, 184.0f}, 8.0f, Dim(p.face, 0.55f));
    const Curve curve{66.0f, 412.0f, 82.0f, 32.0f, 0.34f, 0.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 56, 0.26f, -8.0f, 8.0f, 0.0f, [&](float at) {
        const Color on = Heat(at, red, p, Color{40, 200, 84, 255}, Color{120, 222, 60, 255}, Color{255, 190, 40, 255});
        return at <= t ? on : (at >= red ? Color{92, 24, 24, 255} : Color{46, 52, 63, 255});
    });
    for (int i = 0; i < 40; ++i) Line(curve.Off(static_cast<float>(i) / 40.0f, -11.0f), curve.Off(static_cast<float>(i + 1) / 40.0f, -11.0f), 1.0f, Dim(kWhite, 0.55f));
    CurveNumbers(curve, r, -19.0f, "text", 8.0f, p.ink, Color{255, 104, 92, 255}, 0.0f);
    Text("text", "RPM", 66.0f, 71.0f, 9.0f, p.ink, -1);

    Text("speed", r.speed, 288.0f, 137.0f, 38.0f, p.own_ink ? kWhite : p.ink, 1, 0.22f);
    Text("text", "km/h", 293.0f, 150.0f, 10.0f, kPale, -1);
    const Rectangle g{358.0f, 114.0f, 52.0f, 50.0f};
    Panel("round", g, 7.0f, r.stage > 0 ? r.Signal() : Color{92, 102, 122, 255});
    Panel("round", Rectangle{g.x + 1.6f, g.y + 1.6f, g.width - 3.2f, g.height - 3.2f}, 6.0f, r.stage > 0 ? Mix(r.Signal(), BLACK, 0.55f) : Color{20, 24, 32, 255});
    Text("speed", r.gear, g.x + 26.0f, g.y + 25.0f, 32.0f, kWhite, 0, 0.3f);
    // The stage of the change, next to the speed
    Text("text", "MUDA AOS", 68.0f, 146.0f, 7.4f, kPale, -1);
    Text("text", TextFormat("%.0f", r.green_rpm), 68.0f, 159.0f, 12.0f, p.ink, -1);

    Line({66.0f, 172.0f}, {414.0f, 172.0f}, 1.0f, Dim(kPale, 0.35f));
    const std::string row[3][2] = {{"REAÇÃO", Seconds(r.reaction, 3)}, {"60 PÉS", Seconds(r.sixty, 2)}, {"TEMPO", Seconds(r.clock, 2)}};
    for (int i = 0; i < 3; ++i) {
        const float x = 68.0f + 118.0f * static_cast<float>(i);
        const float w = Text("text", row[i][0], x, 185.0f, 8.4f, kPale, -1);
        Text("text", row[i][1], x + w + 7.0f, 185.0f, 10.5f, kWhite, -1);
    }
    Line({66.0f, 198.0f}, {414.0f, 198.0f}, 1.0f, Dim(kPale, 0.35f));
    for (size_t i = 0; i < r.infos.size(); ++i) {
        const Info& in = r.infos[i];
        const float x = 68.0f + 88.0f * static_cast<float>(i);
        Text("text", in.name, x, 211.0f, 8.0f, kPale, -1);
        Text("text", in.text, x + 78.0f, 211.0f, 9.0f, kWhite, 1);
        Bar({x, 222.0f, 78.0f, 7.0f}, Color{48, 54, 66, 255});
        if (in.Share() > 0.02f) Bar({x, 222.0f, 78.0f * in.Share(), 7.0f}, in.color);
    }
    Part("sheen", Rectangle{56.0f, 58.0f, 368.0f, 184.0f});
    for (int i = 0; i < 10; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 10, on);
        Led(Vector2{158.0f + 18.2f * static_cast<float>(i), 27.0f}, 15.0f, on, col);
    }
    Text("text", "SHIFT", 240.0f, 44.0f, 7.4f, r.stage > 0 ? kWhite : Dim(kPale, 0.7f));
    const bool left[4] = {r.staged, r.nitro_on, false, false};
    for (int i = 0; i < 4; ++i) {
        const float y = 76.0f + 21.0f * static_cast<float>(i);
        Led({38.0f, y}, 10.0f, left[i], i == 0 ? kGreen : Color{255, 90, 220, 255});
        const bool warm = i < static_cast<int>(r.infos.size()) && r.infos[static_cast<size_t>(i)].color.r == kRed.r && r.infos[static_cast<size_t>(i)].color.g == kRed.g;
        Led({442.0f, y}, 10.0f, warm && r.blink, kRed);
    }
}

// ---- 4. Glass cluster with neon edges -----------------------------------------------------------------------------------------------
void Chevrons(float cx, float cy, float reach, float h, float fill, Color on, Color edge) {
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 out[5] = {{cx + s * (reach - 12.0f), cy - h}, {cx + s * (reach + 6.0f), cy - h * 0.62f}, {cx + s * (reach + 20.0f), cy}, {cx + s * (reach + 6.0f), cy + h * 0.62f}, {cx + s * (reach - 12.0f), cy + h}};
        Path(out, 5, false, 1.6f, edge, 0.9f);
        for (int k = 0; k < 6; ++k) {
            const float a = (static_cast<float>(k) + 0.10f) / 6.0f * 2.0f - 1.0f;
            const float b = (static_cast<float>(k) + 0.90f) / 6.0f * 2.0f - 1.0f;
            auto x = [&](float v) { return cx + s * (reach + 10.0f - std::abs(v) * 14.0f); };
            const bool lit = 1.0f - (static_cast<float>(k) + 0.5f) / 6.0f <= fill;
            const Color c = lit ? on : Dim(on, 0.16f);
            Block({x(a), cy + a * h * 0.72f}, {x(a) - s * 11.0f, cy + a * h * 0.72f}, {x(b) - s * 11.0f, cy + b * h * 0.72f}, {x(b), cy + b * h * 0.72f}, c);
        }
    }
}

void DrawNeo(const Reading& r, const Paint& p) {
    Case("neo");
    if (!p.own_face) Backlight(Rectangle{20.0f, 24.0f, 440.0f, 226.0f}, p.face);
    const Color glow = p.own_ink ? Color{104, 214, 255, 255} : p.ink;
    const Curve curve{66.0f, 414.0f, 52.0f, 0.0f, 0.0f, 40.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 70, 0.30f, -8.0f, 8.0f, 0.0f, [&](float at) {
        const Color on = Heat(at, red, p, Color{48, 116, 255, 255}, Color{88, 228, 255, 255}, Color{255, 170, 60, 255});
        return at <= t ? on : (at >= red ? Color{104, 26, 28, 255} : Color{26, 44, 66, 255});
    });
    Bloom(curve.At(t), 26.0f, Dim(t >= red ? kRed : (p.own_accent ? kCyan : p.accent), 0.7f));
    for (int i = 0; i < 30; ++i) {
        const float a = static_cast<float>(i) / 30.0f;
        const float b = static_cast<float>(i + 1) / 30.0f;
        Line(curve.Off(a, 11.0f), curve.Off(b, 11.0f), 1.0f, Dim(glow, 0.8f));
        Line(curve.Off(a, -11.0f), curve.Off(b, -11.0f), 1.0f, Dim(glow, 0.45f));
    }
    CurveNumbers(curve, r, -20.0f, "speed", 9.0f, kWhite, Color{255, 110, 96, 255}, 0.4f);

    // Neon down both sides: it is the lights of the gear changes, all at once
    const Color side = r.stage > 0 ? (r.stage == 2 && !r.blink ? Scale(r.Signal(), 0.35f) : r.Signal()) : Mix(p.own_accent ? kAmber : p.accent, r.lights->prepare[2], r.fill * 0.5f);
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 edge[5] = {{240.0f + s * 186.0f, 72.0f}, {240.0f + s * 213.0f, 86.0f}, {240.0f + s * 216.0f, 118.0f}, {240.0f + s * 184.0f, 218.0f}, {240.0f + s * 134.0f, 240.0f}};
        Path(edge, 5, false, 3.0f, side, 1.0f);
    }
    const Color hot = r.stage > 0 ? r.Signal() : (p.own_accent ? kAmber : p.accent);
    Chevrons(240.0f, 146.0f, 48.0f, 46.0f, r.fill, hot, glow);
    Text("speed", r.gear, 240.0f, 137.0f, 44.0f, hot, 0, 0.9f);
    const Vector2 base[6] = {{200.0f, 186.0f}, {210.0f, 174.0f}, {270.0f, 174.0f}, {280.0f, 186.0f}, {290.0f, 238.0f}, {190.0f, 238.0f}};
    Path(base, 6, true, 1.2f, Dim(glow, 0.6f), 0.4f);
    Text("speed", r.speed, 240.0f, 203.0f, 25.0f, kWhite, 0, 0.45f);
    Text("text", "km/h", 240.0f, 226.0f, 8.0f, kPale);

    for (size_t i = 0; i < r.infos.size(); ++i) {
        const Info& in = r.infos[i];
        const bool left = i % 2 == 0;
        const float x = left ? 52.0f : 312.0f;
        const float y = i < 2 ? 126.0f : 170.0f;
        const float shift = i < 2 ? 0.0f : 16.0f;
        const float x0 = x + (left ? shift : 0.0f);
        const float w = 116.0f - shift;
        Part(in.icon, Vector2{x0 + 8.0f, y}, 16.0f, in.color);
        Text("text", in.name, x0 + 20.0f, y, 8.0f, kPale, -1);
        Text("text", in.text, x0 + w, y, 9.4f, kWhite, 1);
        Level(x0, y + 10.0f, w, 9.0f, in.Share(), Mix(in.color, Color{70, 110, 255, 255}, 0.35f), in.color, Dim(glow, 0.75f));
    }
    Text("text", "TEMPO", 128.0f, 212.0f, 7.4f, kPale, 1);
    Text("text", Seconds(r.clock, 2) + " s", 134.0f, 212.0f, 9.2f, kWhite, -1);
    Text("text", "MUDA AOS", 344.0f, 212.0f, 7.4f, kPale, 1);
    Text("text", TextFormat("%.0f", r.green_rpm), 350.0f, 212.0f, 9.2f, kWhite, -1);
}

// ---- 6. White clocks on carbon, from the tuned cars of the nineties ----------------------------------------------------------------------
void DrawTuner(const Reading& r, const Paint& p) {
    const Vector2 c{236.0f, 138.0f};
    const float red = r.Turn(r.redline);
    const float now = 135.0f + 225.0f * r.Turn(r.rpm);
    Part("face", c, 212.0f, p.face);
    const bool pale = Light(p.face) > 0.5f;
    // Blue light that leaks from the edge
    if (p.own_face) {
        Arc(c, 88.0f, 103.0f, 0.0f, 360.0f, Color{70, 140, 255, 30});
        Arc(c, 96.0f, 103.0f, 0.0f, 360.0f, Color{60, 130, 255, 70});
    }
    Arc(c, 90.0f, 98.0f, 135.0f + 225.0f * red, 360.0f, Color{226, 40, 34, pale ? static_cast<unsigned char>(210) : static_cast<unsigned char>(255)});
    DialLook look;
    look.font = "italic";
    look.tall = 15.5f;
    look.inset = 25.0f;
    look.minor = 10;
    look.tick = 13.0f;
    look.red = Color{214, 30, 26, 255};
    Marks(c, 99.0f, 135.0f, 360.0f, r.thousands, look, p.ink, red, 0.0f);
    Text("italic", "RPM", c.x + 47.0f, c.y + 17.0f, 8.5f, p.ink);
    const Rectangle w{c.x - 24.0f, c.y + 27.0f, 108.0f, 44.0f};
    Panel("window", w, 11.0f);
    const Color vfd = p.own_accent ? Color{92, 244, 255, 255} : p.accent;
    Text("seg", r.gear == "N" ? "-" : r.gear, w.x + 22.0f, w.y + 22.0f, 23.0f, r.stage > 0 ? r.Signal() : vfd, 0, 0.7f);
    Line({w.x + 38.0f, w.y + 9.0f}, {w.x + 38.0f, w.y + 35.0f}, 1.0f, Dim(vfd, 0.4f));
    Text("seg", r.speed, w.x + 98.0f, w.y + 19.0f, 18.0f, vfd, 1, 0.7f);
    Text("text", "km/h", w.x + 98.0f, w.y + 35.5f, 6.4f, Dim(vfd, 0.9f), 1);
    const float hold = 135.0f + 225.0f * r.Turn(r.green_rpm);
    Block(Polar(c, hold - 2.2f, 103.0f), Polar(c, hold, 90.0f), Polar(c, hold, 90.0f), Polar(c, hold + 2.2f, 103.0f), Color{20, 170, 74, 255});
    Bloom(Polar(c, now, 52.0f), 46.0f, Color{255, 40, 30, 46});
    Needle(c, now, 92.0f, 24.0f, 8.0f, p.own_accent ? Color{242, 34, 28, 255} : p.accent);
    Part("hub", c, 40.0f);
    Part("glass", c, 208.0f);
    const Vector2 small[3] = {{70.0f, 98.0f}, {74.0f, 200.0f}, {412.0f, 186.0f}};
    Paint q = p;
    if (p.own_accent) q.accent = Color{242, 34, 28, 255};
    for (size_t i = 0; i < r.infos.size(); ++i) SmallClock(small[i], 39.0f, r.infos[i], q, "face", "text", "hub", false);
    Case("tuner");
    const Vector2 lamps[4] = {{347.0f, 42.0f}, {361.0f, 60.0f}, {372.0f, 80.0f}, {380.0f, 102.0f}};
    for (int i = 0; i < 4; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 4, on);
        Led(lamps[i], 16.0f, on, col);
    }
    Led({348.0f, 245.0f}, 8.0f, r.staged, kGreen);
    Text("text", TextFormat("ARR. %.0f", r.launch), 358.0f, 245.0f, 7.0f, kWhite, -1);
}

// ---- 7. Drag dash with a pale liquid crystal ------------------------------------------------------------------------------------------------
void DrawLcd(const Reading& r, const Paint& p) {
    const Color back = p.face;
    const Color on = p.ink;
    const Color off = Dim(on, 0.13f);
    Panel("round", Rectangle{50.0f, 56.0f, 380.0f, 182.0f}, 6.0f, back);
    Bloom({240.0f, 140.0f}, 210.0f, Dim(Mix(back, WHITE, 0.4f), 0.22f));
    const Curve curve{70.0f, 330.0f, 78.0f, 34.0f, 0.42f, 0.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 60, 0.30f, -8.5f, 8.5f, 0.006f, [&](float at) { return at <= t ? (at >= red ? Color{196, 24, 20, 255} : (p.own_accent ? on : p.accent)) : off; });
    CurveNumbers(curve, r, -17.5f, "text", 8.0f, on, Color{190, 22, 18, 255}, 0.0f);
    Text("text", "RPM", 346.0f, 78.0f, 8.0f, on, -1);

    Text("seg", "888", 268.0f, 131.0f, 34.0f, off, 1);
    Text("seg", r.speed, 268.0f, 131.0f, 34.0f, on, 1);
    Text("text", "km/h", 273.0f, 144.0f, 8.6f, on, -1);
    const Rectangle g{206.0f, 160.0f, 48.0f, 62.0f};
    Panel("round", g, 6.0f, Dim(on, r.stage > 0 ? 0.95f : 0.55f));
    Panel("round", Rectangle{g.x + 1.6f, g.y + 1.6f, g.width - 3.2f, g.height - 3.2f}, 5.0f, r.stage > 0 && (r.stage == 1 || r.blink) ? on : back);
    Text("seg", r.gear == "N" ? "-" : r.gear, 230.0f, 191.0f, 42.0f, r.stage > 0 && (r.stage == 1 || r.blink) ? back : on);

    const std::string rows[4][2] = {{"REAÇÃO", Seconds(r.reaction, 3)}, {"60 PÉS", Seconds(r.sixty, 2)}, {"TEMPO", Seconds(r.clock, 2)}, {"MUDA", TextFormat("%.0f", r.green_rpm)}};
    for (int i = 0; i < 4; ++i) {
        const float y = 164.0f + 16.0f * static_cast<float>(i);
        Text("text", rows[i][0], 70.0f, y, 8.0f, on, -1);
        Text("text", rows[i][1], 190.0f, y, 9.6f, on, 1);
        if (i < 3) Line({66.0f, y + 8.0f}, {194.0f, y + 8.0f}, 0.8f, Dim(on, 0.35f));
    }
    Panel("round", Rectangle{66.0f, 155.0f, 104.0f, 1.0f}, 0.4f, Dim(on, 0.35f));
    for (size_t i = 0; i < r.infos.size(); ++i) {
        const Info& in = r.infos[i];
        const Rectangle b{304.0f, 104.0f + 31.0f * static_cast<float>(i), 112.0f, 27.0f};
        const bool bad = in.color.r == kRed.r && in.color.g == kRed.g;
        Panel("round", b, 5.0f, Dim(on, 0.55f));
        Panel("round", Rectangle{b.x + 1.2f, b.y + 1.2f, b.width - 2.4f, b.height - 2.4f}, 4.4f, bad && r.blink ? on : back);
        const Color ink = bad && r.blink ? back : on;
        Text("text", in.name, b.x + 7.0f, b.y + 10.0f, 7.8f, ink, -1);
        Text("text", in.text, b.x + b.width - 7.0f, b.y + 10.0f, 9.4f, ink, 1);
        Bar({b.x + 7.0f, b.y + 19.0f, (b.width - 14.0f) * std::max(0.01f, in.Share()), 3.4f}, ink);
    }
    Part("sheen", Rectangle{57.0f, 62.0f, 366.0f, 169.0f}, Color{255, 255, 255, 255});
    Case("lcd");
    for (int i = 0; i < 9; ++i) {
        bool lit = false;
        const Color col = r.Lit(i, 9, lit);
        Led(Vector2{172.0f + 17.0f * static_cast<float>(i), 27.0f}, 15.5f, lit, col);
    }
}

// ---- 8. Hypercar ------------------------------------------------------------------------------------------------------------------------------
void DrawHyper(const Reading& r, const Paint& p) {
    Case("hyper");
    if (!p.own_face) Backlight(Rectangle{28.0f, 44.0f, 424.0f, 200.0f}, p.face);
    const Color glow = p.own_accent ? Color{84, 224, 255, 255} : p.accent;
    const Curve curve{84.0f, 396.0f, 70.0f, 26.0f, 0.24f, 0.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 40, 0.10f, -9.0f, 7.0f, 0.008f, [&](float at) {
        const Color on = Heat(at, red, p, Color{40, 190, 236, 255}, Color{108, 236, 255, 255}, Color{255, 150, 40, 255});
        return at <= t ? on : (at >= red ? Color{92, 22, 18, 255} : Color{22, 34, 44, 255});
    });
    Bloom(curve.At(t), 24.0f, Dim(t >= red ? kRed : glow, 0.7f));
    for (int i = 0; i < 36; ++i) Line(curve.Off(static_cast<float>(i) / 36.0f, 10.0f), curve.Off(static_cast<float>(i + 1) / 36.0f, 10.0f), 0.9f, Dim(kWhite, 0.55f));
    for (int k = 0; k <= r.thousands; ++k) Line(curve.Off(static_cast<float>(k) / static_cast<float>(r.thousands), -11.0f), curve.Off(static_cast<float>(k) / static_cast<float>(r.thousands), 10.0f), 1.0f, Dim(kWhite, 0.7f));
    CurveNumbers(curve, r, -19.0f, "speed", 8.6f, p.ink, Color{255, 100, 76, 255}, 0.35f);

    // Two arcs hold the speed: the gear in the left one, what is left of the engine in the right one
    const Vector2 c{240.0f, 152.0f};
    Arc(c, 66.0f, 72.0f, 142.0f, 218.0f, Color{24, 40, 52, 255});
    Arc(c, 66.0f, 72.0f, 142.0f, 142.0f + 76.0f * t, glow);
    Arc(c, 74.0f, 75.4f, 140.0f, 220.0f, kWhite);
    Arc(c, 66.0f, 72.0f, -38.0f, 38.0f, Color{52, 24, 18, 255});
    Arc(c, 66.0f, 72.0f, 38.0f - 76.0f * r.fill, 38.0f, r.stage > 0 ? r.Signal() : Color{255, 118, 36, 255});
    Arc(c, 74.0f, 75.4f, -40.0f, 40.0f, kWhite);
    Bloom(Polar(c, 180.0f, 66.0f), 34.0f, Dim(glow, 0.30f));
    Text("speed", r.gear, 189.0f, 152.0f, 25.0f, r.stage > 0 ? r.Signal() : p.ink, 0, 0.6f);
    Text("speed", r.speed, 252.0f, 147.0f, 34.0f, p.own_ink ? kWhite : p.ink, 0, 0.30f);
    Text("text", "km/h", 252.0f, 174.0f, 8.4f, kPale);
    const Vector2 sign[4] = {{204.0f, 194.0f}, {276.0f, 194.0f}, {290.0f, 216.0f}, {190.0f, 216.0f}};
    const bool now = r.stage == 1 || (r.stage == 2 && r.blink);
    Block(sign[0], sign[3], sign[2], sign[1], now ? Dim(Scale(r.Signal(), 0.55f), 0.9f) : Color{28, 34, 42, 190});
    Path(sign, 4, true, 1.2f, now ? r.Signal() : Color{70, 80, 96, 255}, now ? 0.9f : 0.0f);
    Text("text", r.stage == 2 ? "TARDE!" : "SOBE!", 240.0f, 205.5f, 10.0f, now ? WHITE : Color{96, 106, 124, 255}, 0, now ? 0.6f : 0.0f);

    const std::string rows[3][2] = {{"TEMPO", Seconds(r.clock, 2) + " s"}, {"60 PÉS", Seconds(r.sixty, 2) + " s"}, {"REAÇÃO", Seconds(r.reaction, 3) + " s"}};
    for (int i = 0; i < 3; ++i) {
        constexpr float x = 62.0f;
        const float y = 124.0f + 33.0f * static_cast<float>(i);
        Text("text", rows[i][0], x, y, 7.4f, kPale, -1);
        Text("text", rows[i][1], x, y + 12.5f, 10.2f, kWhite, -1);
        if (i < 2) Line({x, y + 22.0f}, {x + 82.0f, y + 22.0f}, 0.8f, Dim(kPale, 0.3f));
    }
    for (size_t i = 0; i < r.infos.size(); ++i) {
        const Info& in = r.infos[i];
        const float y = 124.0f + 33.0f * static_cast<float>(i);
        const float x = 326.0f;
        Part(in.icon, Vector2{x + 9.0f, y + 6.0f}, 21.0f, in.color);
        Text("text", in.name, x + 24.0f, y, 7.4f, kPale, -1);
        Text("text", in.text, x + 104.0f, y, 8.4f, kWhite, 1);
        Bar({x + 24.0f, y + 9.0f, 80.0f, 5.0f}, Color{36, 46, 58, 255});
        if (in.Share() > 0.02f) Bar({x + 24.0f, y + 9.0f, 80.0f * in.Share(), 5.0f}, in.color);
    }
    // Light down both edges
    for (int i = 0; i < 12; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 12, on);
        const float a = (static_cast<float>(i) + 0.10f) / 12.0f;
        const float b = (static_cast<float>(i) + 0.86f) / 12.0f;
        for (const float s : {-1.0f, 1.0f}) {
            auto edge = [&](float v, float in_by) {
                const float y = 206.0f - 104.0f * v;
                const float k = (y - 146.0f) / 60.0f;
                return Vector2{240.0f + s * (208.0f - 11.0f * k * k - in_by), y};
            };
            Block(edge(b, 0.0f), edge(a, 0.0f), edge(a, 6.0f), edge(b, 6.0f), on ? col : Color{34, 40, 50, 255});
            if (on) Bloom(edge((a + b) * 0.5f, 3.0f), 13.0f, Dim(col, 0.45f));
        }
    }
}

// ---- 9 to 12. Projected: only light, on a glass that is hardly there ----------------------------------------------------------------------------
void Pane(const Paint& p) {
    Shade(Rectangle{14.0f, 6.0f, 452.0f, 258.0f}, 24.0f, 0.30f);
    Part("pane", Rectangle{0.0f, 0.0f, kWidth, kHeight}, Dim(p.face, 0.85f));
}

void GlassRow(const Info& in, float x, float y, float w, Color ink, bool right) {
    const float x0 = right ? x - w : x;
    Text("text", in.name, x0, y, 8.0f, ink, -1, 0.5f);
    Text("text", in.text, x0 + w, y, 9.0f, in.color.r == kRed.r && in.color.g == kRed.g ? kRed : kWhite, 1, 0.5f);
    Level(x0, y + 9.0f, w, 8.0f, in.Share(), Mix(in.color, ink, 0.4f), in.color, Dim(ink, 0.85f));
}

void DrawGlassDrag(const Reading& r, const Paint& p) {
    Pane(p);
    const Vector2 c{240.0f, 148.0f};
    const Color ink = p.ink;
    const float red = r.Turn(r.redline);
    const float t = r.Turn(r.rpm);
    auto deg = [&](float v) { return 145.0f + 250.0f * v; };
    Arc(c, 84.0f, 100.0f, 145.0f, 395.0f, Dim(ink, 0.10f));
    Arc(c, 97.0f, 98.6f, 145.0f, deg(red), ink);
    Arc(c, 97.0f, 98.6f, deg(red), 395.0f, kRed);
    Arc(c, 95.0f, 101.5f, 145.0f, 395.0f, Dim(ink, 0.16f));
    Arc(c, 82.0f, 95.0f, 145.0f, deg(std::min(t, red)), Dim(ink, 0.05f), Dim(ink, 0.45f));
    if (t > red) Arc(c, 82.0f, 95.0f, deg(red), deg(t), Dim(kRed, 0.5f));
    DialLook look;
    look.tall = 10.5f;
    look.inset = 24.0f;
    look.tick = 9.0f;
    look.red = Color{255, 96, 70, 255};
    Marks(c, 96.0f, 145.0f, 395.0f, r.thousands, look, Mix(ink, WHITE, 0.55f), red, 0.7f);
    Arc(c, 47.0f, 48.2f, 145.0f, 395.0f, Dim(ink, 0.75f));
    Arc(c, 45.0f, 50.0f, 145.0f, 395.0f, Dim(ink, 0.12f));
    const Color hot = r.stage > 0 ? r.Signal() : p.accent;
    Line(Polar(c, deg(t), 47.0f), Polar(c, deg(t), 86.0f), 3.2f, hot);
    Bloom(Polar(c, deg(t), 66.0f), 30.0f, Dim(hot, 0.55f));
    Text("speed", r.gear, c.x, c.y - 9.0f, 42.0f, hot, 0, 0.95f);
    Text("speed", r.speed, c.x, c.y + 60.0f, 27.0f, Mix(ink, WHITE, 0.6f), 0, 0.9f);
    Text("text", "km/h", c.x, c.y + 83.0f, 8.0f, ink, 0, 0.5f);
    // The strip on top
    const Vector2 frame[8] = {{34.0f, 52.0f}, {128.0f, 40.0f}, {142.0f, 15.0f}, {338.0f, 15.0f}, {352.0f, 40.0f}, {446.0f, 52.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    Path(frame, 6, false, 1.2f, Dim(ink, 0.8f), 0.6f);
    for (int i = 0; i < 14; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 14, on);
        const float x = 148.0f + 13.2f * static_cast<float>(i);
        Block({x + 2.0f, 19.0f}, {x, 29.0f}, {x + 11.0f, 29.0f}, {x + 13.0f, 19.0f}, on ? col : Dim(ink, 0.18f));
        if (on) Bloom({x + 6.0f, 24.0f}, 15.0f, Dim(col, 0.45f));
    }
    if (r.stage > 0 && (r.stage == 1 || r.blink)) {
        Text("text", r.stage == 2 ? "TARDE!" : "SOBE!", 240.0f, 38.0f, 9.0f, r.Signal(), 0, 0.9f);
        Part("warn", Vector2{211.0f, 37.0f}, 13.0f, r.Signal());
        Part("warn", Vector2{269.0f, 37.0f}, 13.0f, r.Signal());
    }
    for (const float s : {-1.0f, 1.0f}) {
        const float a0 = s < 0.0f ? 152.0f : -28.0f;
        Arc(c, 107.0f, 110.0f, a0, a0 + 56.0f, s < 0.0f ? ink : p.accent, s < 0.0f ? ink : kAmber);
        Arc(c, 104.0f, 114.0f, a0, a0 + 56.0f, Dim(s < 0.0f ? ink : p.accent, 0.18f));
    }
    const std::string rows[3][2] = {{"60 PÉS ", Seconds(r.sixty, 2) + "s"}, {"TEMPO ", Seconds(r.clock, 2) + "s"}, {"REAÇÃO ", Seconds(r.reaction, 3) + "s"}};
    for (int i = 0; i < 3; ++i) {
        const float y = 120.0f + 24.0f * static_cast<float>(i);
        const float w = Text("text", rows[i][1], 120.0f, y, 9.0f, kWhite, 1, 0.5f);
        Text("text", rows[i][0], 120.0f - w, y, 8.0f, ink, 1, 0.5f);
    }
    for (size_t i = 0; i < r.infos.size(); ++i) GlassRow(r.infos[i], 360.0f, 110.0f + 31.0f * static_cast<float>(i), 100.0f, ink, false);
}

void DrawGlassJet(const Reading& r, const Paint& p) {
    Pane(p);
    const Color ink = p.ink;
    const Color hot = r.stage > 0 ? r.Signal() : p.accent;
    // Lights in three groups
    for (int g = 0; g < 3; ++g) {
        const float x = 138.0f + 69.0f * static_cast<float>(g);
        Frame(Rectangle{x, 13.0f, 66.0f, 17.0f}, 1.1f, Dim(ink, 0.8f));
        for (int i = 0; i < 5; ++i) {
            bool on = false;
            const Color col = r.Lit(g * 5 + i, 15, on);
            const Vector2 at{x + 9.0f + 12.0f * static_cast<float>(i), 21.5f};
            Part("disc", at, 7.4f, on ? col : Dim(ink, 0.22f));
            if (on) Bloom(at, 11.0f, Dim(col, 0.6f));
        }
    }
    const char* const names[3] = {"ESPERA", "PREPARA", "SOBE"};
    for (int g = 0; g < 3; ++g) {
        const bool here = r.stage > 0 ? g == 2 : (g == (r.fill > 0.02f ? 1 : 0));
        Text("text", names[g], 171.0f + 69.0f * static_cast<float>(g), 39.0f, 7.4f, here ? hot : Dim(ink, 0.6f), 0, here ? 0.6f : 0.0f);
    }
    // Two columns: engine speed, and the first thing to watch
    auto column = [&](float x, float side, const char* name, float share, float red, int marks, const std::string& top, Color col) {
        constexpr float y0 = 60.0f, h = 118.0f;
        Frame(Rectangle{x - 11.0f, y0 - 3.0f, 22.0f, h + 6.0f}, 1.1f, Dim(ink, 0.8f));
        constexpr int kCells = 20;
        for (int i = 0; i < kCells; ++i) {
            const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(kCells);
            const float y = y0 + h * (1.0f - (static_cast<float>(i) + 1.0f) / static_cast<float>(kCells));
            Bar({x - 8.0f, y + 0.8f, 16.0f, h / static_cast<float>(kCells) - 1.8f}, at <= share ? (at >= red ? kRed : col) : Dim(ink, 0.14f));
        }
        Line({x + side * 16.0f, y0}, {x + side * 16.0f, y0 + h}, 1.0f, Dim(ink, 0.8f));
        for (int i = 0; i <= marks; ++i) {
            const float y = y0 + h * (1.0f - static_cast<float>(i) / static_cast<float>(marks));
            Line({x + side * 16.0f, y}, {x + side * 20.0f, y}, 1.0f, ink);
            if (side > 0.0f && (marks <= 9 || i % 2 == 0)) Text("text", std::to_string(i), x + 29.0f, y, 7.2f, ink, 0, 0.4f);
        }
        const float y = y0 + h * (1.0f - std::clamp(share, 0.0f, 1.0f));
        Block({x + side * 22.0f, y}, {x + side * 27.0f, y - 4.0f}, {x + side * 27.0f, y + 4.0f}, {x + side * 22.0f, y}, hot);
        Text("text", name, x, y0 + h + 14.0f, 8.0f, ink, 0, 0.4f);
        Text("text", top, x, y0 - 12.0f, 8.4f, kWhite, 0, 0.5f);
    };
    column(46.0f, 1.0f, "RPM", r.Turn(r.rpm), r.Turn(r.redline), r.thousands, TextFormat("%.0f", r.rpm), p.own_accent ? kAmber : p.accent);
    if (!r.infos.empty()) column(434.0f, -1.0f, r.infos[0].name, r.infos[0].Share(), 2.0f, 10, r.infos[0].text, r.infos[0].color.r == kRed.r ? r.infos[0].color : (p.own_accent ? kAmber : p.accent));

    // Horizon and heading marks round the gear
    const Vector2 c{240.0f, 122.0f};
    for (int i = -6; i <= 6; ++i) Line(Polar(c, -90.0f + static_cast<float>(i) * 9.0f, i % 3 == 0 ? 62.0f : 66.0f), Polar(c, -90.0f + static_cast<float>(i) * 9.0f, 71.0f), i % 3 == 0 ? 1.8f : 1.1f, ink);
    for (const float s : {-1.0f, 1.0f}) {
        Line({c.x + s * 44.0f, c.y + 6.0f}, {c.x + s * 92.0f, c.y + 6.0f}, 1.4f, ink);
        Line({c.x + s * 98.0f, c.y + 6.0f}, {c.x + s * 118.0f, c.y + 6.0f}, 1.4f, Dim(ink, 0.6f));
        Line({c.x + s * 44.0f, c.y + 6.0f}, {c.x + s * 44.0f, c.y + 14.0f}, 1.4f, ink);
        for (const float y : {-26.0f, 38.0f}) {
            Line({c.x + s * 56.0f, c.y + y}, {c.x + s * 78.0f, c.y + y}, 1.2f, Dim(ink, 0.8f));
            Text("text", y < 0.0f ? "10" : "-10", c.x + s * 90.0f, c.y + y, 7.2f, Dim(ink, 0.9f));
        }
    }
    Text("speed", r.gear, c.x, c.y - 21.0f, 41.0f, r.stage > 0 ? r.Signal() : ink, 0, 0.95f);
    Text("speed", r.speed, c.x, c.y + 30.0f, 26.0f, Mix(ink, WHITE, 0.35f), 0, 0.9f);
    Text("text", "KM/H", c.x, c.y + 52.0f, 8.0f, ink, 0, 0.5f);
    Part("reticle", Vector2{240.0f, 217.0f}, 74.0f, ink);
    Bloom({240.0f, 217.0f}, 12.0f, Dim(p.accent, 0.8f));
    auto card = [&](float x, const std::vector<std::pair<std::string, std::string>>& rows) {
        const Rectangle b{x, 202.0f, 116.0f, 54.0f};
        Panel("round", b, 5.0f, Dim(ink, 0.10f));
        Frame(b, 1.0f, Dim(ink, 0.75f));
        for (size_t i = 0; i < rows.size(); ++i) {
            const float y = b.y + 11.0f + 16.0f * static_cast<float>(i);
            Text("text", rows[i].first, b.x + 7.0f, y, 7.8f, ink, -1, 0.4f);
            Text("text", rows[i].second, b.x + b.width - 7.0f, y, 8.6f, p.own_accent ? Color{255, 214, 110, 255} : p.accent, 1, 0.4f);
        }
    };
    card(74.0f, {{"REAÇÃO", Seconds(r.reaction, 3)}, {"60 PÉS", Seconds(r.sixty, 2)}, {"TEMPO", Seconds(r.clock, 2)}});
    std::vector<std::pair<std::string, std::string>> rest;
    for (size_t i = 1; i < r.infos.size(); ++i) rest.emplace_back(r.infos[i].name, r.infos[i].text);
    card(290.0f, rest);
}

void DrawGlassTuner(const Reading& r, const Paint& p) {
    Pane(p);
    const Color ink = p.ink;
    const Color hot = r.stage > 0 ? r.Signal() : p.accent;
    const Curve curve{92.0f, 392.0f, 42.0f, 66.0f, 0.46f, 0.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 32, 0.08f, -9.0f, 9.0f, 0.012f, [&](float at) {
        if (at > t) return at >= red ? Dim(kRed, 0.30f) : Dim(ink, 0.15f);
        if (at >= red) return kRed;
        return p.own_accent ? Mix(ink, Color{92, 232, 255, 255}, at / std::max(0.2f, red) * 1.3f) : Mix(ink, p.accent, at);
    });
    for (int i = 0; i < 40; ++i) {
        const float a = static_cast<float>(i) / 40.0f;
        const Color c = a >= red ? kRed : ink;
        Line(curve.Off(a + 0.010f, 12.0f), curve.Off(a + 0.036f, 12.0f), 1.2f, c);
        Line(curve.Off(a, -12.0f), curve.Off(a + 0.026f, -12.0f), 1.2f, Dim(c, 0.85f));
    }
    CurveNumbers(curve, r, 21.0f, "speed", 9.4f, kWhite, Color{255, 116, 90, 255}, 0.7f);
    Line(curve.Off(t, -14.0f), curve.Off(t + 0.012f, 15.0f), 3.0f, hot);
    Bloom(curve.At(t), 28.0f, Dim(hot, 0.75f));

    Text("speed", r.speed, 246.0f, 118.0f, 45.0f, Mix(ink, WHITE, 0.72f), 0, 0.95f);
    Text("text", "km/h", 246.0f, 151.0f, 9.0f, Mix(ink, WHITE, 0.3f), 0, 0.5f);
    const Vector2 g[4] = {{318.0f, 84.0f}, {374.0f, 84.0f}, {360.0f, 150.0f}, {304.0f, 150.0f}};
    Path(g, 4, true, 1.8f, hot, 1.0f);
    Text("speed", r.gear, 340.0f, 112.0f, 36.0f, Mix(hot, WHITE, 0.45f), 0, 0.95f);
    for (int i = 0; i < 7; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 7, on);
        const float x = 311.0f + 7.2f * static_cast<float>(i);
        Block({x + 1.6f, 138.0f}, {x, 145.0f}, {x + 5.6f, 145.0f}, {x + 7.2f, 138.0f}, on ? col : Dim(ink, 0.2f));
    }
    Text("text", r.stage == 2 ? "TARDE" : (r.stage == 1 ? "SOBE!" : "ESPERA"), 330.0f, 160.0f, 7.6f, hot, 0, 0.6f);

    // Open frames on the sides
    const Vector2 left[6] = {{92.0f, 134.0f}, {34.0f, 134.0f}, {22.0f, 146.0f}, {22.0f, 214.0f}, {34.0f, 226.0f}, {148.0f, 226.0f}};
    Path(left, 6, false, 1.4f, ink, 0.9f);
    Vector2 right[6];
    for (int i = 0; i < 6; ++i) right[i] = Vector2{480.0f - left[i].x, left[i].y};
    Path(right, 6, false, 1.4f, ink, 0.9f);
    const std::string rows[3][2] = {{"TEMPO", Seconds(r.clock, 2) + " s"}, {"60 PÉS", Seconds(r.sixty, 2) + " s"}, {"REAÇÃO", Seconds(r.reaction, 3) + " s"}};
    for (int i = 0; i < 3; ++i) {
        const float y = 156.0f + 24.0f * static_cast<float>(i);
        Text("text", rows[i][0], 32.0f, y, 8.0f, Mix(ink, WHITE, 0.35f), -1, 0.4f);
        Text("text", rows[i][1], 132.0f, y, 9.4f, kWhite, 1, 0.5f);
    }
    for (size_t i = 1; i < r.infos.size(); ++i) {
        const Info& in = r.infos[i];
        const float y = 156.0f + 24.0f * static_cast<float>(i - 1);
        Text("text", in.name, 370.0f, y, 8.0f, Mix(ink, WHITE, 0.35f), -1, 0.4f);
        Text("text", in.text, 450.0f, y, 9.0f, in.color.r == kRed.r && in.color.g == kRed.g ? kRed : kWhite, 1, 0.5f);
    }
    if (!r.infos.empty()) {
        const Info& in = r.infos[0];
        Part(in.icon, Vector2{166.0f, 222.0f}, 22.0f, in.color);
        Text("text", in.name, 182.0f, 208.0f, 8.4f, Mix(ink, WHITE, 0.4f), -1, 0.5f);
        Text("text", in.text, 318.0f, 208.0f, 8.8f, kWhite, 1, 0.5f);
        Level(180.0f, 217.0f, 140.0f, 11.0f, in.Share(), ink, in.color, Dim(Mix(ink, WHITE, 0.3f), 0.9f));
    }
}

void DrawGlassMinimal(const Reading& r, const Paint& p) {
    Pane(p);
    const Color ink = p.ink;
    const Color hot = r.stage > 0 ? r.Signal() : p.accent;
    const Curve curve{74.0f, 412.0f, 46.0f, 50.0f, 0.36f, 0.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 30, 0.07f, -7.0f, 7.0f, 0.008f, [&](float at) {
        if (at > t) return at >= red ? Dim(kRed, 0.40f) : Dim(ink, 0.16f);
        return at >= red ? kRed : Mix(Scale(ink, 0.62f), ink, at / std::max(0.2f, red));
    });
    CurveNumbers(curve, r, 18.0f, "speed", 9.6f, ink, Color{255, 116, 90, 255}, 0.6f);
    const float go = r.Turn(r.green_rpm);
    Line(curve.Off(go, -11.0f), curve.Off(go + 0.008f, 11.0f), 2.4f, r.Signal());
    const Vector2 word = curve.Off(go, -19.0f);
    Text("text", "SOBE", word.x, word.y, 7.8f, r.stage > 0 ? r.Signal() : Dim(hot, 0.8f), 0, r.stage > 0 ? 0.8f : 0.3f);
    Text("speed", r.gear, 240.0f, 112.0f, 37.0f, Mix(hot, WHITE, 0.35f), 0, 0.95f);
    Text("speed", r.speed, 240.0f, 160.0f, 30.0f, ink, 0, 0.6f);
    Text("text", "km/h", 240.0f, 184.0f, 8.4f, ink, 0, 0.4f);
    for (int i = 0; i < 9; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 9, on);
        const Vector2 at{192.0f + 12.0f * static_cast<float>(i), 199.0f};
        Part("disc", at, 6.6f, on ? col : Dim(ink, 0.22f));
        if (on) Bloom(at, 11.0f, Dim(col, 0.6f));
    }
    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) GlassRow(r.infos[i], i == 0 ? 30.0f : 450.0f, 146.0f, 128.0f, ink, i == 1);
    const std::string line = "REAÇÃO " + Seconds(r.reaction, 3) + "   |   60 PÉS " + Seconds(r.sixty, 2) + "   |   TEMPO " + Seconds(r.clock, 2);
    const Vector2 foot[4] = {{96.0f, 250.0f}, {110.0f, 222.0f}, {370.0f, 222.0f}, {384.0f, 250.0f}};
    Path(foot, 4, false, 1.0f, Dim(ink, 0.8f), 0.3f);
    Text("text", line, 240.0f, 236.0f, 8.8f, ink, 0, 0.4f);
}

// ---- 13 to 16. The laboratory: fire, waves, plasma and a ribbon --------------------------------------------------------------------------------------
float Now() { return static_cast<float>(std::fmod(GetTime(), 3600.0)); }

// The liquid left in something transparent, brighter at its surface
void Vessel(const std::string& kind, Rectangle to, float share, float low, float high, bool sideways, Color a, Color b) {
    Part((kind + "back").c_str(), to);
    const std::string fill = kind + "fill";
    const float top = low + (high - low) * std::clamp(share, 0.0f, 1.0f);
    constexpr int kSteps = 10;
    for (int i = 0; i < kSteps; ++i) {
        const float t0 = low + (top - low) * static_cast<float>(i) / static_cast<float>(kSteps);
        const float t1 = low + (top - low) * static_cast<float>(i + 1) / static_cast<float>(kSteps);
        Slice(fill.c_str(), to, t0, t1, sideways, Mix(a, b, (t1 - low) / (high - low)));
    }
    if (share > 0.03f && share < 0.985f) Slice(fill.c_str(), to, top - 0.012f, top + 0.006f, sideways, Mix(b, WHITE, 0.7f));
    Part((kind + "front").c_str(), to);
}

// A tube bent round a point that fills from the bottom
void BentTube(Vector2 c, float r0, float r1, float side, float half, float share, Color a, Color b, Color rim) {
    const float lo = side < 0.0f ? 180.0f - half : -half;
    Arc(c, r0 - 2.4f, r1 + 2.4f, lo - 1.2f, lo + 2.0f * half + 1.2f, Dim(rim, 0.75f));
    Arc(c, r0 - 1.0f, r1 + 1.0f, lo - 0.6f, lo + 2.0f * half + 0.6f, Color{14, 15, 20, 255});
    constexpr int kSteps = 24;
    for (int i = 0; i < kSteps; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(kSteps);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(kSteps);
        if (t0 >= share) break;
        // Upwards is one way round on the left and the other on the right
        const float from = side < 0.0f ? 180.0f - half + 2.0f * half * t0 : half - 2.0f * half * t1;
        const float until = from + 2.0f * half * (t1 - t0);
        Arc(c, r0, r1, from, until, Mix(a, b, t0));
    }
    Arc(c, r0 + (r1 - r0) * 0.18f, r0 + (r1 - r0) * 0.38f, lo + 1.5f, lo + 2.0f * half - 1.5f, Color{255, 255, 255, 46});
}

bool Trouble(const Info& i) { return i.color.r == kRed.r && i.color.g == kRed.g; }

void DrawThermal(const Reading& r, const Paint& p) {
    const Vector2 c{240.0f, 146.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    const Color hot = p.accent;
    const Color pale = Mix(hot, Color{255, 226, 120, 255}, 0.55f);
    const float power = 0.35f + 0.65f * t;
    const float now = Now();
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 m{240.0f + s * 170.0f, 146.0f};
        Arc(m, 0.0f, 52.0f, 0.0f, 360.0f, Dim(p.face, 0.90f));
        Arc(m, 51.0f, 52.4f, 0.0f, 360.0f, hot);
        Arc(m, 49.0f, 54.5f, 0.0f, 360.0f, Dim(hot, 0.20f));
    }
    Arc(c, 0.0f, 86.0f, 0.0f, 360.0f, Dim(p.face, 0.94f));
    // Two rings of fire that turn against each other. They grow with the engine speed
    BeginBlendMode(BLEND_ADDITIVE);
    Part("bloom", c, 262.0f, Dim(hot, 0.42f * power));
    Spin("fire1", c, 246.0f + 6.0f * power, now * 34.0f, Dim(hot, power));
    Spin("fire2", c, 244.0f + 10.0f * power, now * 58.0f + 120.0f, Dim(Mix(hot, pale, 0.4f), power * 0.85f));
    Spin("fire1", c, 243.0f, now * 86.0f + 210.0f, Dim(pale, 0.30f * power));
    EndBlendMode();
    DialLook look;
    look.tall = 11.0f;
    look.inset = 21.0f;
    look.tick = 8.0f;
    Marks(c, 80.0f, 135.0f, 405.0f, r.thousands, look, p.ink, red, 0.35f);
    auto deg = [&](float v) { return 135.0f + 270.0f * v; };
    Arc(c, 44.0f, 46.0f, 135.0f, 405.0f, Dim(hot, 0.35f));
    Arc(c, 43.0f, 47.0f, 135.0f, deg(std::min(t, red)), hot, pale);
    if (t > red) Arc(c, 43.0f, 47.0f, deg(red), deg(t), kRed);
    Line(Polar(c, deg(t), 48.0f), Polar(c, deg(t), 79.0f), 3.0f, t >= red ? kRed : pale);
    Bloom(Polar(c, deg(t), 62.0f), 24.0f, Dim(hot, 0.8f));
    Part("piston", Rectangle{c.x - 28.0f, c.y - 38.0f, 56.0f, 59.4f});
    Text("speed", r.gear, c.x, c.y, 18.5f, r.stage > 0 ? r.Signal() : kWhite, 0, 0.5f);
    // The dial opens at the bottom for the speed
    Block({c.x - 24.0f, c.y + 42.0f}, {c.x - 58.0f, c.y + 86.0f}, {c.x + 58.0f, c.y + 86.0f}, {c.x + 24.0f, c.y + 42.0f}, Dim(p.face, 0.80f));
    Text("speed", r.speed, c.x, c.y + 60.0f, 23.0f, Mix(p.ink, pale, 0.25f), 0, 0.6f);
    Text("text", "km/h", c.x, c.y + 80.0f, 7.8f, kPale);

    // Lights in a tube over the fire
    Arc(c, 107.5f, 122.5f, 231.0f, 309.0f, Color{120, 120, 126, 230});
    Arc(c, 109.0f, 121.0f, 232.0f, 308.0f, Color{16, 14, 15, 255});
    for (int i = 0; i < 11; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 11, on);
        Led(Polar(c, 236.0f + 6.8f * static_cast<float>(i), 115.0f), 11.5f, on, col);
    }
    if (r.stage > 0 && (r.stage == 1 || r.blink)) {
        Shade(Rectangle{194.0f, 2.0f, 100.0f, 18.0f});
        Text("text", r.stage == 2 ? "TARDE!" : "SOBE AGORA", 236.0f, 11.0f, 9.4f, r.Signal(), 0, 0.7f);
        Part("warn", Vector2{r.stage == 2 ? 268.0f : 283.0f, 10.0f}, 14.0f, r.Signal());
    }
    const Color rim{176, 172, 170, 255};
    for (size_t i = 1; i < r.infos.size() && i < 3; ++i) {
        const float s = i == 1 ? -1.0f : 1.0f;
        BentTube(c, 104.0f, 111.0f, s, 27.0f, r.infos[i].Share(), Color{255, 70, 26, 255}, pale, rim);
        const Vector2 leg[3] = {{240.0f + s * 60.0f, 232.0f}, {240.0f + s * 78.0f, 256.0f}, {240.0f + s * 186.0f, 256.0f}};
        Path(leg, 3, false, 1.1f, Dim(hot, 0.85f), 0.4f);
        const float x = 240.0f + s * 130.0f;
        Shade(Rectangle{x - 46.0f, 236.0f, 92.0f, 17.0f});
        Text("text", std::string(r.infos[i].name) + "  " + r.infos[i].text, x, 244.0f, 9.0f, Trouble(r.infos[i]) ? kRed : kWhite);
    }
    for (size_t i = 0; i < r.infos.size(); i += 3) {
        const Info& in = r.infos[i];
        const Vector2 m{i == 0 ? 62.0f : 418.0f, 146.0f};
        if (in.key == INFO_NITRO) Vessel("bottle", Rectangle{m.x - 15.0f, m.y - 42.0f, 30.0f, 55.0f}, in.Share(), 0.05f, 0.64f, false, Color{255, 90, 30, 255}, pale);
        else if (in.key == INFO_TYRES) Part("slick", Rectangle{m.x - 26.0f, m.y - 42.0f, 52.0f, 54.5f}, in.color);
        else Part(in.icon, Vector2{m.x, m.y - 15.0f}, 42.0f, in.color);
        Text("text", in.name, m.x, m.y + 22.0f, 8.0f, kPale);
        Text("text", in.text, m.x, m.y + 36.0f, 9.8f, in.key == INFO_NITRO ? pale : in.color);
    }
}

// What the car has been pulling in the last moments
struct Trace {
    static constexpr int kPoints = 72;
    float g[kPoints] = {};
    int head = 0;
    double next = 0.0;

    void Add(float value) {
        const double now = GetTime();
        if (now < next) return;
        next = now + 1.0 / 24.0;
        g[head] = value;
        head = (head + 1) % kPoints;
    }
    float At(int i) const { return g[(head + i) % kPoints]; }
};
Trace g_pull;

void DrawWave(const Reading& r, const Paint& p) {
    Case("wave");
    if (!p.own_face) Backlight(Rectangle{66.0f, 40.0f, 396.0f, 196.0f}, p.face);
    const Color ink = p.accent;
    const Color low{84, 160, 255, 255};
    const float t = r.Turn(r.rpm);

    // Lights of the start
    Text("text", "PARTIDA", 43.0f, 76.0f, 6.8f, kPale);
    Panel("round", Rectangle{25.0f, 84.0f, 36.0f, 13.0f}, 4.0f, r.staged ? Dim(ink, 0.30f) : Color{30, 36, 42, 255});
    Text("text", "NA LINHA", 43.0f, 90.6f, 6.0f, r.staged ? kWhite : kPale);
    for (int i = 0; i < 4; ++i) {
        const float y = 110.0f + 21.0f * static_cast<float>(i);
        const bool amber = i < 3;
        // All that have been through stay on, until the green
        const bool on = amber ? r.tree >= 2 + i && r.tree < 5 : (r.tree == 5 || r.tree == 6);
        const Color col = amber ? Color{255, 190, 50, 255} : (r.tree == 6 ? kRed : kGreen);
        Led({34.0f, y}, 13.5f, on, col);
        Led({52.0f, y}, 13.5f, on, col);
    }
    Text("text", r.tree == 6 ? "CEDO" : (r.tree == 5 ? "VERDE" : "ESPERA"), 43.0f, 190.0f, 6.8f, r.tree == 6 ? kRed : (r.tree == 5 ? kGreen : kPale));

    // The change, on top
    const float w = Text("text", "MUDA AOS ", 241.0f - 26.0f, 31.0f, 7.8f, kPale);
    Text("text", TextFormat("%.0f", r.green_rpm), 241.0f - 26.0f + w * 0.5f + 2.0f, 31.0f, 9.0f, r.stage > 0 ? r.Signal() : ink, -1, 0.5f);
    for (int i = 0; i < 18; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 18, on);
        Bar({176.0f + 7.3f * static_cast<float>(i), 45.0f, 5.6f, 12.0f}, on ? col : Color{28, 44, 50, 255});
        if (on && i % 3 == 1) Bloom({179.0f + 7.3f * static_cast<float>(i), 51.0f}, 14.0f, Dim(col, 0.35f));
    }

    // The engine speed as a wave: taller and tighter the faster it turns
    Text("text", "ROTAÇÃO", 86.0f, 71.0f, 7.4f, kPale, -1);
    Text("speed", TextFormat("%.0f", r.rpm), 86.0f, 86.0f, 11.0f, p.ink, -1, 0.3f);
    const float now = Now();
    const float tall = 6.0f + 40.0f * t;
    Vector2 wave[3][75];
    for (int k = 0; k < 75; ++k) {
        const float u = static_cast<float>(k) / 74.0f;
        const float beat = std::exp(-std::pow((u - 0.30f) / 0.13f, 2.0f)) + 0.85f * std::exp(-std::pow((u - 0.72f) / 0.12f, 2.0f)) + 0.06f;
        const float y = std::sin(u * (60.0f + 50.0f * t) - now * (8.0f + 16.0f * t)) * beat * (0.82f + 0.18f * std::sin(now * 9.0f + u * 7.0f));
        for (int j = 0; j < 3; ++j) wave[j][k] = Vector2{80.0f + 116.0f * u, 146.0f + y * tall * (j == 0 ? 1.0f : (j == 1 ? 0.55f : -0.35f))};
    }
    for (int j = 2; j >= 0; --j) {
        for (int k = 0; k + 1 < 75; ++k) {
            const Color col = Mix(low, r.stage > 0 ? r.Signal() : ink, static_cast<float>(k) / 60.0f);
            if (j == 0) Line(wave[j][k], wave[j][k + 1], 5.0f, Dim(col, 0.16f));
            Line(wave[j][k], wave[j][k + 1], j == 0 ? 1.6f : 1.0f, Dim(col, j == 0 ? 1.0f : 0.40f));
        }
    }
    Text("text", "0", 86.0f, 201.0f, 6.8f, Dim(kPale, 0.8f), -1);
    Text("text", TextFormat("a %.0f", r.redline), 93.0f, 201.0f, 6.8f, Dim(kPale, 0.8f), -1);

    // The crystal
    const Vector2 c{241.0f, 148.0f};
    const Color gem = r.stage > 0 ? r.Signal() : Mix(ink, WHITE, 0.35f);
    Part("disc", Rectangle{c.x - 40.0f, c.y - 48.0f, 80.0f, 96.0f}, Color{12, 28, 32, 150});
    Bloom(c, 74.0f, Dim(gem, 0.40f));
    Part("octa", Rectangle{c.x - 54.0f, c.y - 67.0f, 108.0f, 134.0f}, gem);
    Text("speed", r.gear, c.x, c.y - 17.0f, 34.0f, kWhite, 0, 0.75f);
    Text("speed", r.speed, c.x, c.y + 21.0f, 20.0f, p.ink, 0, 0.5f);
    Text("text", "km/h", c.x, c.y + 38.0f, 7.4f, kPale);

    // What it is pulling, drawn as it happens
    const Rectangle g{304.0f, 82.0f, 142.0f, 92.0f};
    Text("text", "ACELERAÇÃO", g.x, 71.0f, 7.4f, kPale, -1);
    Text("text", TextFormat("%+.2f G", r.pull), g.x + g.width, 71.0f, 11.0f, r.pull >= 0.0f ? ink : kRed, 1, 0.5f);
    Panel("round", g, 3.0f, Color{8, 22, 26, 200});
    for (int i = 0; i <= 4; ++i) Line({g.x + g.width * 0.25f * static_cast<float>(i), g.y}, {g.x + g.width * 0.25f * static_cast<float>(i), g.y + g.height}, 0.8f, Dim(ink, 0.26f));
    for (int i = 0; i <= 3; ++i) Line({g.x, g.y + g.height * static_cast<float>(i) / 3.0f}, {g.x + g.width, g.y + g.height * static_cast<float>(i) / 3.0f}, 0.8f, Dim(ink, 0.26f));
    auto spot = [&](int i) { return Vector2{g.x + 2.0f + (g.width - 4.0f) * static_cast<float>(i) / static_cast<float>(Trace::kPoints - 1), g.y + g.height * (0.667f - std::clamp(g_pull.At(i), -0.9f, 1.9f) / 3.0f)}; };
    for (int i = 0; i + 1 < Trace::kPoints; ++i) {
        Line(spot(i), spot(i + 1), 4.6f, Dim(ink, 0.18f));
        Line(spot(i), spot(i + 1), 1.7f, ink);
    }
    Bloom(spot(Trace::kPoints - 1), 12.0f, Dim(ink, 0.9f));
    const std::string rows[3][2] = {{"60 PÉS", Seconds(r.sixty, 2)}, {"TEMPO", Seconds(r.clock, 2)}, {"REAÇÃO", Seconds(r.reaction, 3)}};
    for (int i = 0; i < 3; ++i) {
        const float x = g.x + 50.0f * static_cast<float>(i);
        Text("text", rows[i][0], x, 185.0f, 6.8f, kPale, -1);
        Text("text", rows[i][1], x, 197.0f, 9.2f, kWhite, -1);
    }
    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) {
        const Info& in = r.infos[i];
        const float x = i == 0 ? 92.0f : 302.0f;
        const Rectangle back{x - 6.0f, 229.0f, 100.0f, 28.0f};
        Panel("round", back, 7.0f, Color{16, 24, 28, 225});
        Text("text", in.name, x, 237.0f, 7.2f, kPale, -1);
        Text("text", in.text, x + 88.0f, 237.0f, 8.4f, Trouble(in) ? kRed : kWhite, 1);
        Level(x - 1.0f, 244.0f, 90.0f, 8.5f, in.Share(), low, in.color.r == kCyan.r ? ink : in.color, Dim(ink, 0.8f));
    }
}

void DrawFluid(const Reading& r, const Paint& p) {
    const Vector2 c{240.0f, 142.0f};
    const Color a = p.ink;          // cold end
    const Color b = p.accent;       // hot end
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    const float now = Now();
    auto deg = [&](float v) { return 135.0f + 270.0f * v; };
    Arc(c, 0.0f, 88.0f, 0.0f, 360.0f, Dim(p.face, 0.90f));
    Shade(Rectangle{18.0f, 82.0f, 108.0f, 136.0f}, 12.0f, 0.46f);
    Shade(Rectangle{354.0f, 82.0f, 108.0f, 136.0f}, 12.0f, 0.46f);
    // Rails above and below
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 top[4] = {{240.0f + s * 92.0f, 58.0f}, {240.0f + s * 120.0f, 58.0f}, {240.0f + s * 142.0f, 78.0f}, {240.0f + s * 226.0f, 78.0f}};
        Path(top, 4, false, 1.4f, a, 0.8f);
        Line({240.0f + s * 128.0f, 73.0f}, {240.0f + s * 137.0f, 81.0f}, 2.6f, b);
        const Vector2 low[4] = {{240.0f + s * 226.0f, 222.0f}, {240.0f + s * 142.0f, 222.0f}, {240.0f + s * 124.0f, 240.0f}, {240.0f + s * 116.0f, 240.0f}};
        Path(low, 4, false, 1.4f, a, 0.8f);
        Line({240.0f + s * 226.0f, 227.0f}, {240.0f + s * 150.0f, 227.0f}, 1.4f, Dim(b, 0.8f));
    }
    // Plasma: strands that wind round the ring, wilder with the engine speed
    Arc(c, 86.0f, 97.0f, 135.0f, 405.0f, Dim(a, 0.10f), Dim(b, 0.16f));
    Arc(c, 87.0f, 95.0f, 135.0f, deg(t), Dim(a, 0.38f), Dim(Mix(a, b, t), 0.75f));
    constexpr int kSteps = 60;
    for (int strand = 0; strand < 3; ++strand) {
        const float k = 5.0f + 2.0f * static_cast<float>(strand);
        const float phase = now * (2.2f + 1.3f * static_cast<float>(strand) + 4.0f * t);
        const float swing = 3.0f + 4.5f * t;
        auto at = [&](int i) {
            const float u = static_cast<float>(i) / static_cast<float>(kSteps);
            return Polar(c, 135.0f + 270.0f * u, 92.0f + swing * std::sin(u * k * 6.2832f - phase + static_cast<float>(strand) * 2.1f) * (0.6f + 0.4f * std::sin(u * 11.0f + now)));
        };
        for (int i = 0; i < kSteps; ++i) {
            const Color col = Mix(a, b, static_cast<float>(i) / static_cast<float>(kSteps));
            const Vector2 q0 = at(i);
            const Vector2 q1 = at(i + 1);
            Line(q0, q1, 6.0f, Dim(col, 0.13f));
            Line(q0, q1, strand == 0 ? 2.2f : 1.3f, Dim(strand == 0 ? Mix(col, WHITE, 0.35f) : col, strand == 0 ? 0.95f : 0.65f));
        }
    }
    Bloom(Polar(c, deg(t), 92.0f), 30.0f, Dim(Mix(a, b, t), 0.95f));
    DialLook look;
    look.tall = 11.0f;
    look.inset = 20.0f;
    look.tick = 7.0f;
    look.red = Mix(b, kRed, 0.55f);
    Marks(c, 81.0f, 135.0f, 405.0f, r.thousands, look, Mix(a, WHITE, 0.35f), red, 0.6f);
    Line(Polar(c, deg(t), 50.0f), Polar(c, deg(t), 82.0f), 2.8f, Mix(Mix(a, b, t), WHITE, 0.5f));
    Arc(c, 47.0f, 48.2f, 135.0f, 405.0f, a, b);
    const Color gem = r.stage > 0 ? r.Signal() : Mix(a, b, 0.5f);
    Part("disc", c, 76.0f, Dim(Mix(Mix(a, b, 0.6f), BLACK, 0.55f), 0.85f));
    Bloom(c, 58.0f, Dim(gem, 0.45f));
    Slice("hexa", Rectangle{c.x - 40.0f, c.y - 44.5f, 80.0f, 89.0f}, 0.0f, 0.5f, true, r.stage > 0 ? gem : Mix(a, WHITE, 0.15f));
    Slice("hexa", Rectangle{c.x - 40.0f, c.y - 44.5f, 80.0f, 89.0f}, 0.5f, 1.0f, true, r.stage > 0 ? gem : Mix(b, WHITE, 0.15f));
    Text("speed", r.gear, c.x, c.y, 32.0f, kWhite, 0, 0.9f);
    Text("speed", r.speed, c.x, c.y + 64.0f, 23.0f, a, 0, 0.8f);
    Text("text", "km/h", c.x, c.y + 83.0f, 7.8f, Mix(a, WHITE, 0.4f));

    // Five lamps on a pipe
    Arc(c, 113.0f, 118.0f, 234.0f, 306.0f, Dim(a, 0.85f));
    Arc(c, 114.0f, 117.0f, 234.0f, 306.0f, Color{16, 18, 32, 255});
    for (int i = 0; i < 5; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 5, on);
        const Vector2 at = Polar(c, 234.0f + 18.0f * static_cast<float>(i), 115.5f);
        Part("disc", at, 17.0f, Dim(a, 0.9f));
        Part("disc", at, 14.6f, Color{18, 20, 36, 255});
        Led(at, 13.0f, on, col);
        if (on && i > 0) Arc(c, 114.6f, 116.4f, 217.0f + 18.0f * static_cast<float>(i) + 4.0f, 217.0f + 18.0f * static_cast<float>(i) + 13.0f, col);
    }
    if (r.stage > 0 && (r.stage == 1 || r.blink)) {
        Shade(Rectangle{324.0f, 25.0f, 68.0f, 18.0f});
        Text("text", r.stage == 2 ? "TARDE!" : "SOBE!", 330.0f, 34.0f, 9.6f, r.Signal(), -1, 0.8f);
        Part("warn", Vector2{r.stage == 2 ? 382.0f : 373.0f, 33.0f}, 14.0f, r.Signal());
    }
    if (!r.infos.empty()) {
        const Info& in = r.infos[0];
        const Rectangle tank{44.0f, 92.0f, 42.0f, 89.0f};
        const Vector2 up[4] = {{65.0f, 94.0f}, {65.0f, 86.0f}, {100.0f, 86.0f}, {100.0f, 113.0f}};
        const Vector2 down[4] = {{84.0f, 158.0f}, {104.0f, 158.0f}, {104.0f, 180.0f}, {146.0f, 180.0f}};
        Path(up, 4, false, 4.0f, Dim(b, 0.75f), 0.4f);
        Line({100.0f, 113.0f}, {84.0f, 113.0f}, 4.0f, Dim(b, 0.75f));
        Path(down, 4, false, 4.0f, Dim(a, 0.75f), 0.4f);
        Vessel("tank", tank, in.Share(), 0.10f, 0.88f, false, a, b);
        Bloom({65.0f, 172.0f - 60.0f * in.Share()}, 26.0f, Dim(b, 0.45f));
        Text("text", in.name, 65.0f, 192.0f, 7.6f, kPale);
        Text("text", in.text, 65.0f, 206.0f, 9.4f, Trouble(in) ? kRed : kWhite, 0, 0.3f);
    }
    for (size_t i = 1; i < r.infos.size() && i < 3; ++i) {
        const Info& in = r.infos[i];
        const float s = i == 1 ? -1.0f : 1.0f;
        BentTube(c, 105.0f, 112.0f, s, 24.0f, in.Share(), i == 1 ? a : in.color, i == 1 ? b : Mix(in.color, WHITE, 0.3f), i == 1 ? b : a);
    }
    // Sight: the turbo or the engine in figures, and how good the last change was
    const Vector2 m{402.0f, 128.0f};
    for (int i = -2; i <= 2; ++i) {
        Line({m.x + 13.0f * static_cast<float>(i), m.y - 32.0f}, {m.x + 13.0f * static_cast<float>(i), m.y + 32.0f}, 0.7f, Dim(a, 0.22f));
        Line({m.x - 32.0f, m.y + 13.0f * static_cast<float>(i)}, {m.x + 32.0f, m.y + 13.0f * static_cast<float>(i)}, 0.7f, Dim(a, 0.22f));
    }
    Arc(m, 24.0f, 25.2f, 0.0f, 360.0f, b);
    Arc(m, 15.5f, 16.6f, 0.0f, 360.0f, a);
    Arc(m, 7.0f, 8.0f, 0.0f, 360.0f, a);
    Line({m.x - 35.0f, m.y}, {m.x + 35.0f, m.y}, 1.0f, a);
    Line({m.x, m.y - 35.0f}, {m.x, m.y + 35.0f}, 1.0f, a);
    // The point goes to the middle when the engine reaches the moment to change
    const Vector2 aim{m.x + 26.0f * (1.0f - r.fill), m.y - 20.0f * (1.0f - r.fill)};
    Bloom(aim, 10.0f, r.stage > 0 ? r.Signal() : b);
    Part("disc", aim, 4.4f, kWhite);
    std::string foot = "TEMPO " + Seconds(r.clock, 2) + "   |   60 PÉS " + Seconds(r.sixty, 2);
    for (size_t i = 1; i < r.infos.size() && i < 3; ++i) {
        Text("text", r.infos[i].name, 366.0f, 178.0f + 16.0f * static_cast<float>(i - 1), 7.6f, kPale, -1);
        Text("text", r.infos[i].text, 450.0f, 178.0f + 16.0f * static_cast<float>(i - 1), 9.0f, Trouble(r.infos[i]) ? kRed : kWhite, 1, 0.3f);
    }
    const Vector2 plate[4] = {{116.0f, 240.0f}, {364.0f, 240.0f}, {346.0f, 262.0f}, {134.0f, 262.0f}};
    Block(plate[0], plate[3], plate[2], plate[1], Dim(p.face, 0.85f));
    Path(plate, 4, true, 1.1f, Dim(a, 0.8f), 0.4f);
    Text("text", foot + "   |   REAÇÃO " + Seconds(r.reaction, 3), 240.0f, 251.0f, 7.5f, kWhite);
}

void DrawRibbon(const Reading& r, const Paint& p) {
    const Color hot = p.accent;
    const Curve curve{26.0f, 454.0f, 66.0f, 0.0f, 0.0f, 42.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    // Dark glass that hangs from the ribbon
    CurveBar(curve, 40, 0.0f, -34.0f, 24.0f, 0.0f, [&](float) { return Dim(p.face, 0.72f); });
    for (int i = 0; i < 48; ++i) {
        const float u0 = static_cast<float>(i) / 48.0f;
        const float u1 = static_cast<float>(i + 1) / 48.0f;
        const float edge = std::min(1.0f, std::min(u0, 1.0f - u0) * 5.0f);
        Line(curve.Off(u0, 21.0f), curve.Off(u1, 21.0f), 2.2f, Dim(Color{170, 176, 188, 255}, 0.75f * edge));
        Line(curve.Off(u0, 16.5f), curve.Off(u1, 16.5f), 1.0f, Dim(hot, 0.65f * edge));
    }
    CurveBar(curve, 60, 0.0f, -8.0f, 9.0f, 0.0f, [&](float at) {
        if (at > t) return at >= red ? Color{120, 20, 18, 190} : Color{66, 70, 78, 170};
        return at >= red ? kRed : Mix(Scale(hot, 0.42f), Mix(hot, WHITE, 0.18f), at / std::max(0.05f, t));
    });
    Bloom(curve.At(t), 46.0f, Dim(t >= red ? kRed : hot, 0.75f));
    Line(curve.Off(t, -10.0f), curve.Off(t, 12.0f), 2.6f, kWhite);
    const int minor = r.thousands * 10;
    for (int i = 0; i <= minor; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(minor);
        const bool big = i % 10 == 0;
        const Color col = u >= red ? kRed : (u <= t ? Mix(hot, WHITE, 0.3f) : kPale);
        Line(curve.Off(u, -10.0f), curve.Off(u, big ? -18.0f : -14.5f), big ? 1.8f : 0.9f, col);
        if (big) Line(curve.Off(u, 9.0f), curve.Off(u, 12.0f), 1.4f, col);
    }
    CurveNumbers(curve, r, -26.0f, "speed", 10.0f, p.ink, Color{255, 96, 80, 255}, 0.3f);

    // The chevron waits at the moment to change
    const float go = r.Turn(r.green_rpm);
    const Vector2 mark = curve.Off(go, 15.0f);
    const Color sign = r.stage == 2 && !r.blink ? Scale(r.Signal(), 0.4f) : (r.stage > 0 ? r.Signal() : Mix(r.lights->prepare[2], Color{90, 90, 96, 255}, 1.0f - r.fill));
    if (r.stage > 0 || r.fill > 0.1f) Bloom(mark, 30.0f, Dim(sign, 0.7f));
    Part("chevron", Rectangle{mark.x - 16.0f, mark.y - 15.0f, 32.0f, 27.0f}, sign);
    Text("text", r.stage == 2 ? "TARDE!" : "SOBE", mark.x, mark.y - 23.0f, 8.4f, r.stage > 0 ? sign : kPale, 0, r.stage > 0 ? 0.8f : 0.0f);
    for (int i = 0; i < 9; ++i) {
        // Lights along the metal, growing towards the chevron
        bool on = false;
        const Color col = r.Lit(i, 9, on);
        const float u = go - 0.055f - 0.030f * static_cast<float>(8 - i);
        if (u < 0.0f) continue;
        const Vector2 at = curve.Off(u, 21.0f);
        Part("disc", at, 6.0f, on ? col : Color{46, 48, 54, 255});
        if (on) Bloom(at, 11.0f, Dim(col, 0.6f));
    }

    // Folded plates that carry the crystal
    for (const float s : {-1.0f, 1.0f}) {
        Block({240.0f + s * 40.0f, 116.0f}, {240.0f + s * 60.0f, 166.0f}, {240.0f + s * 104.0f, 144.0f}, {240.0f + s * 98.0f, 136.0f}, Dim(Mix(p.face, Color{84, 88, 98, 255}, 0.55f), 0.9f));
        const Vector2 fold[4] = {{240.0f + s * 60.0f, 160.0f}, {240.0f + s * 84.0f, 148.0f}, {240.0f + s * 104.0f, 144.0f}, {240.0f + s * 226.0f, 144.0f}};
        Path(fold, 4, false, 1.4f, Dim(hot, 0.9f), 0.7f);
        const Vector2 under[4] = {{240.0f + s * 226.0f, 214.0f}, {240.0f + s * 118.0f, 214.0f}, {240.0f + s * 100.0f, 224.0f}, {240.0f + s * 92.0f, 224.0f}};
        Path(under, 4, false, 1.4f, Dim(hot, 0.8f), 0.6f);
    }
    const Rectangle gem{176.0f, 111.0f, 128.0f, 100.0f};
    Block({210.0f, 116.0f}, {182.0f, 206.0f}, {298.0f, 206.0f}, {270.0f, 116.0f}, Color{20, 20, 24, 235});
    Bloom({240.0f, 200.0f}, 56.0f, Dim(hot, 0.5f));
    Part("wedge", gem, Dim(Mix(r.stage > 0 ? r.Signal() : hot, WHITE, 0.55f), 0.8f));
    Text("speed", r.gear, 240.0f, 139.0f, 30.0f, r.stage > 0 ? r.Signal() : kWhite, 0, 0.6f);
    Text("speed", r.speed, 240.0f, 173.0f, 20.0f, p.ink, 0, 0.45f);
    Text("text", "km/h", 240.0f, 191.0f, 7.4f, kWhite);

    if (!r.infos.empty()) {
        const Info& in = r.infos[0];
        Panel("round", Rectangle{14.0f, 153.0f, 160.0f, 52.0f}, 6.0f, Dim(p.face, 0.8f));
        Text("text", in.name, 24.0f, 164.0f, 8.0f, kPale, -1);
        Text("text", in.text, 164.0f, 164.0f, 9.4f, Trouble(in) ? kRed : kWhite, 1);
        Vessel("syringe", Rectangle{20.0f, 172.0f, 148.0f, 29.0f}, in.Share(), 0.125f, 0.855f, true, Color{60, 130, 255, 255}, in.key == INFO_NITRO ? Color{236, 120, 255, 255} : in.color);
    }
    Panel("round", Rectangle{306.0f, 153.0f, 160.0f, 52.0f}, 6.0f, Dim(p.face, 0.8f));
    const std::string rows[4][2] = {{"TEMPO", Seconds(r.clock, 2)}, {"REAÇÃO", Seconds(r.reaction, 3)}, {"60 PÉS", Seconds(r.sixty, 2)}, {"FORÇA", TextFormat("%+.2f G", r.pull)}};
    for (int i = 0; i < 4; ++i) {
        const float x = 316.0f + 74.0f * static_cast<float>(i % 2);
        const float y = 167.0f + 24.0f * static_cast<float>(i / 2);
        Text("text", rows[i][0], x, y - 5.0f, 6.4f, kPale, -1);
        Text("text", rows[i][1], x, y + 6.0f, 9.4f, kWhite, -1);
    }
    const Vector2 plate[4] = {{120.0f, 224.0f}, {360.0f, 224.0f}, {342.0f, 250.0f}, {138.0f, 250.0f}};
    Block(plate[0], plate[3], plate[2], plate[1], Dim(p.face, 0.9f));
    Path(plate, 4, true, 1.1f, Dim(kPale, 0.6f));
    Line(plate[3], plate[2], 1.6f, hot);
    for (size_t i = 1; i < r.infos.size() && i < 4; ++i) {
        const Info& in = r.infos[i];
        const float x = 240.0f + 68.0f * (static_cast<float>(i) - 2.0f);
        Text("text", in.name, x, 231.5f, 6.6f, kPale);
        Text("text", in.text, x, 242.5f, 9.0f, in.color);
    }
}

// ---- 17 to 20. Supercars: two with needles, two with screens ----------------------------------------------------------------------------------------
void SplitLights(const Reading& r, int half, float word_w, float x, float y, float step, float slant, float w, float h) {
    for (int i = 0; i < half * 2; ++i) {
        bool on = false;
        const Color col = r.Lit(i, half * 2, on);
        const float x0 = i < half ? x - word_w * 0.5f - step * static_cast<float>(half - i) : x + word_w * 0.5f + step * static_cast<float>(i - half) + (step - w);
        Block({x0 + slant, y - h * 0.5f}, {x0, y + h * 0.5f}, {x0 + w, y + h * 0.5f}, {x0 + w + slant, y - h * 0.5f}, on ? col : Scale(Mix(col, Color{60, 64, 72, 255}, 0.55f), 0.42f));
        if (on) Bloom({x0 + w * 0.5f, y}, 14.0f, Dim(col, 0.5f));
    }
}

void DrawVTwelve(const Reading& r, const Paint& p) {
    const Vector2 c{240.0f, 150.0f};
    const float red = r.Turn(r.redline);
    auto deg = [&](float v) { return 90.0f + 270.0f * v; };
    Part("face", c, 206.0f, p.face);
    Bloom(c, 96.0f, Color{255, 250, 220, 26});
    Arc(c, 89.0f, 97.0f, deg(red), 360.0f, Color{206, 32, 26, 255});
    Arc(c, 55.0f, 56.0f, deg(0.0f), deg(red), Dim(p.ink, 0.65f));
    Arc(c, 53.0f, 57.0f, deg(red), 360.0f, Color{206, 32, 26, 200});
    DialLook look;
    look.font = "wide";
    look.tall = 12.5f;
    look.inset = 27.0f;
    look.tick = 13.0f;
    look.minor = 10;
    look.red = Light(p.face) > 0.4f ? Color{190, 24, 20, 255} : Color{255, 84, 70, 255};
    Marks(c, 98.0f, 90.0f, 360.0f, r.thousands, look, p.ink, red, 0.0f);
    for (int i = 0; i <= r.thousands; ++i) Line(Polar(c, deg(static_cast<float>(i) / static_cast<float>(r.thousands)), 51.0f), Polar(c, deg(static_cast<float>(i) / static_cast<float>(r.thousands)), 56.0f), 1.2f, Dim(p.ink, 0.7f));
    Text("wide", "RPM", c.x, c.y - 33.0f, 7.4f, p.ink);
    Text("text", "x1000", c.x, c.y - 22.0f, 6.6f, p.ink);
    // Shield with the gear and the speed
    const Vector2 shield[6] = {{252.0f, 161.0f}, {312.0f, 161.0f}, {308.0f, 190.0f}, {294.0f, 209.0f}, {276.0f, 219.0f}, {256.0f, 201.0f}};
    Flat(shield[0], shield[5], shield[2], shield[1], Color{34, 18, 12, 255});
    Flat(shield[5], shield[4], shield[3], shield[2], Color{34, 18, 12, 255});
    Path(shield, 6, true, 2.2f, Color{120, 124, 134, 255});
    const Color lamp = Color{255, 160, 60, 255};
    Text("speed", r.gear, 282.0f, 172.0f, 14.5f, r.stage > 0 ? r.Signal() : lamp, 0, 0.7f);
    Text("speed", r.speed, 282.0f, 190.0f, 15.0f, lamp, 0, 0.6f);
    Text("text", "km/h", 280.0f, 204.0f, 6.4f, lamp);
    Needle(c, deg(r.Turn(r.rpm)), 90.0f, 26.0f, 9.0f, p.accent);
    Part("hub", c, 40.0f);
    Part("glass", c, 204.0f);
    Paint dark = p;
    dark.face = Color{44, 47, 54, 255};
    dark.ink = kWhite;
    const Vector2 small[2] = {{74.0f, 172.0f}, {406.0f, 172.0f}};
    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) {
        SmallClock(small[i], 48.5f, r.infos[i], dark, "face", "text", "hub", false);
        Arc(small[i], 45.5f, 47.0f, 140.0f, 140.0f + 260.0f * std::clamp((r.infos[i].danger - r.infos[i].low) / (r.infos[i].high - r.infos[i].low), 0.0f, 1.0f), Color{70, 170, 255, 220});
    }
    Case("vtwelve");
    Led({88.0f, 94.0f}, 9.5f, r.staged, kGreen);
    Text("text", "NA LINHA", 95.0f, 94.0f, 6.6f, r.staged ? kWhite : Dim(kPale, 0.8f), -1);
    Led({356.0f, 94.0f}, 9.5f, r.nitro_on, Color{255, 90, 220, 255});
    Text("text", "NITRO", 363.0f, 94.0f, 6.6f, r.nitro_on ? kWhite : Dim(kPale, 0.8f), -1);
    for (int i = 0; i < 6; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 6, on);
        const float d = i < 3 ? 236.0f + 7.6f * static_cast<float>(i) : 288.8f + 7.6f * static_cast<float>(i - 3);
        Arc(c, 120.5f, 129.5f, d - 2.9f, d + 2.9f, on ? col : Scale(Mix(col, Color{60, 64, 72, 255}, 0.55f), 0.42f));
        if (!on) continue;
        Arc(c, 123.5f, 126.5f, d - 1.8f, d + 1.8f, Mix(col, WHITE, 0.72f));
        Bloom(Polar(c, d, 125.0f), 18.0f, Dim(col, 0.6f));
    }
    Text("text", "SHIFT", 240.0f, 25.5f, 8.8f, r.stage > 0 ? r.Signal() : Color{226, 206, 150, 255}, 0, r.stage > 0 ? 0.7f : 0.0f);
}

void DrawTourer(const Reading& r, const Paint& p) {
    const Vector2 c{240.0f, 150.0f};
    const float red = r.Turn(r.redline);
    auto deg = [&](float v) { return 135.0f + 270.0f * v; };
    Part("face", c, 206.0f, p.face);
    Arc(c, 88.0f, 97.0f, deg(red), 405.0f, Color{210, 36, 28, 255});
    DialLook look;
    look.font = "wide";
    look.tall = 12.5f;
    look.inset = 25.0f;
    look.tick = 11.0f;
    look.red = Light(p.face) > 0.4f ? Color{196, 26, 22, 255} : Color{255, 84, 70, 255};
    Marks(c, 98.0f, 135.0f, 405.0f, r.thousands, look, p.ink, red, 0.0f);
    Part("carbon", c, 122.0f, Color{58, 61, 68, 255});
    Arc(c, 59.5f, 61.0f, 0.0f, 360.0f, Color{150, 156, 168, 255});
    Arc(c, 52.0f, 53.6f, 135.0f, deg(red), Dim(kWhite, 0.30f));
    Arc(c, 52.0f, 53.6f, deg(red), 405.0f, kRed);
    Text("wide", "RPM", c.x, c.y - 29.0f, 7.8f, kWhite);
    // Black segment at the bottom for the speed
    Arc(c, 62.0f, 100.0f, 53.0f, 127.0f, Color{16, 17, 20, 255});
    Arc(c, 61.0f, 62.4f, 53.0f, 127.0f, Color{120, 126, 138, 255});
    Text("speed", r.speed, c.x, c.y + 76.0f, 18.0f, kWhite, 0, 0.35f);
    Text("text", "km/h", c.x, c.y + 91.0f, 6.6f, kPale);
    const Color gear = r.stage > 0 ? r.Signal() : kWhite;
    const Color hold = r.stage > 0 ? r.Signal() : kCyan;
    Text("speed", r.gear, c.x, c.y + 35.0f, 21.0f, gear, 0, 0.7f);
    Arc({c.x, c.y + 35.0f}, 16.0f, 18.0f, 142.0f, 218.0f, hold);
    Arc({c.x, c.y + 35.0f}, 16.0f, 18.0f, -38.0f, 38.0f, hold);
    Needle(c, deg(r.Turn(r.rpm)), 90.0f, 26.0f, 9.0f, p.accent);
    Part("hub", c, 40.0f);
    Part("glass", c, 204.0f);
    Paint dark = p;
    dark.face = Color{44, 47, 54, 255};
    dark.ink = kWhite;
    const Vector2 small[2] = {{58.0f, 170.0f}, {422.0f, 170.0f}};
    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) SmallClock(small[i], 39.5f, r.infos[i], dark, "face", "text", "hub", false);
    Case("tourer");
    for (int i = 0; i < 11; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 11, on);
        const float d = 221.0f + 9.8f * static_cast<float>(i);
        Arc(c, 121.0f, 130.5f, d - 3.7f, d + 3.7f, on ? col : Scale(Mix(col, Color{60, 64, 72, 255}, 0.55f), 0.42f));
        if (!on) continue;
        Arc(c, 124.0f, 127.5f, d - 2.6f, d + 2.6f, Mix(col, WHITE, 0.72f));
        Bloom(Polar(c, d, 126.0f), 18.0f, Dim(col, 0.55f));
    }
    Led({128.0f, 226.0f}, 11.0f, r.staged, kGreen);
    Led({352.0f, 226.0f}, 11.0f, r.nitro_on, Color{255, 90, 220, 255});
    // Tags with their lines, as in a drawing
    auto tag = [&](float x, float side, const char* name, const std::string& text, Color col) {
        const Rectangle b{x - 46.0f, 44.0f, 92.0f, 31.0f};
        Panel("round", b, 5.0f, Color{96, 104, 118, 255});
        Panel("round", Rectangle{b.x + 1.1f, b.y + 1.1f, b.width - 2.2f, b.height - 2.2f}, 4.5f, Color{22, 26, 33, 240});
        Text("text", name, x, 53.5f, 7.0f, kPale);
        Text("text", text, x, 65.5f, 9.0f, col);
        const Vector2 lead[3] = {{x + side * 46.0f, 59.0f}, {x + side * 58.0f, 59.0f}, {x + side * 70.0f, 88.0f}};
        Path(lead, 3, false, 1.0f, Color{170, 196, 214, 255});
        Part("disc", lead[2], 4.4f, Color{190, 220, 238, 255});
    };
    tag(50.0f, 1.0f, "ARRANQUE", TextFormat("%.0f RPM", r.launch), kWhite);
    tag(430.0f, -1.0f, "PASSAGEM", Verdict(r.grade), r.grade == 3 ? kGreen : (r.grade == 2 ? kAmber : (r.grade == 0 ? kWhite : kRed)));
}

void DrawTrack(const Reading& r, const Paint& p) {
    Case("track");
    if (!p.own_face) Backlight(Rectangle{34.0f, 46.0f, 412.0f, 196.0f}, p.face);
    const Color glow = p.own_accent ? kCyan : p.accent;
    const Curve curve{56.0f, 424.0f, 74.0f, 0.0f, 0.0f, 26.0f};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    CurveBar(curve, 80, 0.20f, -8.5f, 8.5f, 0.0f, [&](float at) {
        const Color on = Heat(at, red, p, Color{74, 196, 255, 255}, Color{90, 220, 255, 255}, Color{255, 196, 70, 255});
        return at <= t ? on : (at >= red ? Color{100, 28, 24, 255} : Color{24, 42, 56, 255});
    });
    for (int i = 0; i < 40; ++i) {
        const float a = static_cast<float>(i) / 40.0f;
        Line(curve.Off(a, 12.0f), curve.Off(a + 0.0251f, 12.0f), 0.9f, a >= red ? kRed : Dim(glow, 0.8f));
        Line(curve.Off(a, -11.5f), curve.Off(a + 0.0251f, -11.5f), 0.9f, a >= red ? kRed : Dim(glow, 0.5f));
    }
    for (int k = 0; k <= r.thousands * 2; ++k) {
        const float u = static_cast<float>(k) / static_cast<float>(r.thousands * 2);
        Line(curve.Off(u, -11.5f), curve.Off(u, k % 2 == 0 ? -16.0f : -14.0f), 1.0f, u >= red ? kRed : Dim(kWhite, 0.8f));
    }
    CurveNumbers(curve, r, -23.0f, "speed", 9.6f, p.ink, Color{255, 110, 96, 255}, 0.3f);
    Line(curve.Off(t, -13.0f), curve.Off(t, 14.0f), 2.6f, t >= red ? Color{255, 210, 200, 255} : kWhite);
    Bloom(curve.At(t), 28.0f, Dim(t >= red ? kRed : glow, 0.8f));

    // Threads that hold the round frame
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 up[4] = {{240.0f + s * 40.0f, 141.0f}, {240.0f + s * 84.0f, 141.0f}, {240.0f + s * 104.0f, 150.0f}, {240.0f + s * 196.0f, 150.0f}};
        Path(up, 4, false, 1.1f, Dim(glow, 0.55f), 0.4f);
        Line({240.0f + s * 50.0f, 228.0f}, {240.0f + s * 190.0f, 228.0f}, 1.0f, Dim(glow, 0.40f));
    }
    const Vector2 c{240.0f, 190.0f};
    for (int i = 0; i < 20; ++i) {
        bool on = false;
        const Color col = r.Lit(i, 20, on);
        const float d = 120.0f + 15.8f * static_cast<float>(i);
        Arc(c, 30.0f, 33.5f, d - 7.0f, d + 7.0f, on ? col : (r.stage == 0 ? Dim(glow, 0.75f) : Color{40, 46, 56, 255}));
    }
    Bloom(c, 40.0f, Dim(r.stage > 0 ? r.Signal() : glow, 0.35f));
    Text("speed", r.gear, c.x, c.y, 34.0f, r.stage > 0 ? r.Signal() : Mix(glow, WHITE, 0.75f), 0, 0.9f);
    Text("speed", r.speed, 325.0f, 180.0f, 22.0f, p.own_ink ? Mix(glow, WHITE, 0.8f) : p.ink, 0, 0.5f);
    Text("text", "km/h", 325.0f, 201.0f, 7.8f, kPale);
    const std::string rows[3][2] = {{"60 PÉS", Seconds(r.sixty, 2) + " s"}, {"TEMPO", Seconds(r.clock, 2) + " s"}, {"REAÇÃO", Seconds(r.reaction, 3) + " s"}};
    for (int i = 0; i < 3; ++i) {
        const float y = 162.0f + 19.0f * static_cast<float>(i);
        Text("text", rows[i][0], 58.0f, y, 7.6f, kPale, -1);
        Text("text", rows[i][1], 180.0f, y, 9.6f, kWhite, 1);
        if (i < 2) Line({56.0f, y + 9.5f}, {182.0f, y + 9.5f}, 0.8f, Dim(glow, 0.25f));
    }
    Led({63.0f, 218.0f}, 10.0f, r.stage > 0 || r.staged, r.stage > 0 ? r.Signal() : kGreen);
    Text("text", r.stage == 2 ? "TARDE!" : (r.stage == 1 ? "SOBE AGORA" : TextFormat("MUDA AOS %.0f", r.green_rpm)), 72.0f, 218.0f, 8.6f, r.stage > 0 ? r.Signal() : kWhite, -1, r.stage > 0 ? 0.6f : 0.0f);
    for (size_t i = 0; i < r.infos.size() && i < 3; ++i) {
        const Info& in = r.infos[i];
        const float y = 164.0f + 23.0f * static_cast<float>(i);
        Part(in.icon, Vector2{364.0f, y}, 15.0f, in.color);
        Text("text", in.name, 374.0f, y - 4.5f, 6.6f, kPale, -1);
        Text("text", in.text, 374.0f, y + 6.0f, 9.0f, Trouble(in) ? kRed : kWhite, -1);
        Bar({412.0f, y - 6.5f, 22.0f, 4.0f}, Color{36, 46, 58, 255});
        if (in.Share() > 0.04f) Bar({412.0f, y - 6.5f, 22.0f * in.Share(), 4.0f}, in.color);
    }
}

// A band with corners: the same number of points outside and inside
struct Band {
    static constexpr int kCount = 6;
    Vector2 out[kCount];
    Vector2 in[kCount];

    // `t` runs along the band and `v` across it, 0 inside and 1 outside
    Vector2 At(float t, float v) const {
        float total = 0.0f;
        for (int i = 0; i + 1 < kCount; ++i) total += std::hypot(out[i + 1].x - out[i].x, out[i + 1].y - out[i].y);
        float left = std::clamp(t, 0.0f, 1.0f) * total;
        for (int i = 0; i + 1 < kCount; ++i) {
            const float len = std::hypot(out[i + 1].x - out[i].x, out[i + 1].y - out[i].y);
            if (left > len && i + 2 < kCount) {
                left -= len;
                continue;
            }
            const float k = std::min(1.0f, left / len);
            const Vector2 a{out[i].x + (out[i + 1].x - out[i].x) * k, out[i].y + (out[i + 1].y - out[i].y) * k};
            const Vector2 b{in[i].x + (in[i + 1].x - in[i].x) * k, in[i].y + (in[i + 1].y - in[i].y) * k};
            return Vector2{b.x + (a.x - b.x) * v, b.y + (a.y - b.y) * v};
        }
        return out[kCount - 1];
    }
};

void DrawAngular(const Reading& r, const Paint& p) {
    Case("angular");
    if (!p.own_face) Backlight(Rectangle{40.0f, 44.0f, 400.0f, 196.0f}, p.face);
    const Color glow = p.own_accent ? kCyan : p.accent;
    const Color hot = r.stage > 0 ? r.Signal() : (p.own_accent ? Color{255, 132, 44, 255} : p.accent);
    static constexpr Band band{{{134.0f, 222.0f}, {118.0f, 150.0f}, {166.0f, 66.0f}, {314.0f, 66.0f}, {362.0f, 150.0f}, {346.0f, 222.0f}},
                               {{149.0f, 218.0f}, {135.0f, 152.0f}, {175.0f, 82.0f}, {305.0f, 82.0f}, {345.0f, 152.0f}, {331.0f, 218.0f}}};
    const float t = r.Turn(r.rpm);
    const float red = r.Turn(r.redline);
    constexpr int kCells = 58;
    for (int i = 0; i < kCells; ++i) {
        const float a = (static_cast<float>(i) + 0.10f) / static_cast<float>(kCells);
        const float b = (static_cast<float>(i) + 0.90f) / static_cast<float>(kCells);
        const float at = (a + b) * 0.5f;
        const Color on = Heat(at, red, p, Color{56, 168, 255, 255}, Color{96, 226, 255, 255}, Color{255, 190, 60, 255});
        Block(band.At(a, 1.0f), band.At(a, 0.0f), band.At(b, 0.0f), band.At(b, 1.0f), at <= t ? on : (at >= red ? Color{100, 26, 22, 255} : Color{34, 42, 54, 255}));
    }
    for (int i = 0; i < 60; ++i) {
        const float a = static_cast<float>(i) / 60.0f;
        const Color col = a >= red ? kRed : glow;
        Line(band.At(a, 1.28f), band.At(a + 0.0168f, 1.28f), 1.3f, col);
        Line(band.At(a, 1.28f), band.At(a + 0.0168f, 1.28f), 5.0f, Dim(col, 0.15f));
    }
    for (int k = 0; k <= r.thousands; ++k) {
        const float u = static_cast<float>(k) / static_cast<float>(r.thousands);
        const bool hot_end = static_cast<float>(k) * 1000.0f >= r.redline - 50.0f;
        Line(band.At(u, -0.10f), band.At(u, -0.36f), 1.4f, hot_end ? kRed : kWhite);
        const Vector2 at = band.At(u, -0.95f);
        Text("speed", std::to_string(k), at.x, at.y, 9.4f, hot_end ? Color{255, 112, 92, 255} : p.ink, 0, 0.3f);
    }
    Line(band.At(t, -0.15f), band.At(t, 1.35f), 3.0f, Mix(t >= red ? kRed : kWhite, WHITE, 0.4f));
    Bloom(band.At(t, 0.5f), 28.0f, Dim(t >= red ? kRed : glow, 0.9f));

    // The gear between two arrows
    const Vector2 c{240.0f, 142.0f};
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 far[3] = {{c.x + s * 32.0f, c.y - 32.0f}, {c.x + s * 52.0f, c.y}, {c.x + s * 32.0f, c.y + 32.0f}};
        Path(far, 3, false, 3.4f, glow, 1.0f);
        const Vector2 near[3] = {{c.x + s * 26.0f, c.y - 28.0f}, {c.x + s * 44.0f, c.y}, {c.x + s * 26.0f, c.y + 28.0f}};
        Path(near, 3, false, 1.6f, Mix(Scale(hot, 0.45f), hot, 0.3f + 0.7f * r.fill), 0.8f);
    }
    Text("speed", r.gear, c.x, c.y, 48.0f, r.stage > 0 ? r.Signal() : Mix(hot, WHITE, 0.72f), 0, 0.9f);
    const Vector2 base[4] = {{196.0f, 194.0f}, {284.0f, 194.0f}, {304.0f, 230.0f}, {176.0f, 230.0f}};
    Path(base, 4, true, 1.2f, Dim(glow, 0.7f), 0.5f);
    Text("speed", r.speed, 236.0f, 209.0f, 23.0f, p.own_ink ? Mix(glow, WHITE, 0.8f) : p.ink, 0, 0.6f);
    Text("text", "km/h", 266.0f, 215.0f, 7.4f, kPale, -1);

    // Two slanted levels in the upper corners, and the panels below them
    for (size_t i = 0; i < r.infos.size() && i < 2; ++i) {
        const Info& in = r.infos[i];
        const float s = i == 0 ? -1.0f : 1.0f;
        constexpr int kSteps = 9;
        for (int k = 0; k < kSteps; ++k) {
            const float a = (static_cast<float>(k) + 0.08f) / static_cast<float>(kSteps);
            const float b = (static_cast<float>(k) + 0.92f) / static_cast<float>(kSteps);
            auto edge = [&](float v, float across) { return Vector2{240.0f + s * (180.0f - 74.0f * v - 18.0f * across), 105.0f - 31.0f * v + 2.0f * across}; };
            Block(edge(a, 0.0f), edge(a, 1.0f), edge(b, 1.0f), edge(b, 0.0f), (a + b) * 0.5f <= in.Share() ? in.color : Dim(in.color, 0.18f));
        }
        const float x = 240.0f + s * 164.0f;
        Text("text", in.name, x, 121.0f, 7.0f, kPale);
        Text("text", in.text, x, 133.0f, 9.6f, Trouble(in) ? kRed : kWhite);
    }
    for (const float s : {-1.0f, 1.0f}) {
        const Vector2 frame[5] = {{240.0f + s * 204.0f, 143.0f}, {240.0f + s * 130.0f, 143.0f}, {240.0f + s * 118.0f, 214.0f}, {240.0f + s * 134.0f, 224.0f}, {240.0f + s * 182.0f, 196.0f}};
        Path(frame, 5, false, 1.1f, Dim(glow, 0.7f), 0.5f);
    }
    for (size_t i = 2; i < r.infos.size() && i < 4; ++i) {
        const Info& in = r.infos[i];
        const float x = i == 2 ? 79.0f : 401.0f;
        Text("text", in.name, x, 156.0f, 6.8f, kPale);
        Text("text", in.text, x, 167.5f, 9.4f, in.color);
    }
    Text("text", "MUDA AOS", 85.0f, 183.0f, 6.8f, kPale);
    Text("text", TextFormat("%.0f", r.green_rpm), 85.0f, 194.5f, 9.4f, hot);
    Text("text", "TEMPO", 395.0f, 183.0f, 6.8f, kPale);
    Text("text", Seconds(r.clock, 2) + " s", 395.0f, 194.5f, 9.4f, kWhite);
    SplitLights(r, 4, 36.0f, 240.0f, 28.5f, 11.2f, 3.0f, 9.0f, 10.0f);
    Text("text", "SHIFT", 240.0f, 28.5f, 7.8f, r.stage > 0 ? r.Signal() : Color{226, 206, 150, 255}, 0, r.stage > 0 ? 0.7f : 0.0f);
}

// ---- 21. Fluorescent digits and a bar graph, very 1985 ----------------------------------------------------------------------------------------------
void DrawEighties(const Reading& r, const Paint& p, const Info* boost) {
    const Rectangle b{30.0f, 49.0f, 420.0f, 172.0f};
    const Color on = p.ink;
    const Color warm = p.accent;
    const Color off = Scale(on, 0.17f);
    Panel("round", Rectangle{b.x - 6.0f, b.y - 6.0f, b.width + 12.0f, b.height + 12.0f}, 9.0f, Color{38, 41, 47, 255});
    Panel("round", Rectangle{b.x - 3.0f, b.y - 3.0f, b.width + 6.0f, b.height + 6.0f}, 7.0f, Color{16, 18, 21, 255});
    Panel("round", b, 5.0f, p.face);
    // The curve of the engine drawn with bars, as tall as the speed they stand for
    constexpr int kBars = 34;
    for (int i = 0; i < kBars; ++i) {
        const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(kBars);
        const bool lit = r.rpm / r.dial >= at;
        const bool red = at * r.dial >= r.redline;
        const float h = 14.0f + 42.0f * std::pow(at, 0.8f);
        const Color c = red ? (lit ? Color{255, 84, 60, 255} : Color{58, 22, 18, 255}) : (lit ? (at > 0.72f ? warm : on) : off);
        const Rectangle cell{b.x + 16.0f + static_cast<float>(i) * 11.45f, b.y + 72.0f - h, 8.0f, h};
        if (lit) Bar(Rectangle{cell.x - 2.0f, cell.y - 2.0f, cell.width + 4.0f, cell.height + 4.0f}, Dim(c, 0.22f));
        Bar(cell, c);
    }
    for (int k = 0; k <= r.thousands; k += 2) Text("text", std::to_string(k), b.x + 20.0f + 386.0f * static_cast<float>(k) / static_cast<float>(r.thousands), b.y + 82.0f, 8.4f, Scale(on, 0.75f));
    Text("seg", "888", b.x + 158.0f, b.y + 126.0f, 52.0f, off, 1);
    Text("seg", r.speed, b.x + 158.0f, b.y + 126.0f, 52.0f, on, 1, 0.6f);
    Text("text", "km/h", b.x + 166.0f, b.y + 147.0f, 11.0f, on, -1);
    Text("text", "TURBO", b.x + 222.0f, b.y + 105.0f, 9.0f, warm, -1);
    for (int i = 0; i < 10; ++i) {
        const bool lit = boost != nullptr && boost->Share() > static_cast<float>(i) * 0.1f + 0.02f;
        Bar(Rectangle{b.x + 222.0f + static_cast<float>(i) * 9.6f, b.y + 118.0f, 7.0f, 12.0f}, lit ? warm : Scale(warm, 0.20f));
    }
    Text("text", TextFormat("%.0f rpm", r.rpm), b.x + 222.0f, b.y + 147.0f, 10.0f, on, -1);
    const Rectangle g{b.x + b.width - 82.0f, b.y + 92.0f, 66.0f, 68.0f};
    const Color gear = r.stage > 0 ? r.Signal() : warm;
    Frame(g, 2.0f, r.stage > 0 ? gear : Scale(on, 0.6f));
    if (r.gear == "N") Text("speed", "N", g.x + 33.0f, g.y + 34.0f, 36.0f, on, 0, 0.5f);
    else {
        if (r.gear.size() == 1) Text("seg", "8", g.x + 33.0f, g.y + 34.0f, 46.0f, off);
        Text("seg", r.gear, g.x + 33.0f, g.y + 34.0f, r.gear.size() > 1 ? 32.0f : 46.0f, gear, 0, 0.6f);
    }
    Part("sheen", b);
}

}  // namespace

const LightColors& LightScheme(int index) { return kSchemes[std::clamp(index, 0, kLightColors - 1)]; }
const GaugeColor& InkColor(int index) { return kInks[std::clamp(index, 0, kInkColors - 1)]; }
const GaugeColor& FaceColor(int index) { return kFaces[std::clamp(index, 0, kFaceColors - 1)]; }

const char* GaugeName(HudStyle style) {
    switch (style) {
        case HudStyle::PRO_DRAG: return "Drag Profissional";
        case HudStyle::PERFORMANCE: return "Desportivo Moderno";
        case HudStyle::RACE_DASH: return "Painel de Corrida";
        case HudStyle::NEO_TUNER: return "Néon de Rua";
        case HudStyle::MUSCLE: return "Muscle Anos 70";
        case HudStyle::TUNER: return "Tuning Anos 90";
        case HudStyle::LCD_DASH: return "Cristal Líquido";
        case HudStyle::HYPERCAR: return "Hipercarro";
        case HudStyle::GLASS_DRAG: return "Projetado: Drag";
        case HudStyle::GLASS_JET: return "Projetado: Caça";
        case HudStyle::GLASS_TUNER: return "Projetado: Rua";
        case HudStyle::GLASS_MINIMAL: return "Projetado: Simples";
        case HudStyle::THERMAL: return "Térmico";
        case HudStyle::WAVE: return "Onda";
        case HudStyle::FLUID: return "Fluido Néon";
        case HudStyle::RIBBON: return "Horizonte";
        case HudStyle::VTWELVE: return "Supercarro V12";
        case HudStyle::TOURER: return "Gran Turismo";
        case HudStyle::TRACK: return "Modo de Pista";
        case HudStyle::ANGULAR: return "Angular";
        case HudStyle::EIGHTIES: return "Fluorescente Anos 80";
    }
    return "";
}

bool GaugeHasLights(HudStyle style) { return style != HudStyle::EIGHTIES; }

Rectangle GaugeBounds(HudStyle style) {
    if (style == HudStyle::EIGHTIES) return Rectangle{24.0f, 43.0f, 432.0f, 184.0f};
    return Rectangle{0.0f, 0.0f, kWidth, kHeight};
}

Vector2 GaugeCamSpot(HudStyle style) {
    switch (style) {
        case HudStyle::PRO_DRAG: return {458.0f, 88.0f};
        case HudStyle::PERFORMANCE: return {402.0f, 44.0f};
        case HudStyle::RACE_DASH: return {396.0f, 6.0f};
        case HudStyle::NEO_TUNER: return {420.0f, 20.0f};
        case HudStyle::MUSCLE: return {404.0f, 64.0f};
        case HudStyle::TUNER: return {436.0f, 74.0f};
        case HudStyle::LCD_DASH: return {404.0f, 18.0f};
        case HudStyle::HYPERCAR: return {416.0f, 20.0f};
        case HudStyle::GLASS_DRAG: return {404.0f, 26.0f};
        case HudStyle::GLASS_JET: return {392.0f, 22.0f};
        case HudStyle::GLASS_TUNER: return {436.0f, 92.0f};
        case HudStyle::GLASS_MINIMAL: return {344.0f, 200.0f};
        case HudStyle::THERMAL: return {366.0f, 52.0f};
        case HudStyle::WAVE: return {390.0f, 20.0f};
        case HudStyle::FLUID: return {372.0f, 56.0f};
        case HudStyle::RIBBON: return {436.0f, 60.0f};
        case HudStyle::VTWELVE: return {386.0f, 24.0f};
        case HudStyle::TOURER: return {400.0f, 22.0f};
        case HudStyle::TRACK: return {372.0f, 16.0f};
        case HudStyle::ANGULAR: return {390.0f, 18.0f};
        case HudStyle::EIGHTIES: return {0.0f, 0.0f};
    }
    return {0.0f, 0.0f};
}

int GaugeInfo(HudStyle style, const VehicleSimState& st, const ComputedCarStats& stats) {
    int shown = 0;
    const std::vector<Info> all = Watch(st, stats);
    for (size_t i = 0; i < all.size() && i < static_cast<size_t>(Room(style)); ++i) shown |= all[i].key;
    return shown;
}

void DrawGauge(HudStyle style, const GaugeInput& in) {
    const Reading r = Read(style, in);
    auto paint = [&](Color ink, Color accent, Color face, bool opaque) { return Mixed(in.colors, ink, accent, face, opaque); };
    switch (style) {
        case HudStyle::PRO_DRAG: DrawPods(r, paint(kWhite, Color{255, 78, 34, 255}, Color{66, 69, 76, 255}, true), false); break;
        case HudStyle::PERFORMANCE: DrawPerformance(r, paint(kWhite, Color{255, 96, 34, 255}, Color{26, 31, 40, 255}, true)); break;
        case HudStyle::RACE_DASH: DrawRaceDash(r, paint(kWhite, kGreen, Color{20, 24, 32, 255}, false)); break;
        case HudStyle::NEO_TUNER: DrawNeo(r, paint(kCyan, kAmber, Color{16, 30, 46, 255}, false)); break;
        case HudStyle::MUSCLE: DrawPods(r, paint(Color{246, 226, 184, 255}, Color{240, 54, 34, 255}, Color{66, 56, 42, 255}, true), true); break;
        case HudStyle::TUNER: DrawTuner(r, paint(Color{30, 38, 60, 255}, Color{242, 34, 28, 255}, Color{238, 242, 248, 255}, true)); break;
        case HudStyle::LCD_DASH: DrawLcd(r, paint(Color{20, 30, 38, 255}, Color{20, 30, 38, 255}, Color{198, 216, 224, 255}, true)); break;
        case HudStyle::HYPERCAR: DrawHyper(r, paint(kWhite, kCyan, Color{10, 14, 20, 255}, false)); break;
        case HudStyle::GLASS_DRAG: DrawGlassDrag(r, paint(Color{96, 214, 255, 255}, Color{255, 190, 80, 255}, Color{120, 200, 240, 255}, false)); break;
        case HudStyle::GLASS_JET: DrawGlassJet(r, paint(Color{104, 255, 146, 255}, Color{255, 176, 58, 255}, Color{110, 230, 150, 255}, false)); break;
        case HudStyle::GLASS_TUNER: DrawGlassTuner(r, paint(Color{170, 130, 255, 255}, Color{255, 132, 52, 255}, Color{170, 140, 250, 255}, false)); break;
        case HudStyle::GLASS_MINIMAL: DrawGlassMinimal(r, paint(kWhite, Color{255, 132, 58, 255}, Color{210, 220, 235, 255}, false)); break;
        case HudStyle::THERMAL: DrawThermal(r, paint(Color{255, 236, 210, 255}, Color{255, 112, 24, 255}, Color{22, 14, 12, 255}, false)); break;
        case HudStyle::WAVE:
            g_pull.Add(r.pull);
            DrawWave(r, paint(kWhite, Color{92, 246, 178, 255}, Color{14, 40, 44, 255}, false));
            break;
        case HudStyle::FLUID: DrawFluid(r, paint(Color{84, 220, 255, 255}, Color{255, 72, 196, 255}, Color{18, 14, 36, 255}, false)); break;
        case HudStyle::RIBBON: DrawRibbon(r, paint(kWhite, Color{255, 148, 60, 255}, Color{20, 22, 27, 255}, false)); break;
        case HudStyle::VTWELVE: DrawVTwelve(r, paint(Color{26, 24, 20, 255}, Color{232, 38, 28, 255}, Color{250, 204, 40, 255}, true)); break;
        case HudStyle::TOURER: DrawTourer(r, paint(Color{38, 41, 48, 255}, Color{238, 40, 30, 255}, Color{214, 218, 224, 255}, true)); break;
        case HudStyle::TRACK: DrawTrack(r, paint(kWhite, kCyan, Color{16, 32, 48, 255}, false)); break;
        case HudStyle::ANGULAR: DrawAngular(r, paint(kWhite, kCyan, Color{16, 28, 44, 255}, false)); break;
        case HudStyle::EIGHTIES: {
            const std::vector<Info> all = Watch(in.st, in.stats);
            const auto boost = std::find_if(all.begin(), all.end(), [](const Info& i) { return i.key == INFO_BOOST; });
            DrawEighties(r, paint(Color{92, 255, 214, 255}, Color{255, 206, 74, 255}, Color{5, 10, 12, 255}, true), boost != all.end() ? &*boost : nullptr);
            break;
        }
    }
}

void DrawLights(LightStyle style, const GaugeInput& in) {
    const Reading r = Read(HudStyle::EIGHTIES, in);
    if (style == LightStyle::LAMP) {
        const bool on = !r.off && (r.stage == 1 || (r.stage == 2 && r.blink));
        Arc({0.0f, 0.0f}, 0.0f, 25.0f, 0.0f, 360.0f, Color{16, 18, 22, 255});
        Arc({0.0f, 0.0f}, 20.0f, 25.0f, 180.0f, 360.0f, Color{120, 126, 138, 255}, Color{196, 202, 212, 255});
        Arc({0.0f, 0.0f}, 20.0f, 25.0f, 0.0f, 180.0f, Color{84, 88, 98, 255}, Color{52, 55, 62, 255});
        Part("lens", Vector2{0.0f, 0.0f}, 43.0f, on ? Mix(r.Signal(), WHITE, 0.10f) : Scale(r.Signal(), 0.28f));
        Text("text", "SHIFT", 0.0f, 0.0f, 7.4f, on ? (Light(r.Signal()) > 0.85f ? kDark : WHITE) : Color{214, 200, 190, 190}, 0, on ? 0.6f : 0.0f);
        if (on) Bloom({0.0f, 0.0f}, 62.0f, Dim(r.Signal(), 0.75f));
        return;
    }
    Panel("telltale", Rectangle{-74.0f, -20.0f, 148.0f, 40.0f}, 16.0f);
    if (style == LightStyle::THREE) {
        const bool classic = in.light_colors <= 1;
        const Color cols[3] = {classic ? kSchemes[0].prepare[1] : r.lights->prepare[1], classic ? kSchemes[0].now : r.lights->now, r.lights->late};
        const float at[3] = {in.st.lights.yellow, in.st.lights.green, in.st.lights.red};
        for (int i = 0; i < 3; ++i) Led(Vector2{static_cast<float>(i - 1) * 42.0f, 0.0f}, 27.0f, !r.off && in.st.rpm >= at[i], cols[i]);
        return;
    }
    constexpr int kCells = 10;
    for (int i = 0; i < kCells; ++i) {
        const int order = style == LightStyle::TO_MIDDLE ? std::min(i, kCells - 1 - i) * 2 : i;
        bool on = false;
        const Color col = r.Lit(order, kCells, on);
        Led(Vector2{-58.5f + 13.0f * static_cast<float>(i), 0.0f}, 14.5f, on, col);
    }
}

void DrawCamLight(const VehicleSimState& st, Color color) {
    // Blinks when the cam comes in, then stays lit while it is working
    const bool on = st.vtec_on && !(st.vtec_timer < 0.45f && std::fmod(st.vtec_timer, 0.15f) > 0.09f);
    Panel("telltale", Rectangle{-37.0f, -18.0f, 74.0f, 36.0f}, 14.0f);
    const Color ink = on ? Mix(color, WHITE, 0.22f) : Color{58, 61, 68, 255};
    // Two lobes of a camshaft, then the word
    for (const float x : {-23.0f, -15.5f}) {
        const float tip = x < -20.0f ? -7.4f : -5.0f;
        Block({x - 1.0f, tip}, {x - 3.0f, 0.0f}, {x + 3.0f, 0.0f}, {x + 1.0f, tip}, ink);
        Part("disc", Vector2{x, 1.6f}, 7.4f, ink);
    }
    Text("text", "VTEC", 8.0f, 0.0f, 9.6f, ink, 0, on ? 1.0f : 0.0f);
    if (!on) return;
    Bloom({4.0f, 0.0f}, 40.0f, Dim(color, 0.42f));
    Bloom({-19.0f, 0.0f}, 17.0f, Dim(color, 0.35f));
}

}  // namespace drag
