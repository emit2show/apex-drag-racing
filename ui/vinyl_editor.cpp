#include "vinyl_editor.h"
#include "../render/hand_paint.h"
#include "../render/vinyl_art.h"
#include <rlgl.h>
#include "../core/video.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../render/vinyl_art.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

Color OnPaint(const OwnedCar& car) { return Color{car.paint_color.r, car.paint_color.g, car.paint_color.b, 255}; }

std::string ShapeName(const GameDatabase& db, const std::string& id) {
    if (id == VinylLayer::kByHand) return "Pintura manual";
    const VinylShapeDef* s = db.Vinyls().Find(id);
    return s != nullptr ? s->name : id;
}

Color GroupColor(int group) {
    static constexpr Color kTones[VinylLayer::kMaxGroups] = {{255, 196, 60, 255}, {70, 190, 255, 255}, {120, 226, 120, 255}, {255, 112, 160, 255}, {186, 140, 255, 255},
                                                             {255, 142, 70, 255}, {70, 226, 206, 255}, {226, 226, 110, 255}, {200, 206, 220, 255}};
    return kTones[static_cast<size_t>(std::clamp(group, 1, VinylLayer::kMaxGroups) - 1)];
}

int CountGroup(const std::vector<VinylLayer>& layers, int group) {
    return static_cast<int>(std::count_if(layers.begin(), layers.end(), [&](const VinylLayer& v) { return v.group == group; }));
}

// The lowest number that neither a layer nor a rubber is using, 0 when all are taken
int FreeGroup(const std::vector<VinylLayer>& layers) {
    for (int g = 1; g <= VinylLayer::kMaxGroups; ++g) {
        if (std::none_of(layers.begin(), layers.end(), [&](const VinylLayer& v) { return v.group == g || (v.erase && v.erase_group == g); })) return g;
    }
    return 0;
}

std::string RubText(const std::vector<VinylLayer>& layers, const VinylLayer& vl) {
    if (vl.erase_group == 0) return "Apaga tudo por baixo";
    return TextFormat(CountGroup(layers, vl.erase_group) > 0 ? "Apaga só o grupo %d" : "O grupo %d já não existe", vl.erase_group);
}

// Normal layer, rubs out everything, rubs out only group 1, 2... and back to normal
void NextRub(const std::vector<VinylLayer>& layers, VinylLayer& vl, int step) {
    std::vector<int> stops{-1, 0};
    for (int g = 1; g <= VinylLayer::kMaxGroups; ++g) {
        if (CountGroup(layers, g) > 0) stops.push_back(g);
    }
    const auto now = std::find(stops.begin(), stops.end(), vl.erase ? vl.erase_group : -1);
    const int count = static_cast<int>(stops.size());
    const int at = now == stops.end() ? 0 : static_cast<int>(now - stops.begin());
    const int next = stops[static_cast<size_t>((at + step + count) % count)];
    vl.erase = next >= 0;
    vl.erase_group = std::max(0, next);
}

// Slow near the centre of the stick for precision, fast at the edge
float curve(float v) { return v * (0.25f + 0.75f * std::abs(v)); }

// Level or upright, whichever is nearer, turning around the middle of what is seen: with corners out of place, that is not the
// middle of the layer. `length` and `height` are those of the car, in metres.
void Straighten(VinylLayer& vl, float length, float height) {
    float area = 0.0f, mx = 0.0f, my = 0.0f;
    for (int i = 0; i < VinylCorners::COUNT; ++i) {
        const int k = (i + 1) % VinylCorners::COUNT;
        const float ax = vl.corners.X(i) * vl.scale_x * length, ay = vl.corners.Y(i) * vl.scale_y * height;
        const float bx = vl.corners.X(k) * vl.scale_x * length, by = vl.corners.Y(k) * vl.scale_y * height;
        const float piece = ax * by - bx * ay;
        area += piece;
        mx += (ax + bx) * piece / 3.0f;
        my += (ay + by) * piece / 3.0f;
    }
    if (vl.corners.Convex() && std::abs(area) > 1e-6f) {
        mx /= area;
        my /= area;
    } else {
        // Sides that cross take away from each other: the middle of the corners instead
        mx = my = 0.0f;
        for (int i = 0; i < VinylCorners::COUNT; ++i) {
            mx += vl.corners.X(i) * vl.scale_x * length * 0.25f;
            my += vl.corners.Y(i) * vl.scale_y * height * 0.25f;
        }
    }
    const float was = vl.rotation_deg * DEG2RAD;
    vl.rotation_deg = std::remainder(std::round(vl.rotation_deg / 90.0f) * 90.0f, 360.0f);
    const float now = vl.rotation_deg * DEG2RAD;
    vl.pos_x += (mx * (std::cos(was) - std::cos(now)) - my * (std::sin(was) - std::sin(now))) / length;
    vl.pos_y -= (mx * (std::sin(was) - std::sin(now)) + my * (std::cos(was) - std::cos(now))) / height;
}

bool SameColor(const RGBAColor& a, const RGBAColor& b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

// Where a corner of the layer is on the screen, `out` pixels away from its edge
Vector2 CornerOnScreen(const VinylLayer& vl, const CarRenderAnchors& at, int corner, float out) {
    const float a = vl.rotation_deg * DEG2RAD;
    const float x = vl.corners.X(corner) * vl.scale_x * at.body_size.x + ((corner == VinylCorners::TOP_LEFT || corner == VinylCorners::BOTTOM_LEFT) ? -out : out);
    const float y = vl.corners.Y(corner) * vl.scale_y * at.body_size.y + (corner <= VinylCorners::TOP_RIGHT ? -out : out);
    return Vector2{at.body_origin.x + vl.pos_x * at.body_size.x + x * std::cos(a) - y * std::sin(a), at.body_origin.y - vl.pos_y * at.body_size.y + x * std::sin(a) + y * std::cos(a)};
}

// Where a point of the screen falls on the canvas of a layer
Vector2 OnCanvas(const VinylLayer& vl, const CarRenderAnchors& at, Vector2 p) {
    const float a = vl.rotation_deg * DEG2RAD;
    const float px = p.x - (at.body_origin.x + vl.pos_x * at.body_size.x), py = p.y - (at.body_origin.y - vl.pos_y * at.body_size.y);
    float x = (px * std::cos(a) + py * std::sin(a)) / std::max(1.0f, vl.scale_x * at.body_size.x);
    float y = (-px * std::sin(a) + py * std::cos(a)) / std::max(1.0f, vl.scale_y * at.body_size.y);
    if (!vl.corners.Square()) {
        // Undoes the corners out of place, going closer step by step
        const float tx = x, ty = y;
        float u = std::clamp(x + 0.5f, 0.0f, 1.0f), v = std::clamp(y + 0.5f, 0.0f, 1.0f);
        const VinylCorners& c = vl.corners;
        for (int i = 0; i < 24; ++i) {
            const float gx = (1.0f - u) * (1.0f - v) * c.X(0) + u * (1.0f - v) * c.X(1) + u * v * c.X(2) + (1.0f - u) * v * c.X(3) - tx;
            const float gy = (1.0f - u) * (1.0f - v) * c.Y(0) + u * (1.0f - v) * c.Y(1) + u * v * c.Y(2) + (1.0f - u) * v * c.Y(3) - ty;
            const float xu = (1.0f - v) * (c.X(1) - c.X(0)) + v * (c.X(2) - c.X(3)), xv = (1.0f - u) * (c.X(3) - c.X(0)) + u * (c.X(2) - c.X(1));
            const float yu = (1.0f - v) * (c.Y(1) - c.Y(0)) + v * (c.Y(2) - c.Y(3)), yv = (1.0f - u) * (c.Y(3) - c.Y(0)) + u * (c.Y(2) - c.Y(1));
            const float area = xu * yv - xv * yu;
            if (std::abs(area) < 1e-5f || std::abs(gx) + std::abs(gy) < 1e-5f) break;
            u = std::clamp(u - (gx * yv - gy * xv) / area, -1.0f, 2.0f);
            v = std::clamp(v - (gy * xu - gx * yu) / area, -1.0f, 2.0f);
        }
        x = u - 0.5f;
        y = v - 0.5f;
    }
    if (vl.mirrored) x = -x;
    return Vector2{(x + 0.5f) * static_cast<float>(HandPainting::kWide), (y + 0.5f) * static_cast<float>(HandPainting::kTall)};
}

void DrawOutline(const VinylLayer& vl, const CarRenderAnchors& at, Color tone, bool handles) {
    Vector2 p[4];
    for (int i = 0; i < 4; ++i) p[i] = CornerOnScreen(vl, at, i, 5.0f);
    for (int i = 0; i < 4; ++i) {
        DrawLineEx(p[i], p[(i + 1) % 4], handles ? 4.0f : 3.0f, Color{10, 12, 18, 150});
        DrawLineEx(p[i], p[(i + 1) % 4], handles ? 2.0f : 1.4f, tone);
    }
    if (!handles) return;
    for (const Vector2& q : p) DrawCircleV(q, 4.0f, Color{tone.r, tone.g, tone.b, 255});
}

// Colour of a layer. A see-through one lets the squares behind it show
void DrawSwatch(Rectangle r, RGBAColor color) {
    if (color.a < 200) {
        const float half = r.height * 0.5f;
        DrawRectangleRec(r, Color{70, 76, 90, 255});
        for (float x = r.x; x < r.x + r.width; x += half * 2.0f) {
            DrawRectangleRec(Rectangle{x, r.y, std::min(half, r.x + r.width - x), half}, Color{150, 156, 170, 255});
            if (x + half < r.x + r.width) DrawRectangleRec(Rectangle{x + half, r.y + half, std::min(half, r.x + r.width - x - half), half}, Color{150, 156, 170, 255});
        }
    }
    DrawRectangleRec(r, Color{color.r, color.g, color.b, color.a < 200 ? color.a : static_cast<unsigned char>(255)});
    DrawRectangleLinesEx(r, 1.5f, Color{210, 218, 232, 255});
}

void DrawChip(const OwnedCar& car, const VinylLayer& layer, Rectangle r) {
    // On the paint of the car, unless it would not be seen there
    Color back = OnPaint(car);
    const Color ink = layer.color.ToRaylib();
    if (std::abs(back.r - ink.r) + std::abs(back.g - ink.g) + std::abs(back.b - ink.b) < 130) {
        back = ink.r * 3 + ink.g * 6 + ink.b > 1000 ? Color{26, 30, 40, 255} : Color{188, 194, 206, 255};
    }
    // One that rubs out shows the paint of the car through a grey sheet
    DrawRectangleRec(r, layer.erase ? Color{128, 134, 148, 255} : back);
    if (layer.erase) {
        for (float x = r.x + 4.0f; x < r.x + r.width - 8.0f; x += 16.0f) {
            for (int k = 0; k < 2; ++k) DrawRectangleRec(Rectangle{x + 8.0f * static_cast<float>(k), r.y + r.height * 0.5f * static_cast<float>(k), 8.0f, r.height * 0.5f}, Color{154, 160, 174, 255});
        }
    }
    DrawVinylLayerIcon(layer, Rectangle{r.x + 5.0f, r.y + 4.0f, r.width - 10.0f, r.height - 8.0f}, layer.erase ? OnPaint(car) : layer.color.ToRaylib());
    DrawRectangleLinesEx(r, 1.2f, Color{120, 132, 158, 255});
    if (layer.group > 0) DrawRectangleRec(Rectangle{r.x - 6.0f, r.y, 5.0f, r.height}, GroupColor(layer.group));
}

// One line of a list of choices
bool DrawChoice(Rectangle r, const std::string& text, const std::string& value, bool chosen, Color accent) {
    const bool hover = !g_pointer_blocked && CheckCollisionPointRec(GetMousePosition(), r);
    DrawRectangleRec(r, chosen ? Color{36, 56, 88, 245} : (hover ? Color{30, 38, 54, 240} : Color{21, 26, 37, 232}));
    DrawRectangleRec(Rectangle{r.x, r.y, 4.0f, r.height}, accent);
    if (chosen) DrawFocusRow(r);
    const float left = value.empty() ? r.width - 32.0f : r.width * 0.46f;
    DrawTextFit(text, r.x + 18.0f, r.y + r.height * 0.5f - 9.0f, 18, left, RAYWHITE);
    if (!value.empty()) DrawTextFit(value, r.x + r.width * 0.46f + 24.0f, r.y + r.height * 0.5f - 8.0f, 16, r.width * 0.54f - 36.0f, Color{255, 206, 110, 255});
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

constexpr Rectangle kZoomBar{18.0f, 64.0f, 260.0f, 34.0f};    // buttons over the car, while a layer is placed or shaped
constexpr float kWidest = 4.0f;    // times the length of the car
constexpr float kTallest = 12.0f;  // times its height

// A layer can go as far as it likes while a piece of it still touches the car: only the edge of a huge one may be wanted
void KeepOnCar(VinylLayer& vl, float length, float height) {
    const float turn = vl.rotation_deg * DEG2RAD;
    float across = 0.0f, up = 0.0f;
    for (int i = 0; i < VinylCorners::COUNT; ++i) {
        const float x = vl.corners.X(i) * vl.scale_x * length, y = vl.corners.Y(i) * vl.scale_y * height;
        across = std::max(across, std::abs(x * std::cos(turn) - y * std::sin(turn)) / length);
        up = std::max(up, std::abs(x * std::sin(turn) + y * std::cos(turn)) / height);
    }
    const float far_x = std::max(0.10f, across - 0.02f), far_y = std::max(0.10f, up - 0.04f);
    vl.pos_x = std::clamp(vl.pos_x, -far_x, 1.0f + far_x);
    vl.pos_y = std::clamp(vl.pos_y, -far_y, 1.0f + far_y);
}

}  // namespace

void VinylEditor::Reset() {
    mode_ = Mode::LAYERS;
    selected_ = -1;
    color_.Close();
}

bool VinylEditor::Held(Rectangle r) const { return !old_press_ && ButtonHeld(r); }

void VinylEditor::StartPlacing(const OwnedCar& car, bool is_new, int group) {
    mode_ = Mode::PLACE;
    moving_ = group;
    frame_ready_ = false;
    fresh_ = true;
    placing_new_ = is_new;
    shaping_ = painting_ = false;
    dragging_ = false;
    old_press_ = true;
    before_ = car.vinyls;
    if (is_new) before_.pop_back();
}

// Every group in one piece, at the place of its front layer; the chosen layer stays chosen
void VinylEditor::GatherGroups(OwnedCar& car) {
    std::vector<size_t> order;  // from the front to the back
    for (size_t i = car.vinyls.size(); i-- > 0;) {
        if (std::find(order.begin(), order.end(), i) != order.end()) continue;
        order.push_back(i);
        for (size_t k = i; car.vinyls[i].group > 0 && k-- > 0;) {
            if (car.vinyls[k].group == car.vinyls[i].group) order.push_back(k);
        }
    }
    std::vector<VinylLayer> sorted;
    int chosen = -1;
    for (size_t i = order.size(); i-- > 0;) {
        if (static_cast<int>(order[i]) == selected_) chosen = static_cast<int>(sorted.size());
        sorted.push_back(car.vinyls[order[i]]);
    }
    car.vinyls = sorted;
    selected_ = chosen;
}

// Swaps the block of the chosen layer (its group, or itself) with the one over it (+1) or under it (-1)
bool VinylEditor::MoveBlock(OwnedCar& car, int step) {
    const int count = static_cast<int>(car.vinyls.size());
    auto grown = [&](int i, int way) {
        const int g = car.vinyls[static_cast<size_t>(i)].group;
        while (g > 0 && i + way >= 0 && i + way < count && car.vinyls[static_cast<size_t>(i + way)].group == g) i += way;
        return i;
    };
    const int lo = grown(selected_, -1), hi = grown(selected_, +1);
    if (step > 0 ? hi + 1 >= count : lo == 0) return false;
    const auto from = car.vinyls.begin();
    if (step > 0) {
        const int end = grown(hi + 1, +1);
        std::rotate(from + lo, from + hi + 1, from + end + 1);
        selected_ += end - hi;
    } else {
        const int start = grown(lo - 1, -1);
        std::rotate(from + start, from + lo, from + hi + 1);
        selected_ -= lo - start;
    }
    return true;
}

void VinylEditor::DropTrial(OwnedCar& car) {
    if (mode_ != Mode::LIVERIES) return;
    GameDatabase::PaintWith(car, was_);
    mode_ = Mode::LAYERS;
}

void VinylEditor::DrawLiveries(const GameDatabase& db, OwnedCar& car, const std::set<std::string>& won, std::vector<LiveryDef>& own, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, Rectangle panel) {
    const std::vector<RollClassDef>& classes = db.RollClasses();
    if (classes.empty()) return;
    // First those of the player, then the free ones, then the bosses of each class, then the two themed packs
    const int n_cls = static_cast<int>(classes.size());
    const int tab_street = n_cls + 2;
    const int tab_neon = n_cls + 3;
    const int total = n_cls + 4;
    const int class_before = livery_class_;
    if (in.tab_prev) livery_class_ = (livery_class_ + total - 1) % total;
    if (in.tab_next) livery_class_ = (livery_class_ + 1) % total;

    DrawText("PINTURAS COMPLETAS", static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, Color{250, 210, 60, 255});
    const std::string have = TextFormat("Tens %zu de %zu", won.size() + static_cast<size_t>(std::count_if(db.Liveries().begin(), db.Liveries().end(), [](const LiveryDef& l) { return l.free; })), db.Liveries().size());
    DrawText(have.c_str(), static_cast<int>(panel.x + panel.width - 18.0f) - MeasureText(have.c_str(), 16), static_cast<int>(panel.y + 17), 16, Color{190, 204, 228, 255});

    // Proportional tab widths so multi-letter labels ("Minhas", "Livres") stay crisp
    float weight_sum = 0.0f;
    std::vector<float> weights(static_cast<size_t>(total), 1.0f);
    weights[0] = 1.65f;
    weights[1] = 1.55f;
    weights[static_cast<size_t>(tab_street)] = 1.35f;
    weights[static_cast<size_t>(tab_neon)] = 1.35f;
    for (float w : weights) weight_sum += w;
    float tx = panel.x + 14.0f;
    const float usable = panel.width - 28.0f;
    for (int i = 0; i < total; ++i) {
        const float w = usable * (weights[static_cast<size_t>(i)] / weight_sum);
        const char* lbl = i == 0 ? "Minhas" : (i == 1 ? "Livres" : (i == tab_street ? "Rua" : (i == tab_neon ? "Néon" : classes[static_cast<size_t>(i - 2)].class_name.c_str())));
        const Color accent = i == tab_street ? Color{240, 174, 34, 255} : (i == tab_neon ? Color{224, 48, 58, 255} : Color{42, 138, 245, 255});
        if (DrawInteractiveButton(Rectangle{tx, panel.y + 44.0f, w - 4.0f, 34.0f}, lbl, i == livery_class_, accent)) livery_class_ = i;
        tx += w;
    }

    std::vector<const LiveryDef*> shown;
    const RollClassDef* const cls = (livery_class_ > 1 && livery_class_ < tab_street) ? &classes[static_cast<size_t>(livery_class_ - 2)] : nullptr;
    const bool drawer = livery_class_ == 0;  // where the player keeps his own
    if (cls != nullptr) {
        for (const RollBossDef& b : cls->bosses) {
            if (const LiveryDef* l = db.FindLivery(b.rival.livery)) shown.push_back(l);
        }
    } else if (drawer) {
        for (const LiveryDef& l : own) shown.push_back(&l);
        if (own.size() < kMaxOwn) shown.push_back(&was_);  // the last place keeps the paint this car came with
    } else if (livery_class_ == tab_street || livery_class_ == tab_neon) {
        const std::string want_pack = livery_class_ == tab_street ? "rua" : "neon";
        for (const LiveryDef& l : db.Liveries()) {
            if (l.pack == want_pack) shown.push_back(&l);
        }
    } else {
        for (const LiveryDef& l : db.Liveries()) {
            if (l.free && l.pack.empty()) shown.push_back(&l);
        }
    }
    if (shown.empty()) return;
    const int n = static_cast<int>(shown.size());
    const int cols = n > 12 ? 4 : 3;
    if (livery_class_ != class_before) livery_ = 0;
    const int before = livery_;
    if (in.nav_left) livery_ = std::max(0, livery_ - 1);
    if (in.nav_right) livery_ = std::min(n - 1, livery_ + 1);
    if (in.nav_up && livery_ >= cols) livery_ -= cols;
    if (in.nav_down) livery_ = std::min(n - 1, livery_ + cols);
    livery_ = std::clamp(livery_, 0, n - 1);

    // The same car in every picture, so what changes is the paint
    const float cw = (panel.width - 28.0f) / static_cast<float>(cols);
    const float ch = 336.0f / std::max(3.0f, std::ceil(static_cast<float>(n) / static_cast<float>(cols)));
    const CarDef* cdef = db.FindCar(car.car_id);
    for (int i = 0; i < n; ++i) {
        const LiveryDef* l = shown[static_cast<size_t>(i)];
        if (cdef == nullptr) continue;
        const Rectangle r{panel.x + 14.0f + cw * static_cast<float>(i % cols), panel.y + 86.0f + ch * static_cast<float>(i / cols), cw - 6.0f, ch - 6.0f};
        const bool mine = drawer || l->free || won.count(l->id) > 0;
        DrawRectangleRec(r, i == livery_ ? Color{44, 76, 122, 255} : Color{24, 30, 43, 255});
        OwnedCar model = car;
        GameDatabase::PaintWith(model, *l);
        model.neon_enabled = false;
        CarRenderPose pose;
        pose.px_per_meter = std::min(38.0f, (r.width - 16.0f) / cdef->visual.length_m);
        pose.rear_bumper_screen_x = r.x + (r.width - cdef->visual.length_m * pose.px_per_meter) * 0.5f;
        pose.ground_screen_y = r.y + ch - 28.0f;
        pose.headlights_on = false;
        renderer.DrawCar(db, model, pose);
        if (!mine) DrawRectangleRec(r, Color{12, 15, 23, 176});
        const bool blank = l == &was_;
        if (blank) DrawRectangleRec(r, Color{12, 15, 23, 120});
        DrawTextCentered(blank ? std::string("+ Guardar a deste carro") : l->name, r.x + r.width * 0.5f, r.y + ch - 23.0f, 14, r.width - 10.0f, blank ? Color{110, 236, 140, 255} : (mine ? RAYWHITE : Color{150, 162, 186, 255}));
        if (mine && !drawer) DrawOwnedTick(Vector2{r.x + r.width - 14.0f, r.y + 14.0f});
        if (i == livery_) DrawFocusRow(r);
        if (!g_pointer_blocked && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r)) livery_ = i;
    }
    if (livery_ != before || livery_class_ != class_before) audio.TriggerUiClick();

    // The big car tries it on, won or not
    const LiveryDef* const l = shown[static_cast<size_t>(livery_)];
    GameDatabase::PaintWith(car, *l);
    const bool mine = drawer || l->free || won.count(l->id) > 0;
    const bool keep = l == &was_;
    const float ty = panel.y + 86.0f + 336.0f + 2.0f;
    DrawTextFit(keep ? std::string("Guarda a pintura deste carro") : (drawer ? TextFormat("%s: %zu vinis", l->name.c_str(), l->layers.size()) : l->name + ": " + l->text), panel.x + 18.0f, ty, 17, panel.width - 36.0f, RAYWHITE);
    DrawTextFit(keep ? std::string("Fica aqui para a pores noutros carros: cor, acabamento e vinis.") : mine ? std::string("Troca a cor e os vinis que o carro tem. Depois podes mexer em cada camada.") : "Ganha-se a " + cls->bosses[static_cast<size_t>(livery_)].rival.name + ", no Arranque Lançado, classe " + cls->class_name + ".",
                panel.x + 18.0f, ty + 23.0f, 15, panel.width - 36.0f, mine ? Color{170, 184, 210, 255} : Color{255, 196, 96, 255});

    const float by = panel.y + panel.height - 58.0f;
    const bool pad = in.using_gamepad;
    const bool can_drop = drawer && !keep;
    const char* const label = keep ? (pad ? "[A] Guardar esta pintura" : "Guardar esta pintura") : (mine ? (pad ? "[A] Pintar o carro" : "Pintar o carro") : "Ainda não é tua");
    const bool drop = can_drop && (DrawInteractiveButton(Rectangle{panel.x + 18.0f + panel.width * 0.40f, by, panel.width * 0.22f - 4.0f, 44.0f}, pad ? "[Y] Apagar" : "Apagar", false, Color{176, 46, 50, 255}) || in.y_pressed);
    const bool use = DrawInteractiveButton(Rectangle{panel.x + 14.0f, by, panel.width * (can_drop ? 0.40f : 0.62f), 44.0f}, label, mine, mine ? Color{38, 155, 85, 255} : Color{50, 56, 68, 255});
    const bool leave = DrawInteractiveButton(Rectangle{panel.x + 24.0f + panel.width * 0.62f, by, panel.width * 0.38f - 38.0f, 44.0f}, pad ? "[B] Deixar estar" : "Deixar estar", false, Color{62, 76, 102, 255});
    if (fresh_) {
        fresh_ = false;
        return;
    }
    if (leave || in.cancel) {
        DropTrial(car);
        fresh_ = true;
        audio.TriggerUiClick();
    } else if (drop) {
        own.erase(own.begin() + livery_);
        changed_ = true;
        audio.TriggerUiClick();
    } else if (keep && (use || in.confirm)) {
        // The first number that is not taken
        LiveryDef kept = was_;
        kept.id = "own";
        kept.free = true;
        for (int k = 1; kept.name.empty(); ++k) {
            const std::string name = TextFormat("Pintura %d", k);
            if (std::none_of(own.begin(), own.end(), [&](const LiveryDef& o) { return o.name == name; })) kept.name = name;
        }
        own.push_back(kept);
        changed_ = true;
        audio.TriggerShift(0.4f);
    } else if (mine && (use || in.confirm)) {
        mode_ = Mode::LAYERS;
        selected_ = -1;
        fresh_ = true;
        audio.TriggerShift(0.4f);
    }
}

void VinylEditor::DrawPanel(const GameDatabase& db, OwnedCar& car, const std::set<std::string>& won, std::vector<LiveryDef>& own, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, Rectangle panel) {
    if (mode_ == Mode::LIVERIES) DrawLiveries(db, car, won, own, in, audio, renderer, panel);
    else if (mode_ == Mode::CATALOG) DrawCatalog(db, car, in, audio, panel);
    else if (mode_ == Mode::GROUP) DrawGroup(car, in, audio, panel);
    else if (mode_ == Mode::PICK) DrawPick(db, car, in, audio, panel);
    else DrawLayers(db, car, in, audio, panel);
}

void VinylEditor::DrawLayers(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const int count = static_cast<int>(car.vinyls.size());
    selected_ = std::clamp(selected_, -1, count - 1);

    DrawText(TextFormat("CAMADAS  %d/%d", count, kMaxLayers), static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, Color{250, 210, 60, 255});
    DrawText("A de cima fica à frente", static_cast<int>(panel.x + panel.width - 18.0f - MeasureText("A de cima fica à frente", 15)), static_cast<int>(panel.y + 18), 15, Color{150, 164, 190, 255});

    // The list runs from the front layer to the back one, with "new" above them all
    const int row = selected_ < 0 ? 0 : count - selected_;
    int want = row;
    if (in.nav_up) want = std::max(0, row - 1);
    if (in.nav_down) want = std::min(count, row + 1);
    if (want != row) {
        selected_ = want == 0 ? -1 : count - want;
        audio.TriggerUiClick();
    }

    const float third = (panel.width - 28.0f) / 3.0f;
    const auto top_place = [&](int i) { return Rectangle{panel.x + 14.0f + third * static_cast<float>(i), panel.y + 46.0f, third - (i < 2 ? 6.0f : 0.0f), 46.0f}; };
    bool open_catalog = DrawInteractiveButton(top_place(0), "+ NOVO VINIL", selected_ < 0 && !new_by_hand_, Color{38, 155, 85, 255});
    bool open_painting = DrawInteractiveButton(top_place(1), "PINTAR À MÃO", selected_ < 0 && new_by_hand_, Color{226, 120, 40, 255});
    const bool open_liveries = DrawInteractiveButton(top_place(2), in.using_gamepad ? "[+] PINTURAS" : "PINTURAS", false, Color{150, 70, 190, 255}) || in.plus_pressed;
    if (selected_ < 0) {
        if (in.nav_left || in.nav_right) {
            if (new_by_hand_ != in.nav_right) audio.TriggerUiClick();
            new_by_hand_ = in.nav_right;
        }
        DrawFocusRow(top_place(new_by_hand_ ? 1 : 0));
    }

    constexpr int kVisible = 6;
    const int current = selected_ < 0 ? 0 : count - 1 - selected_;
    const int first = std::clamp(current - kVisible / 2, 0, std::max(0, count - kVisible));
    for (int i = 0; i < kVisible && first + i < count; ++i) {
        const int layer = count - 1 - (first + i);
        const VinylLayer& vl = car.vinyls[static_cast<size_t>(layer)];
        const Rectangle r{panel.x + 14.0f, panel.y + 100.0f + static_cast<float>(i) * 52.0f, panel.width - 28.0f, 47.0f};
        const bool hover = !g_pointer_blocked && CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRec(r, layer == selected_ ? Color{36, 56, 88, 245} : (hover ? Color{30, 38, 54, 240} : Color{21, 26, 37, 232}));
        if (layer == selected_) DrawFocusRow(r);
        DrawChip(car, vl, Rectangle{r.x + 7.0f, r.y + 5.0f, 76.0f, 37.0f});
        DrawText(TextFormat("%d", first + i + 1), static_cast<int>(r.x + 96), static_cast<int>(r.y + 15), 17, Color{150, 164, 190, 255});
        DrawTextFit(ShapeName(db, vl.shape), r.x + 126.0f, r.y + 14.0f, 18, 210.0f, RAYWHITE);
        if (vl.erase) DrawTextFit(RubText(car.vinyls, vl), r.x + 346.0f, r.y + 15.0f, 15, r.width - 356.0f, Color{170, 184, 210, 255});
        else DrawSwatch(Rectangle{r.x + r.width - 104.0f, r.y + 10.0f, 84.0f, 27.0f}, vl.color);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            selected_ = layer;
            audio.TriggerUiClick();
        }
    }
    if (count == 0) {
        DrawTextCentered("Ainda não há vinis neste carro.", panel.x + panel.width * 0.5f, panel.y + 190.0f, 19, panel.width - 60.0f, Color{190, 204, 228, 255});
        DrawTextCentered("Escolhe um no catálogo e coloca-o onde quiseres.", panel.x + panel.width * 0.5f, panel.y + 218.0f, 16, panel.width - 60.0f, Color{150, 164, 190, 255});
    } else if (count > kVisible) {
        const float track = static_cast<float>(kVisible) * 52.0f - 6.0f;
        const float size = track * static_cast<float>(kVisible) / static_cast<float>(count);
        const float at = (track - size) * static_cast<float>(first) / static_cast<float>(count - kVisible);
        DrawRectangleRec(Rectangle{panel.x + panel.width - 9.0f, panel.y + 100.0f + at, 4.0f, size}, Color{110, 126, 158, 255});
    }

    // Actions on the chosen layer
    const float by = panel.y + panel.height - 58.0f;
    const int group = selected_ >= 0 ? car.vinyls[static_cast<size_t>(selected_)].group : 0;
    const std::string group_text = (in.using_gamepad ? "[>] " : "") + (group > 0 ? std::string(TextFormat("Grupo %d: %d camadas", group, CountGroup(car.vinyls, group))) : std::string("Juntar em grupo"));
    const bool open_group = selected_ >= 0 && (DrawInteractiveButton(Rectangle{panel.x + 14.0f, by - 48.0f, panel.width - 34.0f, 40.0f}, group_text.c_str(), false, group > 0 ? GroupColor(group) : Color{44, 118, 226, 255}) || in.nav_right);
    const float bw = (panel.width - 28.0f) / 5.0f;
    const bool pad = in.using_gamepad;
    const bool has = selected_ >= 0;
    auto action = [&](int slot, const char* pad_label, const char* label, Color c) {
        return DrawInteractiveButton(Rectangle{panel.x + 14.0f + bw * static_cast<float>(slot), by, bw - 6.0f, 44.0f}, pad ? pad_label : label, false,
                                     has ? c : Color{50, 56, 68, 255}) && has;
    };
    const bool edit = action(0, "[A] Editar", "Editar", Color{44, 118, 226, 255});
    const bool copy = action(1, "[X] Copiar", "Copiar", Color{44, 118, 226, 255});
    const bool remove = action(2, "[Y] Apagar", "Apagar", Color{176, 46, 50, 255});
    const bool forward = action(3, "[ZL] Subir", "Subir", Color{70, 84, 116, 255});
    const bool back = action(4, "[ZR] Descer", "Descer", Color{70, 84, 116, 255});

    if (fresh_) {
        fresh_ = false;
        return;
    }
    if (open_liveries) {
        was_ = LiveryDef{"", "", "", car.paint_color, car.paint_finish, car.pearl_color, car.vinyls, false, ""};
        mode_ = Mode::LIVERIES;
        fresh_ = true;
        audio.TriggerUiClick();
        return;
    }
    if (open_painting || (in.confirm && !has && new_by_hand_)) {
        const CarDef* def = db.FindCar(car.car_id);
        if (count >= kMaxLayers || def == nullptr) return;
        StartPainting(car, *def, true);
        audio.TriggerUiClick();
        return;
    }
    if (open_catalog || (in.confirm && !has)) {
        if (count >= kMaxLayers) return;
        mode_ = Mode::CATALOG;
        fresh_ = true;
        audio.TriggerUiClick();
        return;
    }
    if (!has) return;
    const size_t at = static_cast<size_t>(selected_);
    if (open_group) {
        if (group > 0) {
            mode_ = Mode::GROUP;
            choice_ = 0;
        } else if (!StartPicking(car, FreeGroup(car.vinyls))) {
            return;
        }
        fresh_ = true;
        audio.TriggerUiClick();
    } else if (edit || in.confirm) {
        const CarDef* def = db.FindCar(car.car_id);
        if (car.vinyls[at].painting != nullptr && def != nullptr) StartPainting(car, *def, false);
        else StartPlacing(car, false);
        audio.TriggerUiClick();
    } else if ((copy || in.x_pressed) && count < kMaxLayers) {
        VinylLayer twin = car.vinyls[at];
        twin.pos_x += 0.03f;
        twin.pos_y += twin.pos_y > 0.1f ? -0.04f : 0.04f;
        car.vinyls.insert(car.vinyls.begin() + selected_ + 1, twin);
        ++selected_;
        audio.TriggerUiClick();
    } else if (remove || in.y_pressed) {
        car.vinyls.erase(car.vinyls.begin() + selected_);
        selected_ = std::min(selected_, static_cast<int>(car.vinyls.size()) - 1);
        audio.TriggerUiClick();
    } else if (forward || in.subtab_prev || back || in.subtab_next) {
        // Inside its group a layer changes places with the next one; alone, it steps over whole groups
        const int step = (forward || in.subtab_prev) ? 1 : -1;
        const int next = selected_ + step;
        if (group > 0) {
            if (next < 0 || next >= count || car.vinyls[static_cast<size_t>(next)].group != group) return;
            std::swap(car.vinyls[at], car.vinyls[static_cast<size_t>(next)]);
            selected_ = next;
        } else if (!MoveBlock(car, step)) {
            return;
        }
        audio.TriggerUiClick();
    }
}

bool VinylEditor::StartPicking(const OwnedCar& car, int group) {
    if (group == 0) return false;
    mode_ = Mode::PICK;
    group_ = group;
    picked_.assign(car.vinyls.size(), false);
    for (size_t i = 0; i < car.vinyls.size(); ++i) picked_[i] = car.vinyls[i].group == group;
    if (selected_ >= 0) picked_[static_cast<size_t>(selected_)] = true;
    return true;
}

void VinylEditor::DrawPick(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const int count = static_cast<int>(car.vinyls.size());
    if (count == 0 || picked_.size() != car.vinyls.size()) {
        mode_ = Mode::LAYERS;
        return;
    }
    selected_ = std::clamp(selected_, 0, count - 1);
    DrawText(TextFormat("CAMADAS DO GRUPO %d", group_), static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, GroupColor(group_));
    DrawTextFit("Marca as que queres juntas. Ficam seguidas, no lugar da que estiver mais acima.", panel.x + 18.0f, panel.y + 42.0f, 15, panel.width - 36.0f, Color{170, 184, 210, 255});
    if (in.nav_up && selected_ + 1 < count) {
        ++selected_;
        audio.TriggerUiClick();
    }
    if (in.nav_down && selected_ > 0) {
        --selected_;
        audio.TriggerUiClick();
    }

    constexpr int kVisible = 7;
    const int first = std::clamp(count - 1 - selected_ - kVisible / 2, 0, std::max(0, count - kVisible));
    int flip = -1;
    for (int i = 0; i < kVisible && first + i < count; ++i) {
        const int layer = count - 1 - (first + i);
        const VinylLayer& vl = car.vinyls[static_cast<size_t>(layer)];
        const bool on = picked_[static_cast<size_t>(layer)];
        const Rectangle r{panel.x + 14.0f, panel.y + 72.0f + static_cast<float>(i) * 52.0f, panel.width - 28.0f, 47.0f};
        const bool hover = !g_pointer_blocked && CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRec(r, on ? Color{34, 62, 56, 245} : (hover ? Color{30, 38, 54, 240} : Color{21, 26, 37, 232}));
        if (layer == selected_) DrawFocusRow(r);
        DrawRectangleLinesEx(Rectangle{r.x + 12.0f, r.y + 12.0f, 23.0f, 23.0f}, 2.0f, on ? GroupColor(group_) : Color{120, 132, 158, 255});
        if (on) DrawRectangleRec(Rectangle{r.x + 17.0f, r.y + 17.0f, 13.0f, 13.0f}, GroupColor(group_));
        DrawChip(car, vl, Rectangle{r.x + 54.0f, r.y + 5.0f, 76.0f, 37.0f});
        DrawTextFit(ShapeName(db, vl.shape), r.x + 146.0f, r.y + 14.0f, 18, 190.0f, RAYWHITE);
        const bool elsewhere = vl.group > 0 && vl.group != group_;
        if (elsewhere || vl.erase) {
            const std::string note = !elsewhere ? RubText(car.vinyls, vl) : std::string(TextFormat(on ? "Sai do grupo %d" : "Está no grupo %d", vl.group));
            DrawTextFit(note, r.x + 346.0f, r.y + 15.0f, 15, r.width - 356.0f, Color{170, 184, 210, 255});
        } else {
            DrawSwatch(Rectangle{r.x + r.width - 104.0f, r.y + 10.0f, 84.0f, 27.0f}, vl.color);
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            selected_ = layer;
            flip = layer;
        }
    }

    const float by = panel.y + panel.height - 58.0f;
    const float bw = (panel.width - 28.0f) / 3.0f;
    const bool pad = in.using_gamepad;
    const bool mark = DrawInteractiveButton(Rectangle{panel.x + 14.0f, by, bw - 6.0f, 44.0f}, pad ? "[A] Marcar" : "Marcar", false, Color{44, 118, 226, 255});
    const bool done = DrawInteractiveButton(Rectangle{panel.x + 14.0f + bw, by, bw - 6.0f, 44.0f}, pad ? "[X] Concluir" : "Concluir", true, Color{38, 155, 85, 255}) || in.x_pressed;
    const bool leave = DrawInteractiveButton(Rectangle{panel.x + 14.0f + bw * 2.0f, by, bw - 6.0f, 44.0f}, pad ? "[B] Cancelar" : "Cancelar", false, Color{62, 76, 102, 255}) || in.cancel;
    if (fresh_) {
        fresh_ = false;
        return;
    }
    if (mark || in.confirm) flip = selected_;
    if (flip >= 0) {
        picked_[static_cast<size_t>(flip)] = !picked_[static_cast<size_t>(flip)];
        audio.TriggerUiClick();
    } else if (done) {
        for (size_t i = 0; i < car.vinyls.size(); ++i) {
            if (picked_[i]) car.vinyls[i].group = group_;
            else if (car.vinyls[i].group == group_) car.vinyls[i].group = 0;
        }
        GatherGroups(car);
        mode_ = Mode::LAYERS;
        fresh_ = true;
        audio.TriggerShift(0.4f);
    } else if (leave) {
        mode_ = Mode::LAYERS;
        fresh_ = true;
        audio.TriggerUiClick();
    }
}

void VinylEditor::DrawGroup(OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const int group = selected_ >= 0 && selected_ < static_cast<int>(car.vinyls.size()) ? car.vinyls[static_cast<size_t>(selected_)].group : 0;
    if (group == 0) {
        mode_ = Mode::LAYERS;
        return;
    }
    const int size = CountGroup(car.vinyls, group);
    const Color tone = GroupColor(group);
    const VinylLayer& first = *std::find_if(car.vinyls.begin(), car.vinyls.end(), [&](const VinylLayer& v) { return v.group == group; });
    const bool all_rub = std::all_of(car.vinyls.begin(), car.vinyls.end(), [&](const VinylLayer& v) { return v.group != group || (v.erase && v.erase_group == first.erase_group); });
    const bool none_rub = std::none_of(car.vinyls.begin(), car.vinyls.end(), [&](const VinylLayer& v) { return v.group == group && v.erase; });

    DrawText(TextFormat("GRUPO %d", group), static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, tone);
    const char* const amount = TextFormat(size == 1 ? "%d camada" : "%d camadas", size);
    DrawText(amount, static_cast<int>(panel.x + panel.width - 18.0f) - MeasureText(amount, 16), static_cast<int>(panel.y + 17), 16, Color{190, 204, 228, 255});

    enum : int { MOVE, MEMBERS, RUB, COPY, UP, DOWN, SPLIT, REMOVE, CHOICES };
    const std::string names[CHOICES] = {"Mexer no grupo todo", "Escolher as camadas", "Usar como borracha", "Copiar o grupo", "Subir o grupo", "Descer o grupo", "Separar as camadas", "Apagar o grupo"};
    const std::string rub = none_rub ? "Não" : (all_rub ? RubText(car.vinyls, first) : "Só algumas camadas");
    if (in.nav_up) choice_ = (choice_ + CHOICES - 1) % CHOICES;
    if (in.nav_down) choice_ = (choice_ + 1) % CHOICES;
    if (in.nav_up || in.nav_down) audio.TriggerUiClick();
    int go = -1;
    for (int i = 0; i < CHOICES; ++i) {
        const Rectangle r{panel.x + 14.0f, panel.y + 48.0f + static_cast<float>(i) * 48.0f, panel.width - 28.0f, 43.0f};
        if (DrawChoice(r, names[i], i == RUB ? rub : std::string(), i == choice_, i == REMOVE ? Color{176, 46, 50, 255} : tone)) go = choice_ = i;
    }
    const float by = panel.y + panel.height - 58.0f;
    const bool pad = in.using_gamepad;
    const bool use = DrawInteractiveButton(Rectangle{panel.x + 14.0f, by, panel.width * 0.62f, 44.0f}, choice_ == RUB ? (pad ? "[A] Mudar o que apaga" : "Mudar o que apaga") : (pad ? "[A] Escolher" : "Escolher"), true, Color{38, 155, 85, 255});
    const bool leave = DrawInteractiveButton(Rectangle{panel.x + 24.0f + panel.width * 0.62f, by, panel.width * 0.38f - 38.0f, 44.0f}, pad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});
    if (fresh_) {
        fresh_ = false;
        return;
    }
    if (leave || in.cancel) {
        mode_ = Mode::LAYERS;
        fresh_ = true;
        audio.TriggerUiClick();
        return;
    }
    if (use || in.confirm) go = choice_;
    const int step = choice_ != RUB ? 0 : (in.nav_right || go == RUB ? 1 : (in.nav_left ? -1 : 0));
    if (go < 0 && step == 0) return;
    if (step != 0) {
        VinylLayer model;
        model.erase = all_rub;
        model.erase_group = all_rub ? first.erase_group : 0;
        NextRub(car.vinyls, model, step);
        for (VinylLayer& v : car.vinyls) {
            if (v.group != group) continue;
            v.erase = model.erase;
            v.erase_group = model.erase_group;
        }
    } else if (go == MOVE) {
        StartPlacing(car, false, group);
    } else if (go == MEMBERS) {
        if (StartPicking(car, group)) fresh_ = true;
    } else if (go == COPY) {
        const int twin = FreeGroup(car.vinyls);
        if (twin == 0 || static_cast<int>(car.vinyls.size()) + size > kMaxLayers) return;
        std::vector<VinylLayer> copy;
        size_t top = 0;
        for (size_t i = 0; i < car.vinyls.size(); ++i) {
            if (car.vinyls[i].group != group) continue;
            copy.push_back(car.vinyls[i]);
            copy.back().group = twin;
            copy.back().pos_x += 0.03f;
            copy.back().pos_y -= 0.04f;
            if (copy.back().erase_group == group) copy.back().erase_group = twin;  // a rubber of its own keeps to its own
            top = i;
        }
        car.vinyls.insert(car.vinyls.begin() + static_cast<std::ptrdiff_t>(top) + 1, copy.begin(), copy.end());
        selected_ = static_cast<int>(top + copy.size());
        mode_ = Mode::LAYERS;
        fresh_ = true;
    } else if (go == UP || go == DOWN) {
        if (!MoveBlock(car, go == UP ? 1 : -1)) return;
    } else if (go == SPLIT) {
        for (VinylLayer& v : car.vinyls) {
            if (v.group == group) v.group = 0;
        }
        mode_ = Mode::LAYERS;
        fresh_ = true;
    } else if (go == REMOVE) {
        car.vinyls.erase(std::remove_if(car.vinyls.begin(), car.vinyls.end(), [&](const VinylLayer& v) { return v.group == group; }), car.vinyls.end());
        selected_ = std::min(selected_, static_cast<int>(car.vinyls.size()) - 1);
        mode_ = Mode::LAYERS;
        fresh_ = true;
    }
    audio.TriggerUiClick();
}

void VinylEditor::DrawCatalog(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const VinylCatalog& catalog = db.Vinyls();
    const int categories = static_cast<int>(catalog.categories.size());
    if (categories == 0) return;
    const int before = category_;
    if (in.tab_prev) category_ = (category_ + categories - 1) % categories;
    if (in.tab_next) category_ = (category_ + 1) % categories;

    DrawText("ESCOLHE O VINIL", static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, Color{250, 210, 60, 255});
    const char* hint = in.using_gamepad ? "[L] [R] categoria" : "";
    look::Text(hint, panel.x + panel.width - 18.0f - look::TextWidth(hint, 15), panel.y + 18.0f, 15, Color{150, 164, 190, 255});
    const int per_row = (categories + 1) / 2;
    const float tw = (panel.width - 28.0f) / static_cast<float>(per_row);
    for (int i = 0; i < categories; ++i) {
        const Rectangle r{panel.x + 14.0f + tw * static_cast<float>(i % per_row), panel.y + 44.0f + 36.0f * static_cast<float>(i / per_row), tw - 6.0f, 31.0f};
        if (DrawInteractiveButton(r, catalog.categories[static_cast<size_t>(i)].second.c_str(), i == category_)) category_ = i;
    }
    if (category_ != before) {
        cursor_ = 0;
        audio.TriggerUiClick();
    }

    std::vector<const VinylShapeDef*> list;
    for (const auto& s : catalog.shapes) {
        if (s.category == catalog.categories[static_cast<size_t>(category_)].first) list.push_back(&s);
    }
    if (list.empty()) return;
    constexpr int kRows = 4;
    const int n = static_cast<int>(list.size());
    // Long shapes get wider places
    const auto lengthy = std::count_if(list.begin(), list.end(), [](const VinylShapeDef* d) { return d->width_m > d->height_m * 2.0f; });
    const int cols = lengthy * 2 > n ? 4 : 6;
    const int moved = cursor_;
    if (in.nav_left) cursor_ = std::max(0, cursor_ - 1);
    if (in.nav_right) cursor_ = std::min(n - 1, cursor_ + 1);
    if (in.nav_up && cursor_ >= cols) cursor_ -= cols;
    if (in.nav_down) cursor_ = cursor_ + cols < n ? cursor_ + cols : (cursor_ / cols < (n - 1) / cols ? n - 1 : cursor_);
    if (cursor_ != moved) audio.TriggerUiClick();
    cursor_ = std::clamp(cursor_, 0, n - 1);

    const int top = std::clamp(cursor_ / cols - kRows + 2, 0, std::max(0, (n - 1) / cols - kRows + 1));
    const float cell = (panel.width - 28.0f) / static_cast<float>(cols);
    const float ch = 80.0f;
    int picked = -1;
    for (int i = 0; i < cols * kRows; ++i) {
        const int k = top * cols + i;
        if (k >= n) break;
        const Rectangle r{panel.x + 14.0f + static_cast<float>(i % cols) * cell, panel.y + 124.0f + static_cast<float>(i / cols) * ch, cell - 6.0f, ch - 6.0f};
        DrawRectangleRec(r, k == cursor_ ? Color{44, 76, 122, 255} : Color{24, 30, 43, 255});
        DrawVinylIcon(list[static_cast<size_t>(k)]->id, Rectangle{r.x + 9.0f, r.y + 9.0f, r.width - 18.0f, r.height - 18.0f}, Color{238, 242, 250, 255});
        if (k == cursor_) DrawFocusRow(r);
        if (!g_pointer_blocked && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r)) {
            if (cursor_ == k) picked = k;
            cursor_ = k;
        }
    }
    const VinylShapeDef& def = *list[static_cast<size_t>(cursor_)];
    DrawTextCentered(def.name, panel.x + panel.width * 0.5f, panel.y + 124.0f + ch * kRows + 6.0f, 19, panel.width - 40.0f, RAYWHITE);
    const float by = panel.y + panel.height - 58.0f;
    const float third = (panel.width - 28.0f) / 10.0f;
    const bool use = DrawInteractiveButton(Rectangle{panel.x + 14.0f, by, third * 4.0f - 6.0f, 44.0f}, in.using_gamepad ? "[A] Colocar no carro" : "Colocar no carro", true, Color{38, 155, 85, 255});
    const bool rub = DrawInteractiveButton(Rectangle{panel.x + 14.0f + third * 4.0f, by, third * 3.7f - 6.0f, 44.0f}, in.using_gamepad ? "[X] Usar para apagar" : "Usar para apagar", false, Color{200, 112, 30, 255}) || in.x_pressed;
    const bool leave = DrawInteractiveButton(Rectangle{panel.x + 14.0f + third * 7.7f, by, third * 2.3f, 44.0f}, in.using_gamepad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});

    if (fresh_) {
        fresh_ = false;
        return;
    }
    if (leave || in.cancel) {
        mode_ = Mode::LAYERS;
        audio.TriggerUiClick();
    } else if (use || rub || in.confirm || picked >= 0) {
        const CarDef* cdef = db.FindCar(car.car_id);
        if (cdef == nullptr) return;
        VinylLayer vl;
        vl.shape = def.id;
        vl.erase = rub;
        vl.scale_x = std::min(1.0f, def.width_m / cdef->visual.length_m);
        vl.scale_y = def.height_m / cdef->visual.height_m;
        vl.pos_x = 0.50f;
        vl.pos_y = 0.45f;
        // Keep working with the same colour as the last layer
        const auto last = std::find_if(car.vinyls.rbegin(), car.vinyls.rend(), [](const VinylLayer& v) { return !v.erase; });
        if (last != car.vinyls.rend()) vl.color = last->color;
        else if (car.paint_color.r + car.paint_color.g + car.paint_color.b > 480) vl.color = RGBAColor{16, 17, 20, 255};
        car.vinyls.push_back(vl);
        selected_ = static_cast<int>(car.vinyls.size()) - 1;
        StartPlacing(car, true);
        audio.TriggerUiClick();
    }
}

void VinylEditor::DrawSelection(const OwnedCar& car, const CarRenderAnchors& at) const {
    if (selected_ < 0 || selected_ >= static_cast<int>(car.vinyls.size())) return;
    const unsigned char pulse = static_cast<unsigned char>(170.0f + 70.0f * std::sin(static_cast<float>(GetTime()) * 5.0f));
    const int group = car.vinyls[static_cast<size_t>(selected_)].group;
    const bool whole = mode_ == Mode::GROUP || (mode_ == Mode::PLACE && moving_ > 0);
    for (size_t i = 0; i < car.vinyls.size(); ++i) {
        const bool in_it = mode_ == Mode::PICK ? i < picked_.size() && picked_[i] : whole && car.vinyls[i].group == group;
        const Color tone = GroupColor(mode_ == Mode::PICK ? group_ : group);
        if (in_it) DrawOutline(car.vinyls[i], at, Color{tone.r, tone.g, tone.b, 200}, false);
    }
    if (mode_ == Mode::PLACE && moving_ > 0) DrawOutline(frame_, at, Color{255, 214, 64, pulse}, true);
    else if (!whole) DrawOutline(car.vinyls[static_cast<size_t>(selected_)], at, Color{255, 214, 64, pulse}, true);
}

// A box around the whole group, that is moved, turned and stretched as if it were one layer
void VinylEditor::FrameGroup(const OwnedCar& car, float length, float height) {
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    frame_ = VinylLayer{};
    frame_.erase = true;
    const VinylLayer* rubber = nullptr;
    for (const VinylLayer& v : car.vinyls) {
        if (v.group != moving_) continue;
        const float c = std::cos(v.rotation_deg * DEG2RAD), n = std::sin(v.rotation_deg * DEG2RAD);
        for (int i = 0; i < VinylCorners::COUNT; ++i) {
            const float x = v.corners.X(i) * v.scale_x * length, y = v.corners.Y(i) * v.scale_y * height;
            x0 = std::min(x0, v.pos_x * length + x * c - y * n);
            x1 = std::max(x1, v.pos_x * length + x * c - y * n);
            y0 = std::min(y0, v.pos_y * height - x * n - y * c);
            y1 = std::max(y1, v.pos_y * height - x * n - y * c);
        }
        if (!v.erase) {
            frame_.erase = false;
            frame_.color = v.color;
        } else if (rubber == nullptr) {
            rubber = &v;
        }
    }
    if (frame_.erase && rubber != nullptr) frame_.erase_group = rubber->erase_group;
    frame_.pos_x = (x0 + x1) * 0.5f / length;
    frame_.pos_y = (y0 + y1) * 0.5f / height;
    frame_.scale_x = (x1 - x0) / length;
    frame_.scale_y = (y1 - y0) / height;
    frame_was_ = frame_;
    frame_ready_ = true;
}

void VinylEditor::ApplyFrame(OwnedCar& car, float length, float height) const {
    const float kx = frame_.scale_x / frame_was_.scale_x, ky = frame_.scale_y / frame_was_.scale_y;
    const float turn = frame_.rotation_deg * DEG2RAD;
    const bool recolored = !SameColor(frame_.color, frame_was_.color);
    const bool rub_changed = frame_.erase != frame_was_.erase || frame_.erase_group != frame_was_.erase_group;
    for (size_t i = 0; i < car.vinyls.size() && i < before_.size(); ++i) {
        if (before_[i].group != moving_) continue;
        VinylLayer v = before_[i];
        // In metres from the middle of the box, with y pointing down as rotations do
        const float x = (v.pos_x - frame_was_.pos_x) * length * kx * (frame_.mirrored ? -1.0f : 1.0f);
        const float y = -(v.pos_y - frame_was_.pos_y) * height * ky;
        v.pos_x = frame_.pos_x + (x * std::cos(turn) - y * std::sin(turn)) / length;
        v.pos_y = frame_.pos_y - (x * std::sin(turn) + y * std::cos(turn)) / height;
        const float c = std::cos(v.rotation_deg * DEG2RAD), n = std::sin(v.rotation_deg * DEG2RAD);
        v.scale_x *= std::hypot(kx * c, ky * n);
        v.scale_y *= std::hypot(kx * n, ky * c);
        if (frame_.mirrored) {
            v.rotation_deg = -v.rotation_deg;
            v.mirrored = !v.mirrored;
            v.corners = v.corners.Mirrored();
        }
        v.rotation_deg = std::remainder(v.rotation_deg + frame_.rotation_deg, 360.0f);
        if (rub_changed) {
            v.erase = frame_.erase;
            v.erase_group = frame_.erase_group;
        }
        if (recolored && !v.erase) v.color = frame_.color;
        car.vinyls[i] = v;
    }
}

void VinylEditor::DrawLayerStrip(const GameDatabase& db, const OwnedCar& car, Rectangle area) const {
    DrawRectangleRec(area, Color{12, 16, 24, 235});
    DrawTextCentered("CAMADAS", area.x + area.width * 0.5f, area.y + 10.0f, 16, area.width - 12.0f, Color{250, 210, 60, 255});
    const int count = static_cast<int>(car.vinyls.size());
    const int visible = static_cast<int>((area.height - 40.0f) / 56.0f);
    const int current = count - 1 - selected_;
    const int first = std::clamp(current - visible / 2, 0, std::max(0, count - visible));
    for (int i = 0; i < visible && first + i < count; ++i) {
        const int layer = count - 1 - (first + i);
        const Rectangle r{area.x + 12.0f, area.y + 36.0f + static_cast<float>(i) * 56.0f, area.width - 24.0f, 49.0f};
        DrawChip(car, car.vinyls[static_cast<size_t>(layer)], r);
        if (layer == selected_) DrawFocusRow(r);
    }
    if (count > 0) {
        DrawTextCentered(ShapeName(db, car.vinyls[static_cast<size_t>(selected_)].shape), area.x + area.width * 0.5f, area.y + area.height - 20.0f, 13, area.width - 8.0f, RAYWHITE);
    }
}

// The corners of the layer, one by one or a whole side closing to a point: a rectangle becomes a trapeze or a triangle
void VinylEditor::ShapeCorners(VinylLayer& vl, const CarRenderAnchors& at, const InputState& in, EngineAudioSynth& audio, float dt, int sw, int sh) {
    const bool pad = in.using_gamepad;
    const float by = static_cast<float>(sh) - 60.0f;
    DrawRectangleRec(Rectangle{Video::Left(), 0.0f, static_cast<float>(sw) - 320.0f - Video::Left(), 54.0f}, Color{10, 13, 20, 255});
    DrawTextFit("DAR FORMA AO VINIL", 22.0f, 15.0f, 23, 560.0f, Color{120, 226, 236, 255});
    static const char* const kNames[VinylCorners::COUNT] = {"em cima, atrás", "em cima, à frente", "em baixo, à frente", "em baixo, atrás"};
    DrawTextFit(std::string("Canto escolhido: ") + kNames[corner_], 330.0f, 19.0f, 17, 480.0f, RAYWHITE);

    for (int i = 0; i < VinylCorners::COUNT; ++i) {
        const Vector2 p = CornerOnScreen(vl, at, i, 5.0f);
        DrawCircleV(p, i == corner_ ? 13.0f : 10.0f, Color{10, 12, 18, 200});
        DrawCircleV(p, i == corner_ ? 10.0f : 7.0f, i == corner_ ? Color{120, 226, 236, 255} : Color{255, 214, 64, 255});
    }

    const Rectangle open{16.0f, by, 62.0f, 46.0f}, close{84.0f, by, 62.0f, 46.0f};
    DrawInteractiveButton(open, "-", false);
    DrawInteractiveButton(close, "+", false);
    DrawTextCentered("achatar o lado", 81.0f, by - 20.0f, 14, 140.0f, Color{170, 184, 210, 255});
    const bool prev = DrawInteractiveButton(Rectangle{160.0f, by, 62.0f, 46.0f}, "<<", false);
    const bool next = DrawInteractiveButton(Rectangle{228.0f, by, 62.0f, 46.0f}, ">>", false);
    DrawTextCentered("canto", 225.0f, by - 20.0f, 14, 130.0f, Color{170, 184, 210, 255});
    const bool point = DrawInteractiveButton(Rectangle{306.0f, by, 176.0f, 46.0f}, pad ? "[X] Triângulo" : "Triângulo", false, Color{44, 118, 226, 255});
    const bool square = DrawInteractiveButton(Rectangle{488.0f, by, 176.0f, 46.0f}, pad ? "[Y] Retângulo" : "Retângulo", false, Color{70, 84, 116, 255});
    const bool level = pad && DrawInteractiveButton(Rectangle{static_cast<float>(sw) - 136.0f, by, 124.0f, 46.0f}, "[+] Endireitar", false, Color{70, 84, 116, 255});
    const Rectangle lean_l{678.0f, by, 68.0f, 46.0f}, lean_r{752.0f, by, 68.0f, 46.0f};
    DrawInteractiveButton(lean_l, "\\ \\", false);
    DrawInteractiveButton(lean_r, "/ /", false);
    DrawTextCentered("inclinar", 749.0f, by - 20.0f, 14, 130.0f, Color{170, 184, 210, 255});
    const bool undo = DrawInteractiveButton(Rectangle{830.0f, by, 134.0f, 46.0f}, pad ? "[B] Cancelar" : "Cancelar", false, Color{176, 46, 50, 255});
    const bool done = DrawInteractiveButton(Rectangle{970.0f, by, 168.0f, 46.0f}, pad ? "[A] Concluir" : "Concluir", true, Color{38, 155, 85, 255});
    DrawTextFit(pad ? "Esq.: canto   Dir.: inclinar   L/R: outro canto   ZL/ZR: achatar" : "Arrasta os cantos para onde quiseres. Podem cruzar-se.",
                306.0f, by - 24.0f, 14, 372.0f, Color{190, 204, 228, 255});

    const int was = corner_;
    if (in.tab_prev || prev) corner_ = (corner_ + VinylCorners::COUNT - 1) % VinylCorners::COUNT;
    if (in.tab_next || next) corner_ = (corner_ + 1) % VinylCorners::COUNT;

    // Every corner goes wherever it is taken, past the others too: the sides may cross
    constexpr float kFarthest = VinylCorners::kFarthest;
    auto move = [&](int corner, float dx, float dy) {
        const size_t i = static_cast<size_t>(corner);
        vl.corners.dx[i] = std::clamp(vl.corners.dx[i] + dx, -kFarthest, kFarthest);
        vl.corners.dy[i] = std::clamp(vl.corners.dy[i] + dy, -kFarthest, kFarthest);
    };
    const float a = vl.rotation_deg * DEG2RAD;
    const float w = std::max(4.0f, vl.scale_x * at.body_size.x), h = std::max(4.0f, vl.scale_y * at.body_size.y);
    auto move_px = [&](float px, float py) { move(corner_, (px * std::cos(a) + py * std::sin(a)) / w, (-px * std::sin(a) + py * std::cos(a)) / h); };

    float px = curve(in.left_stick.x) * 420.0f * dt, py = curve(in.left_stick.y) * 420.0f * dt;
    if (std::abs(in.left_stick.x) + std::abs(in.left_stick.y) < 0.01f) {
        px += (in.nav_right ? 1.5f : 0.0f) - (in.nav_left ? 1.5f : 0.0f);
        py += (in.nav_down ? 1.5f : 0.0f) - (in.nav_up ? 1.5f : 0.0f);
    }
    if (px != 0.0f || py != 0.0f) move_px(px, py);

    // Leaning: what is above goes one way and what is below the other, or the front goes up and the back down
    const float lean = (curve(in.right_stick.x) * 300.0f + (Held(lean_r) ? 130.0f : 0.0f) - (Held(lean_l) ? 130.0f : 0.0f)) * dt / w;
    const float climb = -curve(in.right_stick.y) * 300.0f * dt / h;
    if (lean != 0.0f || climb != 0.0f) {
        VinylCorners t = vl.corners;
        for (int i = 0; i < VinylCorners::COUNT; ++i) {
            const size_t k = static_cast<size_t>(i);
            t.dx[k] -= 2.0f * lean * vl.corners.Y(i);
            t.dy[k] -= 2.0f * climb * vl.corners.X(i);
        }
        const auto allowed = [](float v) { return std::abs(v) <= kFarthest; };
        if (std::all_of(t.dx.begin(), t.dx.end(), allowed) && std::all_of(t.dy.begin(), t.dy.end(), allowed)) vl.corners = t;
    }

    // The side of the chosen corner, closing or opening evenly
    const bool front = corner_ == VinylCorners::TOP_RIGHT || corner_ == VinylCorners::BOTTOM_RIGHT;
    const int up = front ? VinylCorners::TOP_RIGHT : VinylCorners::TOP_LEFT, down = front ? VinylCorners::BOTTOM_RIGHT : VinylCorners::BOTTOM_LEFT;
    const float squeeze = ((in.zr_held || Held(close) ? 1.0f : 0.0f) - (in.zl_held || Held(open) ? 1.0f : 0.0f)) * 0.55f * dt;
    if (squeeze != 0.0f) {
        const float gap = (vl.corners.Y(down) - vl.corners.Y(up)) * 0.5f;
        const float by_side = std::clamp(squeeze, gap - 0.5f, std::max(0.0f, gap));
        move(up, 0.0f, by_side);
        move(down, 0.0f, -by_side);
    }

    // Fingers and mouse take the nearest corner
    const Vector2 mouse = GetMousePosition();
    const Rectangle canvas{0.0f, 60.0f, static_cast<float>(sw) - 170.0f, static_cast<float>(sh) - 160.0f};
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, canvas) && !CheckCollisionPointRec(mouse, kZoomBar)) {
        float best = 1e9f;
        for (int i = 0; i < VinylCorners::COUNT; ++i) {
            const Vector2 p = CornerOnScreen(vl, at, i, 5.0f);
            const float far = std::hypot(p.x - mouse.x, p.y - mouse.y);
            if (far < best) {
                best = far;
                corner_ = i;
                drag_ = Vector2{mouse.x - p.x, mouse.y - p.y};
            }
        }
        pulling_ = true;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) pulling_ = false;
    if (pulling_) {
        const Vector2 p = CornerOnScreen(vl, at, corner_, 5.0f);
        move_px(mouse.x - drag_.x - p.x, mouse.y - drag_.y - p.y);
    }

    if (point || in.x_pressed) {
        // The point goes round: front, below, back, above
        static constexpr float kPoints[4][2][VinylCorners::COUNT] = {{{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.5f, -0.5f, 0.0f}},
                                                                     {{0.0f, 0.0f, -0.5f, 0.5f}, {0.0f, 0.0f, 0.0f, 0.0f}},
                                                                     {{0.0f, 0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f, -0.5f}},
                                                                     {{0.5f, -0.5f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};
        auto same = [&](int k) {
            for (size_t i = 0; i < vl.corners.dx.size(); ++i) {
                if (vl.corners.dx[i] != kPoints[k][0][i] || vl.corners.dy[i] != kPoints[k][1][i]) return false;
            }
            return true;
        };
        int turn = 0;
        for (int k = 0; k < 4; ++k) {
            if (same(k)) turn = (k + 1) % 4;
        }
        for (size_t i = 0; i < vl.corners.dx.size(); ++i) {
            vl.corners.dx[i] = kPoints[turn][0][i];
            vl.corners.dy[i] = kPoints[turn][1][i];
        }
        audio.TriggerUiClick();
    }
    if (level || in.plus_pressed) {
        Straighten(vl, at.body_size.x, at.body_size.y);
        audio.TriggerUiClick();
    }
    if (square || in.y_pressed) {
        vl.corners = VinylCorners{};
        audio.TriggerUiClick();
    }
    if (corner_ != was) audio.TriggerUiClick();
    if (undo || in.cancel) {
        vl.corners = shape_was_;
        shaping_ = false;
        fresh_ = true;
        old_press_ = true;
        audio.TriggerUiClick();
    } else if (done || in.confirm || in.minus_pressed) {
        shaping_ = false;
        fresh_ = true;
        old_press_ = true;
        audio.TriggerUiClick();
    }
}

void VinylEditor::StartPainting(OwnedCar& car, const CarDef& def, bool is_new) {
    if (is_new) {
        VinylLayer vl;
        vl.shape = VinylLayer::kByHand;
        // The whole car and a little more, twice as long as it is high
        vl.scale_x = 1.10f;
        vl.scale_y = vl.scale_x * 0.5f * def.visual.length_m / def.visual.height_m;
        vl.pos_x = 0.50f;
        vl.pos_y = 0.50f;
        const auto last = std::find_if(car.vinyls.rbegin(), car.vinyls.rend(), [](const VinylLayer& v) { return !v.erase; });
        if (last != car.vinyls.rend()) vl.color = last->color;
        else if (car.paint_color.r + car.paint_color.g + car.paint_color.b > 480) vl.color = RGBAColor{16, 17, 20, 255};
        car.vinyls.push_back(vl);
        selected_ = static_cast<int>(car.vinyls.size()) - 1;
    }
    StartPlacing(car, is_new);
    // On a copy: giving up brings the other one back
    VinylLayer& vl = car.vinyls[static_cast<size_t>(selected_)];
    hand_ = vl.painting != nullptr ? std::make_shared<HandPainting>(*vl.painting) : std::make_shared<HandPainting>();
    hand_->id = HandPainting::NewId();
    hand_->live = false;
    vl.painting = hand_;
    painting_ = true;
    stroking_ = rubbing_ = false;
}

void VinylEditor::EndStroke() {
    if (stroking_ && hand_ != nullptr) hand_->live = false;
    stroking_ = false;
}

// Brushes beside the car and the paint going where the finger, the mouse or the stick takes it
void VinylEditor::PaintLayer(const GameDatabase& db, OwnedCar& car, VinylLayer& vl, const CarRenderAnchors& at, const InputState& in, EngineAudioSynth& audio, float dt, int sw, int sh) {
    const bool pad = in.using_gamepad;
    const float by = static_cast<float>(sh) - 60.0f;
    const bool picking = color_.IsOpen();
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return;

    // The brushes
    const Rectangle shelf{static_cast<float>(sw) - 164.0f, 62.0f, 152.0f, 476.0f};
    DrawRectangleRec(shelf, Color{12, 16, 24, 235});
    DrawTextCentered(BrushAt(brush_).name, shelf.x + shelf.width * 0.5f, shelf.y + 9.0f, 17, shelf.width - 12.0f, Color{250, 210, 60, 255});
    const int brush_was = brush_;
    for (int i = 0; i < kBrushCount; ++i) {
        const Rectangle r{shelf.x + 8.0f + 70.0f * static_cast<float>(i % 2), shelf.y + 34.0f + 73.0f * static_cast<float>(i / 2), 66.0f, 68.0f};
        const Brush& b = BrushAt(i);
        const bool hover = !picking && !g_pointer_blocked && CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRec(r, i == brush_ ? Color{44, 76, 122, 255} : (hover ? Color{34, 42, 60, 255} : Color{24, 30, 43, 255}));
        const Vector2 mid{r.x + r.width * 0.5f, r.y + r.height * 0.5f};
        rlPushMatrix();
        rlTranslatef(mid.x, mid.y, 0.0f);
        rlRotatef(b.turn == Brush::Turn::NONE ? b.angle : 0.0f, 0.0f, 0.0f, 1.0f);
        DrawVinylFlat(b.shape, 46.0f, 46.0f * b.tall, false, Color{238, 242, 250, 255});
        rlPopMatrix();
        if (i == brush_) DrawFocusRow(r);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) brush_ = i;
    }
    if (!picking) {
        if (in.nav_left || in.nav_right) brush_ = (brush_ + (in.nav_right ? 1 : kBrushCount - 1)) % kBrushCount;
        if (in.nav_up || in.nav_down) brush_ = (brush_ + (in.nav_down ? 2 : kBrushCount - 2)) % kBrushCount;
    }
    if (brush_ != brush_was) audio.TriggerUiClick();

    // What can be done
    const Rectangle smaller{16.0f, by, 58.0f, 46.0f}, larger{80.0f, by, 58.0f, 46.0f};
    DrawInteractiveButton(smaller, "-", false);
    DrawInteractiveButton(larger, "+", false);
    const float cm = brush_size_ / static_cast<float>(HandPainting::kWide) * vl.scale_x * def->visual.length_m * 100.0f;
    DrawTextCentered(TextFormat("pincel: %.0f cm", cm), 77.0f, by - 20.0f, 14, 140.0f, Color{170, 184, 210, 255});
    const bool paint = DrawInteractiveButton(Rectangle{152.0f, by, 118.0f, 46.0f}, pad ? "[ZR] Pintar" : "Pintar", !rubbing_, Color{38, 155, 85, 255});
    const bool rub = DrawInteractiveButton(Rectangle{276.0f, by, 118.0f, 46.0f}, pad ? "[ZL] Apagar" : "Apagar", rubbing_, Color{200, 112, 30, 255});
    const bool back = DrawInteractiveButton(Rectangle{400.0f, by, 124.0f, 46.0f}, pad ? "[Y] Desfazer" : "Desfazer", false, Color{70, 84, 116, 255});
    const bool clear = DrawInteractiveButton(Rectangle{530.0f, by, 92.0f, 46.0f}, "Limpar", false, Color{70, 84, 116, 255});
    const bool recolor = DrawInteractiveButton(Rectangle{628.0f, by, 78.0f, 46.0f}, pad ? "[X] Cor" : "Cor", false, vl.erase ? Color{50, 56, 68, 255} : Color{150, 70, 190, 255});
    const bool place = DrawInteractiveButton(Rectangle{712.0f, by, 112.0f, 46.0f}, pad ? "[-] Mover" : "Mover", false, Color{24, 138, 150, 255});
    const bool undo = DrawInteractiveButton(Rectangle{830.0f, by, 134.0f, 46.0f}, pad ? "[B] Cancelar" : "Cancelar", false, Color{176, 46, 50, 255});
    const bool done = DrawInteractiveButton(Rectangle{970.0f, by, 168.0f, 46.0f}, pad ? "[A] Concluir" : "Concluir", true, Color{38, 155, 85, 255});
    const bool full = GetTime() - static_cast<double>(full_since_) < 3.0;
    DrawTextFit(full ? "Esta camada está cheia. Conclui e abre outra para continuares."
                     : (pad ? (place_zoom_ > 1.02f ? "Esq.: pincel   Dir.: mover a câmara   D-pad: escolher   L/R: tamanho" : "Analógico esquerdo: mexer o pincel   D-pad: escolher   L/R: tamanho") : "Pinta com o dedo ou com o rato. A roda muda o tamanho do pincel."),
                306.0f, by - 24.0f, 15, 700.0f, full ? Color{255, 160, 90, 255} : Color{190, 204, 228, 255});

    if (picking) {
        color_.Draw(db, in, audio, Rectangle{30.0f, 66.0f, 520.0f, 500.0f}, vl.color);
        return;
    }
    if (fresh_) {
        fresh_ = false;
        return;
    }
    if (paint) rubbing_ = false;
    if (rub) rubbing_ = true;
    if (paint || rub) audio.TriggerUiClick();

    float grow = (in.r_held || Held(larger) ? 1.0f : 0.0f) - (in.l_held || Held(smaller) ? 1.0f : 0.0f);
    if (!IsKeyDown(KEY_LEFT_CONTROL) && !IsKeyDown(KEY_RIGHT_CONTROL)) grow += GetMouseWheelMove() * 6.0f;
    brush_size_ = std::clamp(brush_size_ * std::exp(grow * 1.1f * dt), 6.0f, 900.0f);

    // Where the brush is, and whether it touches the car
    const Rectangle canvas{0.0f, 58.0f, shelf.x - 6.0f, by - 86.0f};
    const Vector2 mouse = GetMousePosition();
    const bool stick = std::abs(in.left_stick.x) + std::abs(in.left_stick.y) > 0.01f;
    if (stick) {
        const float pace = 460.0f * dt;
        brush_at_.x = std::clamp(brush_at_.x + curve(in.left_stick.x) * pace, canvas.x + 4.0f, canvas.x + canvas.width - 4.0f);
        brush_at_.y = std::clamp(brush_at_.y + curve(in.left_stick.y) * pace, canvas.y + 4.0f, canvas.y + canvas.height - 4.0f);
    }
    const bool pointer = !pad && CheckCollisionPointRec(mouse, canvas);
    if (pointer) brush_at_ = mouse;
    const bool triggers = pad && (in.zr_held || in.zl_held);
    const bool pressed = !old_press_ && pointer && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && (stroking_ || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(mouse, kZoomBar)));
    const bool down = triggers || pressed || (stroking_ && !pad && IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    const bool rubs = pad ? in.zl_held && !in.zr_held : rubbing_;
    if (hand_ == nullptr || vl.painting != hand_) {
        painting_ = false;
        return;
    }
    if (down && !stroking_) {
        if (hand_->strokes.size() >= HandPainting::kMaxStrokes || hand_->Points() >= HandPainting::kMaxPoints) {
            full_since_ = static_cast<float>(GetTime());
        } else {
            BrushStroke s;
            s.brush = brush_;
            s.size = static_cast<int>(std::lround(brush_size_));
            s.rub = rubs;
            hand_->strokes.push_back(std::move(s));
            hand_->live = stroking_ = true;
        }
    }
    if (down && stroking_ && !hand_->strokes.empty()) {
        std::vector<std::array<int16_t, 2>>& path = hand_->strokes.back().path;
        const Vector2 p = OnCanvas(vl, at, !pad && IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? mouse : brush_at_);
        const std::array<int16_t, 2> next{static_cast<int16_t>(std::clamp(p.x, -2048.0f, 4096.0f)), static_cast<int16_t>(std::clamp(p.y, -2048.0f, 4096.0f))};
        // A step long enough to turn smoothly, and no longer than that
        const float least = std::clamp(brush_size_ * 0.06f, 3.0f, 16.0f);
        if (path.empty() || std::hypot(static_cast<float>(next[0] - path.back()[0]), static_cast<float>(next[1] - path.back()[1])) >= least) {
            if (hand_->Points() < HandPainting::kMaxPoints) path.push_back(next);
            else full_since_ = static_cast<float>(GetTime());
        }
    }
    if (!down) EndStroke();

    // The tip of the brush, as large as what it paints
    if (pad || pointer) {
        const float tip = brush_size_ / static_cast<float>(HandPainting::kWide) * vl.scale_x * at.body_size.x * 0.5f;
        DrawCircleLinesV(brush_at_, tip + 1.0f, Color{8, 10, 14, 200});
        DrawCircleLinesV(brush_at_, tip, rubs ? Color{255, 150, 60, 255} : RAYWHITE);
        DrawCircleV(brush_at_, 2.0f, rubs ? Color{255, 150, 60, 255} : RAYWHITE);
    }

    if ((back || in.y_pressed) && !hand_->strokes.empty()) {
        EndStroke();
        hand_->strokes.pop_back();
        ++hand_->redo;
        audio.TriggerUiClick();
    }
    if (clear && !hand_->strokes.empty()) {
        EndStroke();
        hand_->strokes.clear();
        ++hand_->redo;
        audio.TriggerUiClick();
    }
    if ((recolor || in.x_pressed) && !vl.erase) {
        EndStroke();
        color_.Open("COR DA PINTURA", vl.color, true);
        audio.TriggerUiClick();
        return;
    }
    if (place || in.minus_pressed) {
        EndStroke();
        painting_ = false;
        fresh_ = old_press_ = true;
        audio.TriggerUiClick();
        return;
    }
    if (undo || in.cancel) {
        EndStroke();
        car.vinyls = before_;
        selected_ = std::min(selected_, static_cast<int>(car.vinyls.size()) - 1);
    } else if (done || in.confirm) {
        EndStroke();
        if (hand_->strokes.empty()) {
            car.vinyls.erase(car.vinyls.begin() + selected_);
            selected_ = std::min(selected_, static_cast<int>(car.vinyls.size()) - 1);
        }
    } else {
        return;
    }
    hand_ = nullptr;
    painting_ = false;
    mode_ = Mode::LAYERS;
    fresh_ = true;
    audio.TriggerUiClick();
}

void VinylEditor::DrawPlacement(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, float dt, int sw, int sh) {
    const CarDef* cdef = db.FindCar(car.car_id);
    if (cdef == nullptr || selected_ < 0 || selected_ >= static_cast<int>(car.vinyls.size())) {
        mode_ = Mode::LAYERS;
        return;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) old_press_ = false;
    const float length = cdef->visual.length_m, height = cdef->visual.height_m;
    if (moving_ > 0 && !frame_ready_) FrameGroup(car, length, height);
    VinylLayer& vl = moving_ > 0 ? frame_ : car.vinyls[static_cast<size_t>(selected_)];
    const bool picking = color_.IsOpen();

    // Right-click pan & Ctrl+Wheel zoom when zoomed into a vinyl
    const Vector2 mouse_z = GetMousePosition();
    if (!picking) {
        if (place_zoom_ > 1.02f && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
            place_panning_ = true;
            place_pan_last_ = mouse_z;
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) place_panning_ = false;
        if (place_panning_) {
            place_pan_.x = std::clamp(place_pan_.x + (mouse_z.x - place_pan_last_.x), -680.0f, 680.0f);
            place_pan_.y = std::clamp(place_pan_.y + (mouse_z.y - place_pan_last_.y), -420.0f, 420.0f);
            place_pan_last_ = mouse_z;
        }
        if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) {
            const float zw = GetMouseWheelMove();
            if (std::abs(zw) > 0.05f) {
                place_zoom_ = std::clamp(place_zoom_ + zw * 0.35f, 1.0f, 3.8f);
                if (place_zoom_ <= 1.02f) place_pan_ = Vector2{0.0f, 0.0f};
            }
        }
    }

    // The car as large as it fits beside the strip of layers, smoothly zoomed around the active vinyl
    CarRenderPose pose;
    const float base_ppm = std::min(1030.0f / (length * 1.10f), 440.0f / height);
    const float ppm = base_ppm * place_zoom_;
    pose.px_per_meter = ppm;
    const float base_x0 = 552.0f - length * base_ppm * 0.5f;
    const float base_gy = static_cast<float>(sh) - 128.0f;
    const float zt = std::clamp((place_zoom_ - 1.0f) / 0.55f, 0.0f, 1.0f);
    const float target_x0 = 552.0f - vl.pos_x * length * ppm + place_pan_.x;
    const float target_gy = static_cast<float>(sh) * 0.50f + vl.pos_y * height * ppm + place_pan_.y;
    pose.rear_bumper_screen_x = base_x0 + (target_x0 - base_x0) * zt;
    pose.ground_screen_y = base_gy + (target_gy - base_gy) * zt;
    pose.headlights_on = false;
    const CarRenderAnchors at = renderer.DrawCarShowroom(db, car, pose);

    if (!painting_) {
        DrawSelection(car, at);
        DrawLayerStrip(db, car, Rectangle{static_cast<float>(sw) - 156.0f, 70.0f, 140.0f, static_cast<float>(sh) - 200.0f});
    }

    DrawRectangleRec(Video::Across(0.0f, 54.0f), Color{10, 13, 20, 235});
    const std::string what = moving_ > 0 ? std::string(TextFormat("O GRUPO %d", moving_)) : ShapeName(db, vl.shape);
    DrawTextFit(painting_ ? "PINTURA MANUAL" : (vl.erase ? "APAGAR COM: " : (moving_ > 0 ? "MEXER EM: " : "COLOCAR VINIL: ")) + what, 22.0f, 15.0f, 23, 560.0f, Color{245, 205, 45, 255});
    const char* info = TextFormat("Tamanho %.0f x %.0f cm   Rotação %.0f°", vl.scale_x * cdef->visual.length_m * 100.0f, vl.scale_y * cdef->visual.height_m * 100.0f, vl.rotation_deg);
    if (!painting_) DrawText(info, sw - 24 - MeasureText(info, 17), 19, 17, Color{190, 204, 228, 255});

    // Floating Zoom Toolbar at top-left (works in BOTH placement AND corner-shaping!)
    const Rectangle zbar = kZoomBar;
    if (!picking) {
        if (in.zoom_pressed && !stroking_) {
            place_zoom_ = place_zoom_ > 3.0f ? 1.0f : (place_zoom_ > 1.5f ? 3.8f : 2.2f);
            if (place_zoom_ <= 1.02f) place_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
        // The right stick is free while painting by hand: it moves the camera over the car
        if (painting_ && !stroking_ && place_zoom_ > 1.02f) {
            place_pan_.x = std::clamp(place_pan_.x - curve(in.right_stick.x) * 520.0f * dt, -1500.0f, 1500.0f);
            place_pan_.y = std::clamp(place_pan_.y - curve(in.right_stick.y) * 420.0f * dt, -700.0f, 700.0f);
        }
        if (DrawInteractiveButton(Rectangle{zbar.x, zbar.y, 40.0f, 34.0f}, "-", false)) {
            place_zoom_ = std::clamp(place_zoom_ - 0.5f, 1.0f, 3.8f);
            if (place_zoom_ <= 1.02f) place_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{zbar.x + 44.0f, zbar.y, 110.0f, 34.0f},
                                  TextFormat(in.using_gamepad ? "[R3] %.1fx" : "ZOOM %.1fx", place_zoom_), place_zoom_ > 1.05f, Color{42, 168, 210, 255})) {
            place_zoom_ = place_zoom_ > 1.5f ? 1.0f : 2.2f;
            if (place_zoom_ <= 1.02f) place_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{zbar.x + 158.0f, zbar.y, 40.0f, 34.0f}, "+", false)) {
            place_zoom_ = std::clamp(place_zoom_ + 0.5f, 1.0f, 3.8f);
            audio.TriggerUiClick();
        }
        if (place_zoom_ > 1.05f && DrawInteractiveButton(Rectangle{zbar.x + 202.0f, zbar.y, 56.0f, 34.0f}, "1:1", false, Color{176, 46, 50, 255})) {
            place_zoom_ = 1.0f;
            place_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
    }

    if (shaping_) {
        ShapeCorners(vl, at, in, audio, dt, sw, sh);
        return;
    }
    if (painting_) {
        PaintLayer(db, car, vl, at, in, audio, dt, sw, sh);
        return;
    }

    // Actions, also usable by touch
    const bool pad = in.using_gamepad;
    const float by = static_cast<float>(sh) - 60.0f;
    const Rectangle shrink{16.0f, by, 62.0f, 46.0f}, grow{84.0f, by, 62.0f, 46.0f}, turn_l{160.0f, by, 62.0f, 46.0f}, turn_r{228.0f, by, 62.0f, 46.0f};
    DrawInteractiveButton(shrink, "-", false);
    DrawInteractiveButton(grow, "+", false);
    DrawInteractiveButton(turn_l, "<<", false);
    DrawInteractiveButton(turn_r, ">>", false);
    DrawTextCentered("tamanho", 81.0f, by - 20.0f, 14, 130.0f, Color{170, 184, 210, 255});
    DrawTextCentered("rodar", 225.0f, by - 20.0f, 14, 130.0f, Color{170, 184, 210, 255});
    const bool mirror = DrawInteractiveButton(Rectangle{306.0f, by, 128.0f, 46.0f}, pad ? "[X] Espelhar" : "Espelhar", vl.mirrored, Color{44, 118, 226, 255});
    const bool recolor = DrawInteractiveButton(Rectangle{440.0f, by, 92.0f, 46.0f}, pad ? "[Y] Cor" : "Cor", false, vl.erase ? Color{50, 56, 68, 255} : Color{150, 70, 190, 255});
    const bool rub = DrawInteractiveButton(Rectangle{538.0f, by, 146.0f, 46.0f}, ((pad ? "[+] Borracha" : "Borracha") + std::string(!vl.erase ? "" : (vl.erase_group == 0 ? ": tudo" : TextFormat(": grupo %d", vl.erase_group)))).c_str(), vl.erase, Color{200, 112, 30, 255});
    // One layer can be given another shape; a whole group can only be straightened
    const bool single = moving_ == 0;
    const Rectangle side_place{static_cast<float>(sw) - 136.0f, by, 124.0f, 46.0f}, main_place{690.0f, by, 134.0f, 46.0f};
    const bool shape = single && DrawInteractiveButton(main_place, pad ? "[-] Dar forma" : "Dar forma", !vl.corners.Square(), Color{24, 138, 150, 255});
    const bool level = (!single || !pad) && DrawInteractiveButton(single ? side_place : main_place, pad ? "[-] Endireitar" : "Endireitar", false, Color{70, 84, 116, 255});
    const bool undo = DrawInteractiveButton(Rectangle{830.0f, by, 134.0f, 46.0f}, pad ? "[B] Cancelar" : "Cancelar", false, Color{176, 46, 50, 255});
    const bool done = DrawInteractiveButton(Rectangle{970.0f, by, 168.0f, 46.0f}, pad ? "[A] Concluir" : "Concluir", true, Color{38, 155, 85, 255});
    if (pad) {
        DrawTextFit("Analógico esquerdo: mover     Analógico direito: rodar e tamanho     L/R: largura     ZL/ZR: altura     D-pad: acerto fino",
                    306.0f, by - 24.0f, 15, 830.0f, Color{190, 204, 228, 255});
    } else {
        DrawTextFit("Arrasta o vinil com o dedo ou com o rato", 306.0f, by - 24.0f, 15, 830.0f, Color{190, 204, 228, 255});
    }

    if (picking) {
        color_.Draw(db, in, audio, Rectangle{30.0f, 66.0f, 520.0f, 500.0f}, vl.color);
        if (moving_ > 0) ApplyFrame(car, length, height);
        return;
    }
    if (fresh_) {
        fresh_ = false;
        return;
    }

    if (single && (shape || in.minus_pressed)) {
        shaping_ = true;
        shape_was_ = vl.corners;
        pulling_ = false;
        old_press_ = true;
        audio.TriggerUiClick();
        return;
    }

    vl.pos_x += curve(in.left_stick.x) * 0.55f * dt;
    vl.pos_y -= curve(in.left_stick.y) * 0.95f * dt;
    if (std::abs(in.left_stick.x) + std::abs(in.left_stick.y) < 0.01f) {
        vl.pos_x += (in.nav_right ? 0.0018f : 0.0f) - (in.nav_left ? 0.0018f : 0.0f);
        vl.pos_y += (in.nav_up ? 0.0050f : 0.0f) - (in.nav_down ? 0.0050f : 0.0f);
    }
    float turn = curve(in.right_stick.x) * 170.0f;
    float size = -curve(in.right_stick.y) * 1.5f;
    if (Held(turn_l)) turn -= 60.0f;
    if (Held(turn_r)) turn += 60.0f;
    if (Held(shrink)) size -= 0.8f;
    if (Held(grow)) size += 0.8f;
    const float wheel = (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) ? 0.0f : GetMouseWheelMove();
    size += wheel * 5.0f;
    vl.rotation_deg += turn * dt;
    if (vl.rotation_deg > 180.0f) vl.rotation_deg -= 360.0f;
    if (vl.rotation_deg < -180.0f) vl.rotation_deg += 360.0f;
    const float wide = std::exp((size + (in.r_held ? 0.9f : 0.0f) - (in.l_held ? 0.9f : 0.0f)) * dt);
    const float tall = std::exp((size + (in.zr_held ? 0.9f : 0.0f) - (in.zl_held ? 0.9f : 0.0f)) * dt);
    vl.scale_x = std::clamp(vl.scale_x * wide, 0.008f, moving_ > 0 ? std::max(kWidest, frame_was_.scale_x) : kWidest);
    vl.scale_y = std::clamp(vl.scale_y * tall, 0.015f, moving_ > 0 ? std::max(kTallest, frame_was_.scale_y) : kTallest);

    // Dragging with a finger or the mouse (ignore clicks on the top-left zoom toolbar)
    const Vector2 mouse = GetMousePosition();
    const Rectangle canvas{0.0f, 60.0f, static_cast<float>(sw) - 170.0f, static_cast<float>(sh) - 160.0f};
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, canvas) && !CheckCollisionPointRec(mouse, zbar)) {
        dragging_ = true;
        drag_ = Vector2{mouse.x - (at.body_origin.x + vl.pos_x * at.body_size.x), mouse.y - (at.body_origin.y - vl.pos_y * at.body_size.y)};
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) dragging_ = false;
    if (dragging_) {
        vl.pos_x = (mouse.x - drag_.x - at.body_origin.x) / at.body_size.x;
        vl.pos_y = (at.body_origin.y - mouse.y + drag_.y) / at.body_size.y;
    }
    KeepOnCar(vl, length, height);

    if (mirror || in.x_pressed) {
        vl.mirrored = !vl.mirrored;
        vl.corners = vl.corners.Mirrored();
        audio.TriggerUiClick();
    }
    if (rub || in.plus_pressed) {
        NextRub(car.vinyls, vl, 1);
        audio.TriggerUiClick();
    }
    if (level || in.minus_pressed) {
        Straighten(vl, length, height);
        audio.TriggerUiClick();
    }
    if (moving_ > 0) ApplyFrame(car, length, height);
    if ((recolor || in.y_pressed) && !vl.erase) {
        color_.Open("COR DO VINIL", vl.color, true);
        audio.TriggerUiClick();
        return;
    }
    if (undo || in.cancel) {
        car.vinyls = before_;
        if (placing_new_) {
            selected_ = static_cast<int>(car.vinyls.size()) - 1;
            mode_ = Mode::CATALOG;
        } else {
            mode_ = Mode::LAYERS;
        }
        fresh_ = true;
        audio.TriggerUiClick();
    } else if (done || in.confirm) {
        mode_ = Mode::LAYERS;
        fresh_ = true;
        audio.TriggerUiClick();
    }
}

}  // namespace drag
