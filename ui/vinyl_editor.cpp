#include "vinyl_editor.h"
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
    const VinylShapeDef* s = db.Vinyls().Find(id);
    return s != nullptr ? s->name : id;
}

void DrawChip(const OwnedCar& car, const VinylLayer& layer, Rectangle r) {
    // One that rubs out shows the paint of the car through a grey sheet
    DrawRectangleRec(r, layer.erase ? Color{128, 134, 148, 255} : OnPaint(car));
    if (layer.erase) {
        for (float x = r.x + 4.0f; x < r.x + r.width - 8.0f; x += 16.0f) {
            for (int k = 0; k < 2; ++k) DrawRectangleRec(Rectangle{x + 8.0f * static_cast<float>(k), r.y + r.height * 0.5f * static_cast<float>(k), 8.0f, r.height * 0.5f}, Color{154, 160, 174, 255});
        }
    }
    DrawVinylIcon(layer.shape, Rectangle{r.x + 5.0f, r.y + 4.0f, r.width - 10.0f, r.height - 8.0f}, layer.erase ? OnPaint(car) : layer.color.ToRaylib());
    DrawRectangleLinesEx(r, 1.2f, Color{120, 132, 158, 255});
}

}  // namespace

void VinylEditor::Reset() {
    mode_ = Mode::LAYERS;
    selected_ = -1;
    color_.Close();
}

void VinylEditor::StartPlacing(const OwnedCar& car, bool is_new) {
    mode_ = Mode::PLACE;
    fresh_ = true;
    placing_new_ = is_new;
    dragging_ = false;
    before_ = car.vinyls;
    if (is_new) before_.pop_back();
}

void VinylEditor::DropTrial(OwnedCar& car) {
    if (mode_ != Mode::LIVERIES) return;
    GameDatabase::PaintWith(car, was_);
    mode_ = Mode::LAYERS;
}

void VinylEditor::DrawLiveries(const GameDatabase& db, OwnedCar& car, const std::set<std::string>& won, std::vector<LiveryDef>& own, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, Rectangle panel) {
    const std::vector<RollClassDef>& classes = db.RollClasses();
    if (classes.empty()) return;
    // First those of the player, then the ones that everybody has, and those of the bosses of each class
    const int total = static_cast<int>(classes.size()) + 2;
    const int class_before = livery_class_;
    if (in.tab_prev) livery_class_ = (livery_class_ + total - 1) % total;
    if (in.tab_next) livery_class_ = (livery_class_ + 1) % total;

    DrawText("PINTURAS COMPLETAS", static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, Color{250, 210, 60, 255});
    const std::string have = TextFormat("Tens %zu de %zu", won.size() + static_cast<size_t>(std::count_if(db.Liveries().begin(), db.Liveries().end(), [](const LiveryDef& l) { return l.free; })), db.Liveries().size());
    DrawText(have.c_str(), static_cast<int>(panel.x + panel.width - 18.0f) - MeasureText(have.c_str(), 16), static_cast<int>(panel.y + 17), 16, Color{190, 204, 228, 255});
    const float tw = (panel.width - 28.0f) / static_cast<float>(total);
    for (int i = 0; i < total; ++i) {
        if (DrawInteractiveButton(Rectangle{panel.x + 14.0f + tw * static_cast<float>(i), panel.y + 44.0f, tw - 5.0f, 34.0f}, i == 0 ? "Minhas" : (i == 1 ? "Livres" : classes[static_cast<size_t>(i - 2)].class_name.c_str()), i == livery_class_)) livery_class_ = i;
    }
    std::vector<const LiveryDef*> shown;
    const RollClassDef* const cls = livery_class_ > 1 ? &classes[static_cast<size_t>(livery_class_ - 2)] : nullptr;
    const bool drawer = livery_class_ == 0;  // where the player keeps his own
    if (cls != nullptr) {
        for (const RollBossDef& b : cls->bosses) {
            if (const LiveryDef* l = db.FindLivery(b.rival.livery)) shown.push_back(l);
        }
    } else if (drawer) {
        for (const LiveryDef& l : own) shown.push_back(&l);
        if (own.size() < kMaxOwn) shown.push_back(&was_);  // the last place keeps the paint this car came with
    } else {
        for (const LiveryDef& l : db.Liveries()) {
            if (l.free) shown.push_back(&l);
        }
    }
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

    const float half = (panel.width - 28.0f) * 0.5f;
    const Rectangle add{panel.x + 14.0f, panel.y + 46.0f, half - 4.0f, 46.0f};
    const bool open_liveries = DrawInteractiveButton(Rectangle{add.x + half + 4.0f, add.y, half - 4.0f, 46.0f}, in.using_gamepad ? "[+] PINTURAS COMPLETAS" : "PINTURAS COMPLETAS", false, Color{150, 70, 190, 255}) || in.plus_pressed;
    bool open_catalog = DrawInteractiveButton(add, "+ NOVO VINIL", selected_ < 0, Color{38, 155, 85, 255});
    if (selected_ < 0) DrawFocusRow(add);

    constexpr int kVisible = 7;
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
        DrawTextFit(vl.erase ? std::string("Apaga os de baixo") : ColorName(db, vl.color), r.x + 346.0f, r.y + 15.0f, 15, r.width - 356.0f, Color{170, 184, 210, 255});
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
        was_ = LiveryDef{"", "", "", car.paint_color, car.paint_finish, car.pearl_color, car.vinyls};
        mode_ = Mode::LIVERIES;
        fresh_ = true;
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
    if (edit || in.confirm) {
        StartPlacing(car, false);
        audio.TriggerUiClick();
    } else if ((copy || in.x_pressed) && count < kMaxLayers) {
        VinylLayer twin = car.vinyls[at];
        twin.pos_x = std::clamp(twin.pos_x + 0.03f, 0.0f, 1.0f);
        twin.pos_y = std::clamp(twin.pos_y - 0.04f, 0.0f, 1.0f);
        car.vinyls.insert(car.vinyls.begin() + selected_ + 1, twin);
        ++selected_;
        audio.TriggerUiClick();
    } else if (remove || in.y_pressed) {
        car.vinyls.erase(car.vinyls.begin() + selected_);
        selected_ = std::min(selected_, static_cast<int>(car.vinyls.size()) - 1);
        audio.TriggerUiClick();
    } else if ((forward || in.subtab_prev) && selected_ + 1 < count) {
        std::swap(car.vinyls[at], car.vinyls[at + 1]);
        ++selected_;
        audio.TriggerUiClick();
    } else if ((back || in.subtab_next) && selected_ > 0) {
        std::swap(car.vinyls[at], car.vinyls[at - 1]);
        --selected_;
        audio.TriggerUiClick();
    }
}

void VinylEditor::DrawCatalog(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const VinylCatalog& catalog = db.Vinyls();
    const int categories = static_cast<int>(catalog.categories.size());
    if (categories == 0) return;
    const int before = category_;
    if (in.tab_prev) category_ = (category_ + categories - 1) % categories;
    if (in.tab_next) category_ = (category_ + 1) % categories;

    DrawText("ESCOLHE O VINIL", static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, Color{250, 210, 60, 255});
    const char* hint = in.using_gamepad ? "[L] / [R] categoria" : "";
    DrawText(hint, static_cast<int>(panel.x + panel.width - 18.0f - MeasureText(hint, 15)), static_cast<int>(panel.y + 18), 15, Color{150, 164, 190, 255});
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
    const VinylLayer& vl = car.vinyls[static_cast<size_t>(selected_)];
    const Vector2 c{at.body_origin.x + vl.pos_x * at.body_size.x, at.body_origin.y - vl.pos_y * at.body_size.y};
    const float a = vl.rotation_deg * DEG2RAD;
    const float hw = vl.scale_x * at.body_size.x * 0.5f + 5.0f;
    const float hh = vl.scale_y * at.body_size.y * 0.5f + 5.0f;
    Vector2 p[4];
    for (int i = 0; i < 4; ++i) {
        const float x = (i == 0 || i == 3) ? -hw : hw;
        const float y = i < 2 ? -hh : hh;
        p[i] = Vector2{c.x + x * std::cos(a) - y * std::sin(a), c.y + x * std::sin(a) + y * std::cos(a)};
    }
    const unsigned char pulse = static_cast<unsigned char>(170.0f + 70.0f * std::sin(static_cast<float>(GetTime()) * 5.0f));
    for (int i = 0; i < 4; ++i) {
        DrawLineEx(p[i], p[(i + 1) % 4], 4.0f, Color{10, 12, 18, 150});
        DrawLineEx(p[i], p[(i + 1) % 4], 2.0f, Color{255, 214, 64, pulse});
    }
    for (const Vector2& q : p) DrawCircleV(q, 4.0f, Color{255, 214, 64, 255});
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

void VinylEditor::DrawPlacement(const GameDatabase& db, OwnedCar& car, const InputState& in, EngineAudioSynth& audio, CarRenderer& renderer, float dt, int sw, int sh) {
    const CarDef* cdef = db.FindCar(car.car_id);
    if (cdef == nullptr || selected_ < 0 || selected_ >= static_cast<int>(car.vinyls.size())) {
        mode_ = Mode::LAYERS;
        return;
    }
    // The car as large as it fits beside the strip of layers
    CarRenderPose pose;
    const float ppm = std::min(1030.0f / (cdef->visual.length_m * 1.10f), 440.0f / cdef->visual.height_m);
    pose.px_per_meter = ppm;
    pose.rear_bumper_screen_x = 552.0f - cdef->visual.length_m * ppm * 0.5f;
    pose.ground_screen_y = static_cast<float>(sh) - 128.0f;
    pose.headlights_on = false;
    const CarRenderAnchors at = renderer.DrawCarShowroom(db, car, pose);

    VinylLayer& vl = car.vinyls[static_cast<size_t>(selected_)];
    const bool picking = color_.IsOpen();
    DrawSelection(car, at);
    DrawLayerStrip(db, car, Rectangle{static_cast<float>(sw) - 156.0f, 70.0f, 140.0f, static_cast<float>(sh) - 200.0f});

    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 235});
    DrawTextFit((vl.erase ? "APAGAR COM: " : "COLOCAR VINIL: ") + ShapeName(db, vl.shape), 22.0f, 15.0f, 23, 560.0f, Color{245, 205, 45, 255});
    const char* info = TextFormat("Tamanho %.0f x %.0f cm   Rotação %.0f°", vl.scale_x * cdef->visual.length_m * 100.0f, vl.scale_y * cdef->visual.height_m * 100.0f, vl.rotation_deg);
    DrawText(info, sw - 24 - MeasureText(info, 17), 19, 17, Color{190, 204, 228, 255});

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
    const bool rub = DrawInteractiveButton(Rectangle{538.0f, by, 146.0f, 46.0f}, pad ? "[+] Borracha" : "Borracha", vl.erase, Color{200, 112, 30, 255});
    const bool level = DrawInteractiveButton(Rectangle{690.0f, by, 134.0f, 46.0f}, pad ? "[-] Endireitar" : "Endireitar", false, Color{70, 84, 116, 255});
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
        return;
    }
    if (fresh_) {
        fresh_ = false;
        return;
    }

    // Slow near the centre of the stick for precision, fast at the edge
    auto curve = [](float v) { return v * (0.25f + 0.75f * std::abs(v)); };
    vl.pos_x += curve(in.left_stick.x) * 0.55f * dt;
    vl.pos_y -= curve(in.left_stick.y) * 0.95f * dt;
    if (std::abs(in.left_stick.x) + std::abs(in.left_stick.y) < 0.01f) {
        vl.pos_x += (in.nav_right ? 0.0018f : 0.0f) - (in.nav_left ? 0.0018f : 0.0f);
        vl.pos_y += (in.nav_up ? 0.0050f : 0.0f) - (in.nav_down ? 0.0050f : 0.0f);
    }
    float turn = curve(in.right_stick.x) * 170.0f;
    float size = -curve(in.right_stick.y) * 1.5f;
    if (ButtonHeld(turn_l)) turn -= 60.0f;
    if (ButtonHeld(turn_r)) turn += 60.0f;
    if (ButtonHeld(shrink)) size -= 0.8f;
    if (ButtonHeld(grow)) size += 0.8f;
    const float wheel = GetMouseWheelMove();
    size += wheel * 5.0f;
    vl.rotation_deg += turn * dt;
    if (vl.rotation_deg > 180.0f) vl.rotation_deg -= 360.0f;
    if (vl.rotation_deg < -180.0f) vl.rotation_deg += 360.0f;
    const float wide = std::exp((size + (in.r_held ? 0.9f : 0.0f) - (in.l_held ? 0.9f : 0.0f)) * dt);
    const float tall = std::exp((size + (in.zr_held ? 0.9f : 0.0f) - (in.zl_held ? 0.9f : 0.0f)) * dt);
    vl.scale_x = std::clamp(vl.scale_x * wide, 0.008f, 2.0f);
    vl.scale_y = std::clamp(vl.scale_y * tall, 0.015f, 4.0f);

    // Dragging with a finger or the mouse
    const Vector2 mouse = GetMousePosition();
    const Rectangle canvas{0.0f, 60.0f, static_cast<float>(sw) - 170.0f, static_cast<float>(sh) - 160.0f};
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, canvas)) {
        dragging_ = true;
        drag_ = Vector2{mouse.x - (at.body_origin.x + vl.pos_x * at.body_size.x), mouse.y - (at.body_origin.y - vl.pos_y * at.body_size.y)};
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) dragging_ = false;
    if (dragging_) {
        vl.pos_x = (mouse.x - drag_.x - at.body_origin.x) / at.body_size.x;
        vl.pos_y = (at.body_origin.y - mouse.y + drag_.y) / at.body_size.y;
    }
    vl.pos_x = std::clamp(vl.pos_x, -0.10f, 1.10f);
    vl.pos_y = std::clamp(vl.pos_y, -0.10f, 1.10f);

    if (mirror || in.x_pressed) {
        vl.mirrored = !vl.mirrored;
        audio.TriggerUiClick();
    }
    if (rub || in.plus_pressed) {
        vl.erase = !vl.erase;
        audio.TriggerUiClick();
    }
    if (level || in.minus_pressed) {
        vl.rotation_deg = std::round(vl.rotation_deg / 45.0f) * 45.0f;
        audio.TriggerUiClick();
    }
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
