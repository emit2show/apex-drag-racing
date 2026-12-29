// The parts shop: categories, places of the car and parts, all of them as tiles, and the build made by the game
#include "ui_shop.h"
#include "../core/video.h"
#include "ui_screens.h"
#include "mech_illustrations.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../physics/auto_tune.h"
#include "../render/icon_art.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

namespace drag {

// Shared bottom checkout bar + interactive Cart / Budget Manager modal for Mech & Visual shops
void RenderDraftCheckoutUi(const GameDatabase& db,
                           PlayerSaveData& save,
                           SaveManager& save_mgr,
                           OwnedCar& saved_car,
                           OwnedCar& draft_car,
                           bool& show_cart_modal,
                           bool pretend,
                           bool& exit_to_garage,
                           EngineAudioSynth& audio,
                           std::string& out_toast,
                           Color& out_toast_col,
                           const InputState& in,
                           int sw,
                           int sh) {
    auto cart = CollectCartItems(db, saved_car, draft_car);
    int total_cost = 0;
    for (const auto& ci : cart) total_cost += ci.price;
    int64_t remaining = save.money - total_cost;
    bool affordable = (remaining >= 0);

    Rectangle bar{22.0f, static_cast<float>(sh - 58), static_cast<float>(sw - 44), 48.0f};
    look::Box(bar, Color{15, 21, 32, 248}, affordable ? Color{68, 195, 130, 235} : Color{245, 75, 75, 245}, 1.8f);

    if (cart.empty()) {
        DrawTextFit(pretend ? "Simulação: monta o que quiseres, não gastas nada." : "Experimenta à vontade: só pagas quando confirmares.", 38.0f, bar.y + 14.0f, 17, bar.width - 590.0f, Color{185, 210, 238, 255});
    } else if (pretend) {
        DrawTextFit(TextFormat("Simulação: %zu %s por %s. Ao voltar, ficam montadas.", cart.size(), cart.size() == 1 ? "peça" : "peças", FormatMoney(total_cost).c_str()), 38.0f, bar.y + 14.0f, 17, bar.width - 590.0f, Color{250, 210, 60, 255});
    } else {
        Color sum_c = affordable ? Color{95, 245, 145, 255} : Color{255, 88, 88, 255};
        const char* rem_txt = affordable
            ? TextFormat("Carrinho: %zu  |  Total: %s  |  Ficas com %s", cart.size(), FormatMoney(total_cost).c_str(), FormatMoney(remaining).c_str())
            : TextFormat("Carrinho: %zu  |  Total: %s  |  Faltam %s", cart.size(), FormatMoney(total_cost).c_str(), FormatMoney(-remaining).c_str());
        DrawTextFit(rem_txt, 38.0f, bar.y + 14.0f, 17, bar.width - 590.0f, sum_c);
    }

    auto pay = [&]() {
        save.money -= total_cost;
        for (const auto& ci : cart) {
            if (!ci.unlock_key.empty()) draft_car.unlocked_items.insert(ci.unlock_key);
        }
        saved_car = draft_car;
        save_mgr.Save(save);
        audio.TriggerBackfire(0.8f);
        out_toast = pretend ? std::string("Peças montadas!") : (total_cost > 0) ? "Peças instaladas! Pagaste " + FormatMoney(total_cost) : std::string("Alterações guardadas!");
        out_toast_col = Color{80, 245, 130, 255};
    };

    if (!show_cart_modal) {
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 548.0f, bar.y + 6.0f, 172.0f, 36.0f},
                                  TextFormat(in.using_gamepad ? "[-] Lista (%zu)" : "Lista (%zu)", cart.size()), false, Color{58, 92, 165, 255}) ||
            in.minus_pressed) {
            show_cart_modal = true;
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 366.0f, bar.y + 6.0f, 132.0f, 36.0f},
                                  "Repor tudo", false, Color{135, 52, 56, 255})) {
            draft_car = saved_car;
            audio.TriggerUiClick();
            out_toast = "Pré-visualização reposta para o estado atual do carro.";
            out_toast_col = Color{180, 210, 250, 255};
        }
        const std::string pay_lbl = std::string(in.using_gamepad ? "[+] " : "") +
                                    (pretend ? std::string("Montar") : total_cost > 0 ? "Pagar " + FormatMoney(total_cost) : std::string("Guardar alterações"));
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 224.0f, bar.y + 6.0f, 212.0f, 36.0f},
                                  pay_lbl.c_str(), true, affordable ? Color{34, 175, 88, 255} : Color{145, 52, 52, 255}) ||
            in.plus_pressed) {
            if (affordable) {
                pay();
            } else {
                show_cart_modal = true;
                out_toast = "Orçamento excedido! Remove peças na lista para ajustar o valor.";
                out_toast_col = Color{255, 85, 85, 255};
            }
        }
        return;
    }

    {
        constexpr int kMaxRows = 10;
        const int rows = std::min(static_cast<int>(cart.size()), kMaxRows);
        g_pointer_blocked = false;
        g_pad_menu.Begin(in, 2, affordable ? rows + 2 : 0);
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 185});
        Rectangle md{sw * 0.5f - 350.0f, 82.0f, 700.0f, 556.0f};
        look::Box(md, Color{15, 20, 30, 252}, Color{80, 155, 245, 245}, 2.0f);

        DrawText("PEÇAS QUE ESTÁS A EXPERIMENTAR", static_cast<int>(md.x + 24), static_cast<int>(md.y + 16), 20, Color{250, 210, 60, 255});
        DrawText(pretend ? TextFormat("Simulação: custavam %s", FormatMoney(total_cost).c_str()) : TextFormat("Tens %s   |   Custa %s   |   %s %s", FormatMoney(save.money).c_str(), FormatMoney(total_cost).c_str(), affordable ? "Ficas com" : "Faltam", FormatMoney(affordable ? remaining : -remaining).c_str()),
                 static_cast<int>(md.x + 24), static_cast<int>(md.y + 48), 16,
                 affordable ? Color{95, 240, 145, 255} : Color{255, 85, 85, 255});

        if (cart.empty()) {
            DrawText("Não tens nenhuma peça paga pendente no carrinho.\nPodes continuar a experimentar peças ou sair sem custos.",
                     static_cast<int>(md.x + 28), static_cast<int>(md.y + 165), 17, Color{190, 205, 228, 255});
        } else {
            for (int i = 0; i < rows; ++i) {
                const auto& ci = cart[static_cast<size_t>(i)];
                Rectangle r{md.x + 22.0f, md.y + 80.0f + i * 39.0f, md.width - 44.0f, 35.0f};
                DrawRectangleRec(r, Color{24, 31, 46, 240});
                DrawText(TextFormat("%s: %s", ci.category.c_str(), ci.label.c_str()),
                         static_cast<int>(r.x + 12), static_cast<int>(r.y + 9), 15, RAYWHITE);
                DrawText(FormatMoney(ci.price).c_str(),
                         static_cast<int>(r.x + r.width - 215), static_cast<int>(r.y + 9), 16, Color{250, 210, 65, 255});
                if (DrawInteractiveButton(Rectangle{r.x + r.width - 118.0f, r.y + 4.0f, 110.0f, 27.0f},
                                          "Remover", false, Color{175, 48, 52, 255})) {
                    RevertCartSlot(db, saved_car, draft_car, ci.slot_kind);
                    audio.TriggerUiClick();
                }
            }
            if (static_cast<int>(cart.size()) > rows) {
                DrawText(TextFormat("... e mais %d", static_cast<int>(cart.size()) - rows), static_cast<int>(md.x + 34), static_cast<int>(md.y + 472), 15,
                         Color{190, 205, 228, 255});
            }
        }

        if (DrawInteractiveButton(Rectangle{md.x + 22.0f, md.y + md.height - 62.0f, 205.0f, 44.0f},
                                  in.using_gamepad ? "[B] Continuar a editar" : "Continuar a editar", false, Color{52, 88, 155, 255})) {
            show_cart_modal = false;
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{md.x + 238.0f, md.y + md.height - 62.0f, 205.0f, 44.0f},
                                  "Descartar e sair", false, Color{155, 48, 52, 255})) {
            draft_car = saved_car;
            show_cart_modal = false;
            exit_to_garage = true;
            audio.TriggerUiClick();
        }
        const bool buy = DrawInteractiveButton(Rectangle{md.x + 454.0f, md.y + md.height - 62.0f, 224.0f, 44.0f},
                                               (pretend ? std::string("Montar") : "Pagar " + FormatMoney(total_cost)).c_str(), false,
                                               affordable ? Color{36, 178, 88, 255} : Color{110, 50, 50, 255});
        g_pad_menu.End();
        if (buy && affordable) {
            pay();
            show_cart_modal = false;
            exit_to_garage = true;
        } else if (buy) {
            out_toast = "Saldo insuficiente: remove uma ou mais peças acima!";
            out_toast_col = Color{255, 80, 80, 255};
        }
    }
}

void UiScreens::DrawEngineSwapWarning(const GameDatabase& db, const OwnedCar& car, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    const EngineDef* to = db.FindEngine(swap_engine_id_);
    const EngineDef* from = db.FindEngine(draft_car_.engine_id);
    if (to == nullptr || from == nullptr) {
        swap_engine_id_.clear();
        return;
    }
    auto names = [&](const EngineKit& k) {
        std::vector<std::string> out;
        for (const MechSlot& slot : kMechSlots) {
            const MechPartDef* mp = slot.kit != nullptr ? db.FindMechPart(k.*slot.kit) : nullptr;
            if (mp != nullptr && mp->stage > 0) out.push_back(mp->name);
        }
        const ForcedInductionDef* fi = db.FindForcedInduction(k.fi_id);
        if (fi != nullptr && fi->type != "STOCK") out.push_back(fi->name);
        return out;
    };
    const std::vector<std::string> leaving = names(draft_car_.Kit());
    const std::vector<std::string> coming = names(car.KitOf(to->id));

    g_pad_menu.Begin(in, 4, 1);
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 190});
    const Rectangle md{sw * 0.5f - 400.0f, 108.0f, 800.0f, 500.0f};
    look::Box(md, Color{15, 20, 30, 252}, Color{255, 170, 50, 245}, 2.0f);
    DrawText("ATENÇÃO: TROCA DE MOTOR", static_cast<int>(md.x + 26), static_cast<int>(md.y + 20), 24, Color{255, 190, 60, 255});
    DrawTextFit("As peças do motor pertencem a cada motor e não passam para o novo.", md.x + 26.0f, md.y + 56.0f, 17, md.width - 52.0f, Color{200, 214, 236, 255});

    auto column = [&](float x, const char* title, const EngineDef& eng, const std::vector<std::string>& parts, const char* none, Color c) {
        const Rectangle r{x, md.y + 90.0f, 366.0f, 262.0f};
        DrawRectangleRec(r, Color{22, 28, 42, 245});
        DrawText(title, static_cast<int>(r.x + 16), static_cast<int>(r.y + 14), 16, c);
        DrawTextFit(eng.code + "  " + TextFormat("%.0f CV", eng.peak_hp), r.x + 16.0f, r.y + 38.0f, 21, r.width - 32.0f, RAYWHITE);
        float y = r.y + 74.0f;
        constexpr size_t kMost = 9;
        for (size_t i = 0; i < std::min(parts.size(), kMost); ++i) {
            const bool more = i + 1 == kMost && parts.size() > kMost;
            DrawTextFit(more ? std::string(TextFormat("e mais %zu", parts.size() - i)) : "• " + parts[i], r.x + 16.0f, y, 16, r.width - 32.0f, Color{205, 218, 240, 255});
            y += parts.size() > 6 ? 20.0f : 29.0f;
        }
        if (parts.empty()) DrawTextFit(none, r.x + 16.0f, y, 16, r.width - 32.0f, Color{165, 180, 205, 255});
    };
    column(md.x + 26.0f, "SAI DO CARRO", *from, leaving, "Sem peças alteradas", Color{255, 120, 110, 255});
    column(md.x + 408.0f, "ENTRA NO CARRO", *to, coming, "Todas as peças de origem", Color{100, 235, 145, 255});

    const bool kept = draft_car_.engine_id == car.engine_id;
    DrawTextFit(kept ? "O motor que sai fica guardado com as peças que já pagaste. Se voltares a montá-lo, traz esse kit."
                     : "O motor que sai ainda não foi comprado: as peças que escolheste para ele saem do carrinho.",
                md.x + 26.0f, md.y + 370.0f, 16, md.width - 52.0f, Color{180, 196, 222, 255});

    const bool no = DrawInteractiveButton(Rectangle{md.x + 26.0f, md.y + 420.0f, 300.0f, 54.0f}, in.using_gamepad ? "[B] Cancelar" : "Cancelar", false, Color{62, 76, 102, 255});
    const bool yes = DrawInteractiveButton(Rectangle{md.x + 340.0f, md.y + 420.0f, 434.0f, 54.0f}, "Trocar o motor", true, Color{38, 155, 85, 255});
    g_pad_menu.End();
    if (yes) {
        draft_car_ = WithEngine(db, car, draft_car_, *to);
        swap_engine_id_.clear();
        audio.TriggerBackfire(0.5f);
    } else if (no || in.cancel) {
        swap_engine_id_.clear();
        audio.TriggerUiClick();
    }
}

namespace {

struct ShopEntry {
    std::string id;
    std::string label;
    int price = 0;
    bool in_draft = false;
    bool owned = false;
    OwnedCar car;                // the draft with this part
    std::string only_class{};    // the class this car still has to reach before it can carry this part, empty = it can
};

struct ShopPlace {
    const char* name;
    const char* hint;
};

constexpr ShopPlace kCategories[6] = {
    {"MOTOR", "Tudo o que faz o motor respirar e aguentar: admissão, escape, cabeça, cilindrada, ECU, turbo e nitro."},
    {"PLATAFORMA E CONDUÇÃO", "Travões, suspensão, barras de tração, fundo plano e peso."},
    {"TRANSMISSÃO", "Embraiagem, caixa, comando, diferencial e veios: como a força chega às rodas."},
    {"PNEUS E JANTES", "O que toca no asfalto. Sem isto, mais cavalos só fazem fumo."},
    {"AERODINÂMICA E ASPETO", "Kits, para-choques, capô, aileron e interior."},
    {"CONVERSÃO", "Trocar de motor, dar-lhe turbo ou compressor, ou mudar as rodas que puxam."},
};
constexpr TileIcon kCategoryIcons[6] = {TileIcon::PISTON, TileIcon::BRAKE, TileIcon::AXLE, TileIcon::TYRE, TileIcon::WING, TileIcon::GEARS};
constexpr int kAero = 4;
constexpr int kRims = 100;       // not a place of this shop: opens the wheels of the paint shop

bool Boosted(const GameDatabase& db, const OwnedCar& car) {
    const ComputedCarStats st = db.ComputeCarStats(car);
    return st.has_turbo || st.has_supercharger;
}

// Turbo kits come in three sizes of each kind. This is the kind that is working on the engine now
std::string BoostKind(const GameDatabase& db, const OwnedCar& car) {
    const ForcedInductionDef* fi = db.FindForcedInduction(car.fi_id);
    if (fi != nullptr && fi->type != "STOCK") return fi->type;
    const EngineDef* e = db.FindEngine(car.engine_id);
    if (e == nullptr || e->stock_aspiration == "NA") return "STOCK";
    if (e->stock_aspiration == "SUPERCHARGER") return "SUPERCHARGER";
    return e->stock_aspiration == "TURBO" ? "SINGLE_TURBO" : "TWIN_TURBO";
}

// Name of the picture of a part. Engines share one for each layout, and what comes from the factory is shown by what it is
std::string PictureOf(const GameDatabase& db, const OwnedCar& car, int slot, const std::string& id) {
    if (slot == kDrive) return "drive_" + id;
    if (slot == kEngine) {
        static const std::map<std::string, std::string> layouts = {{"I4", "eng_i4"}, {"I5", "eng_i5"}, {"I6", "eng_i6"}, {"V6", "eng_v6"}, {"V8", "eng_v8"}, {"V8_FLAT", "eng_v8"}, {"W8", "eng_v8"},
                                                                  {"V10", "eng_v10"}, {"V12", "eng_v12"}, {"W12", "eng_v12"}, {"W16", "eng_w16"}, {"BOXER4", "eng_b4"}, {"FLAT6", "eng_b6"}, {"ROTARY", "eng_r2"}};
        const EngineDef* e = db.FindEngine(id);
        const auto it = e != nullptr ? layouts.find(e->layout) : layouts.end();
        return it != layouts.end() ? it->second : "eng_i4";
    }
    if (id != "fi_stock") return id;
    const EngineDef* e = db.FindEngine(car.engine_id);
    const std::string from = e != nullptr ? e->stock_aspiration : std::string("NA");
    return from == "NA" ? "intake_stock" : from == "SUPERCHARGER" ? "fi_sc_sport" : from == "TURBO" ? "fi_single_street" : "fi_twin_street";
}

// Some places only make sense in some engines
bool Offered(const GameDatabase& db, const OwnedCar& car, int slot) {
    const std::string kind = BoostKind(db, car);
    if (slot == kWastegate) return kind == "SINGLE_TURBO" || kind == "TWIN_TURBO";
    if (slot == kBooster || slot == kIntercooler || slot == kWaterMeth) return kind != "STOCK";
    if (slot == kIgnition) {
        const EngineDef* e = db.FindEngine(car.engine_id);
        return e == nullptr || !e->diesel;  // no spark plugs there
    }
    if (slot == kHead || slot == kStroke) {
        const EngineDef* e = db.FindEngine(car.engine_id);
        return e == nullptr || e->layout != "ROTARY";
    }
    return true;
}

std::vector<int> PlacesOf(const GameDatabase& db, const OwnedCar& car, int category) {
    switch (category) {
        case 0: {
            std::vector<int> out;
            for (int slot : {kIntake, kExhaust, kCams, kInternals, kEcu, kBooster, kWastegate, kIntercooler, kWaterMeth, kHead, kStroke, kIgnition, kPulleys, kOilCooler, kFuelCooler, kNitro}) {
                if (Offered(db, car, slot)) out.push_back(slot);
            }
            return out;
        }
        case 1: return {kBrakes, kSuspension, kTractionBars, kWheelieBar, kUndertray, kWeight};
        case 2: return {kClutch, kGearbox, kShifter, kGearset, kDifferential, kDriveshaft};
        case 3: return {kTires, kRims};
        case UiScreens::kConversion: return {kEngine, kAspiration, kDrive};
        default: return {};
    }
}

ShopPlace NameOf(const GameDatabase& db, const OwnedCar& car, int slot) {
    switch (slot) {
        case kIntake: return {"ADMISSÃO", "O ar que entra."};
        case kExhaust: return {"ESCAPE", "Os gases que saem, e a voz do motor."};
        case kCams: return {"CAMES", "Quanto e quando abrem as válvulas."};
        case kInternals: return {"INTERNOS", "Pistões e bielas que aguentem o resto."};
        case kEcu: return {"ECU", "Mapas de motor, ignição e launch control."};
        case kWeight: return {"PESO", "Tirar o que não faz falta."};
        case kBrakes: return {"TRAVÕES", "Seguram o carro no burnout e no fim da pista."};
        case kClutch: return {"EMBRAIAGEM", "Aguenta o binário e encurta as passagens."};
        case kTires: return {"PNEUS", "O que mais tempo tira no arranque."};
        case kAspiration: return {"ASPIRAÇÃO", "Dar um turbo, dois ou um compressor ao motor."};
        case kNitro: return {"NITRO", "Cavalos de sobra durante uns segundos."};
        case kEngine: return {"MOTOR", "Trocar o motor inteiro por outro."};
        case kGearbox: return {"CAIXA", "Mais relações e passagens mais rápidas."};
        case kDrive: return {"TRAÇÃO", "Que rodas puxam: frente, trás ou todas."};
        case kIntercooler: return {"INTERCOOLER", "Arrefece o ar que sai do turbo."};
        case kOilCooler: return {"RADIADOR DE ÓLEO", "Mantém o motor longe do limite."};
        case kFuelCooler: return {"COMBUSTÍVEL FRIO", "Baixa a temperatura da combustão."};
        case kDifferential: return {"DIFERENCIAL", "Prende as duas rodas que puxam."};
        case kSuspension: return {"SUSPENSÃO", "Põe o peso onde faz falta."};
        case kWheelieBar: return {"ANTI-CAVALINHO", "Segura a frente no chão."};
        case kBooster: {
            const std::string kind = BoostKind(db, car);
            return {kind == "SUPERCHARGER" ? "COMPRESSOR" : (kind == "TWIN_TURBO" ? "TURBOS" : "TURBO"), "O mesmo sistema, em tamanhos maiores."};
        }
        case kHead: return {"CABEÇA DO MOTOR", "As condutas e as válvulas por onde o motor respira."};
        case kStroke: return {"CILINDRADA", "Um motor maior no mesmo bloco: mais binário, menos rotação."};
        case kIgnition: return {"IGNIÇÃO", "A faísca que queima a mistura toda e afasta a detonação."};
        case kPulleys: return {"ACESSÓRIOS", "O que o motor arrasta sem precisar: polias, bomba e alternador."};
        case kWastegate: return {"COLETOR DO TURBO", "Faz o turbo acordar mais cedo."};
        case kWaterMeth: return {"ÁGUA-METANOL", "Arrefece a mistura e deixa subir a pressão."};
        case kDriveshaft: return {"VEIOS", "Menos força perdida entre a caixa e as rodas."};
        case kTractionBars: return {"BARRAS DE TRAÇÃO", "Não deixam as rodas saltar no arranque."};
        case kUndertray: return {"FUNDO PLANO", "Menos ar a travar o carro. Rende na milha."};
        case kShifter: return {"COMANDO DA CAIXA", "Passagens mais rápidas, seja qual for a caixa."};
        case kGearset: return {"CARRETOS", "Dentes direitos: menos perdas e o assobio da competição."};
        case kRims: return {"JANTES", "Estilo, tamanho e cor, na oficina visual."};
        default: return {"", ""};
    }
}

const MechSlot* SimpleSlot(int slot) {
    static const std::map<int, std::string> categories = {
        {kIntake, "intake"}, {kExhaust, "exhaust"}, {kCams, "camshaft"}, {kInternals, "internals"}, {kEcu, "ecu"}, {kWeight, "weight_reduction"}, {kBrakes, "brakes"}, {kClutch, "clutch"}, {kTires, "tires"},
        {kIntercooler, "intercooler"}, {kOilCooler, "oil_cooler"}, {kFuelCooler, "fuel_cooler"}, {kDifferential, "differential"}, {kSuspension, "suspension"}, {kWheelieBar, "wheelie_bar"},
        {kHead, "head"}, {kStroke, "stroke"}, {kIgnition, "ignition"}, {kPulleys, "pulleys"}, {kWastegate, "wastegate"}, {kWaterMeth, "water_meth"}, {kDriveshaft, "driveshaft"},
        {kTractionBars, "traction_bars"}, {kUndertray, "undertray"}, {kShifter, "shifter"}, {kGearset, "gearset"}};
    const auto it = categories.find(slot);
    if (it == categories.end()) return nullptr;
    for (const MechSlot& s : kMechSlots) {
        if (it->second == s.category) return &s;
    }
    return nullptr;
}

OwnedCar WithBooster(const GameDatabase& db, const OwnedCar& draft, const ForcedInductionDef& fi) {
    OwnedCar car = draft;
    car.fi_id = fi.id;
    const ComputedCarStats st = db.ComputeCarStats(car);
    const EngineDef* e = db.FindEngine(car.engine_id);
    car.tuning.boost_target_bar = fi.type == "STOCK" ? (e != nullptr ? e->stock_boost_bar : 0.0f) : std::min(st.max_boost_bar, fi.max_boost_bar * 0.85f);
    if (fi.type == "SINGLE_TURBO" || fi.type == "TWIN_TURBO") {
        // Launch high enough for the turbo to be awake
        const float span = st.redline_rpm - st.idle_rpm;
        car.tuning.launch_control_rpm = std::max(car.tuning.launch_control_rpm, std::round((st.idle_rpm + span * std::min(0.82f, fi.min_spool_rpm_ratio + 0.26f)) / 100.0f) * 100.0f);
    }
    return car;
}

// Some parts are only for the quickest cars: a car has to be of that class before it gets them
bool Allowed(const GameDatabase& db, const OwnedCar& car, const MechPartDef& part) {
    return part.min_class.empty() || ClassOf(IndexOf(db, car)) >= ClassFromName(part.min_class);
}

// Takes those parts off a car that is no longer of their class, for the best ones that are already paid for. False = nothing to take
bool DropForbidden(const GameDatabase& db, const OwnedCar& saved, OwnedCar& draft) {
    bool dropped = false;
    for (const MechSlot& slot : kMechSlots) {
        const MechPartDef* on = db.FindMechPart(draft.*slot.car);
        if (on == nullptr || Allowed(db, draft, *on)) continue;
        const MechPartDef* best = nullptr;
        for (const MechPartDef* mp : db.GetMechPartsByCategory(slot.category)) {
            const bool owned = mp->price == 0 || saved.unlocked_items.count(slot.kit != nullptr ? OwnedCar::EnginePartKey(draft.engine_id, mp->id) : mp->id) > 0;
            if (mp->min_class.empty() && owned && (best == nullptr || mp->stage > best->stage)) best = mp;
        }
        if (best == nullptr) continue;
        draft.*slot.car = best->id;
        dropped = true;
    }
    return dropped;
}

std::vector<ShopEntry> EntriesOf(const GameDatabase& db, const OwnedCar& saved, const OwnedCar& draft, int slot, int engine_type, int engine_trait, int engine_sort) {
    std::vector<ShopEntry> out;
    const CarDef* cdef = db.FindCar(draft.car_id);
    const bool same_engine = saved.engine_id == draft.engine_id;
    if (const MechSlot* s = SimpleSlot(slot)) {
        const bool of_engine = s->kit != nullptr;
        for (const MechPartDef* mp : db.GetMechPartsByCategory(s->category)) {
            OwnedCar pv = draft;
            pv.*(s->car) = mp->id;
            if (slot == kStroke && draft.*(s->car) != mp->id) {
                // An engine that revs less has to be launched lower, and needs a longer final drive for the same speeds
                const float before = db.ComputeCarStats(draft).redline_rpm;
                const float after = db.ComputeCarStats(pv).redline_rpm;
                pv.tuning.launch_control_rpm = std::min(pv.tuning.launch_control_rpm, std::floor((after - 300.0f) / 100.0f) * 100.0f);
                pv.tuning.final_drive = std::clamp(draft.tuning.final_drive * after / std::max(1000.0f, before), 1.9f, 7.0f);
            }
            const bool fitted = saved.*(s->car) == mp->id && (!of_engine || same_engine);
            const bool owned = mp->price == 0 || fitted || (of_engine ? saved.OwnsEnginePart(draft.engine_id, mp->id) : saved.unlocked_items.count(mp->id) > 0);
            const bool on = draft.*(s->car) == mp->id;
            out.push_back({mp->id, mp->name, mp->price, on, owned, pv, on || Allowed(db, draft, *mp) ? std::string() : mp->min_class});
        }
        return out;
    }
    auto owns_booster = [&](const ForcedInductionDef& fi) { return fi.price == 0 || saved.OwnsEnginePart(draft.engine_id, fi.id) || (saved.fi_id == fi.id && same_engine); };
    switch (slot) {
        case kAspiration: {
            // One of each kind, the smallest. The bigger ones are bought afterwards, in the engine room
            const EngineDef* e = db.FindEngine(draft.engine_id);
            const ForcedInductionDef* now = db.FindForcedInduction(draft.fi_id);
            const std::string type_now = now != nullptr ? now->type : "STOCK";
            std::vector<std::string> seen;
            for (const ForcedInductionDef& fi : db.ForcedInductions()) {
                if (std::find(seen.begin(), seen.end(), fi.type) != seen.end()) continue;
                seen.push_back(fi.type);
                const std::string factory = e == nullptr || e->stock_aspiration == "NA" ? "Atmosférico (de origem)" : e->stock_aspiration == "SUPERCHARGER" ? "Compressor de origem" : e->stock_aspiration == "TURBO" ? "Turbo de origem" : "Turbos de origem";
                const char* const name = fi.type == "SINGLE_TURBO" ? "Um turbo" : fi.type == "TWIN_TURBO" ? "Dois turbos" : fi.type == "SUPERCHARGER" ? "Compressor" : factory.c_str();
                const bool on = fi.type == type_now;
                out.push_back({on ? draft.fi_id : fi.id, name, fi.price, on, on ? owns_booster(*now) : owns_booster(fi), on ? draft : WithBooster(db, draft, fi)});
            }
            break;
        }
        case kBooster: {
            const std::string kind = BoostKind(db, draft);
            const EngineDef* e = db.FindEngine(draft.engine_id);
            for (const ForcedInductionDef& fi : db.ForcedInductions()) {
                const bool factory = fi.type == "STOCK" && e != nullptr && e->stock_aspiration != "NA";
                if (!factory && fi.type != kind) continue;
                const bool on = draft.fi_id == fi.id;
                out.push_back({fi.id, factory ? "De origem" : fi.name, fi.price, on, owns_booster(fi), on ? draft : WithBooster(db, draft, fi)});
            }
            break;
        }
        case kNitro: {
            for (const NitrousDef& nos : db.NitrousKits()) {
                OwnedCar pv = draft;
                pv.nos_id = nos.id;
                out.push_back({nos.id, nos.name, nos.price, draft.nos_id == nos.id, saved.unlocked_items.count(nos.id) > 0 || nos.price == 0 || saved.nos_id == nos.id, pv});
            }
            if (draft.nos_id == "nos_none") break;
            const int have = saved.OwnedBottles();
            for (int n = 1; n <= GameDatabase::kMaxBottles; ++n) {
                OwnedCar pv = draft;
                pv.nos_bottles = n;
                out.push_back({"bottles_" + std::to_string(n), n == 1 ? std::string("1 garrafa") : std::string(TextFormat("%d garrafas", n)), db.BottlePrice(have, n), draft.nos_bottles == n, n <= have, pv});
            }
            break;
        }
        case kDrive: {
            if (cdef == nullptr) break;
            for (const DrivetrainDef& d : db.Drivetrains()) {
                OwnedCar pv = draft;
                const bool stock = d.type == cdef->drivetrain;
                pv.drive = stock ? std::string() : d.type;
                out.push_back({d.type, d.name + (stock ? " (origem)" : ""), stock ? 0 : d.price, draft.Drive(*cdef) == d.type,
                               stock || saved.Drive(*cdef) == d.type || saved.unlocked_items.count("drive_" + d.type) > 0, pv});
            }
            break;
        }
        case kGearbox: {
            for (const GearboxDef& gb : db.Gearboxes()) {
                OwnedCar pv = draft;
                const bool on = draft.gearbox_id == gb.id;
                if (!on) db.InstallGearbox(pv, gb.id);
                out.push_back({gb.id, gb.name, gb.price, on, saved.unlocked_items.count(gb.id) > 0 || gb.price == 0 || saved.gearbox_id == gb.id, pv});
            }
            break;
        }
        case kEngine: {
            const std::string stock_id = cdef != nullptr ? cdef->stock_engine_id : std::string();
            std::vector<const EngineDef*> found = FindSwapEngines(db, stock_id, engine_type, engine_trait);
            std::stable_sort(found.begin(), found.end(), [&](const EngineDef* a, const EngineDef* b) {
                if (engine_sort == 1) return a->peak_hp > b->peak_hp;
                if (engine_sort == 2) return a->weight_kg < b->weight_kg;
                return (a->id == stock_id ? 0 : a->swap_price) < (b->id == stock_id ? 0 : b->swap_price);
            });
            for (const EngineDef* eng : found) {
                const bool stock = eng->id == stock_id;
                out.push_back({eng->id, eng->code + "  " + eng->name + (stock ? " (origem)" : ""), stock ? 0 : eng->swap_price, draft.engine_id == eng->id,
                               stock || saved.unlocked_items.count(eng->id) > 0 || saved.engine_id == eng->id, WithEngine(db, saved, draft, *eng)});
            }
            break;
        }
        default: break;
    }
    return out;
}

// Heat that stays in the engine at full boost and speed, against what leaves with the air
float HeatOf(const GameDatabase& db, const OwnedCar& c, const ComputedCarStats& st) {
    const MechPartDef* fuel = db.FindMechPart(c.fuel_cooler_id);
    const bool boosted = st.has_turbo || st.has_supercharger;
    return (fuel != nullptr ? fuel->heat_mult : 1.0f) * (boosted ? 0.45f + 0.55f * st.boost_heat_mult : 1.0f) / (0.55f + 0.45f * st.airflow_mult) * 100.0f;
}

struct Gain {
    std::string text;            // empty = nothing worth telling
    bool good = true;
};

// What a part changes the most, in a few letters for its tile
Gain GainOf(const GameDatabase& db, int slot, const std::string& id, const OwnedCar& a, const ComputedCarStats& sa, const OwnedCar& b, const ComputedCarStats& sb) {
    auto tell = [](float d, float least, const char* format, bool lower_is_better) {
        return std::abs(d) < least ? Gain{} : Gain{TextFormat(format, d), (d > 0.0f) != lower_is_better};
    };
    switch (slot) {
        case kWeight: return tell(sb.total_weight_kg - sa.total_weight_kg, 0.5f, "%+.0f kg", true);
        case kBrakes: return tell((sb.brake_force_n / std::max(1000.0f, sa.brake_force_n) - 1.0f) * 100.0f, 0.5f, "%+.0f%% travagem", false);
        case kTires: return tell((sb.base_tire_grip / std::max(0.5f, sa.base_tire_grip) - 1.0f) * 100.0f, 0.5f, "%+.0f%% aderência", false);
        case kClutch:
        case kShifter:
        case kGearbox: return tell((sb.shift_duration_sec - sa.shift_duration_sec) * 1000.0f, 0.9f, "%+.0f ms", true);
        case kDifferential: return tell((sb.diff_gain - sa.diff_gain) * 100.0f, 0.05f, "%+.1f%% tração", false);
        case kTractionBars: return tell((sb.base_tire_grip / std::max(0.5f, sa.base_tire_grip) - 1.0f) * 100.0f, 0.05f, "%+.1f%% aderência", false);
        case kUndertray: return tell((sb.drag_mult / std::max(0.1f, sa.drag_mult) - 1.0f) * 100.0f, 0.05f, "%+.1f%% de ar", true);
        case kWastegate: return tell((sb.spool_mult / std::max(0.1f, sa.spool_mult) - 1.0f) * 100.0f, 0.5f, "%+.0f%% resposta", false);
        case kIgnition:
        case kWaterMeth: {
            if (sb.diesel) return tell((sb.smoke - sa.smoke) * 100.0f, 0.5f, "%+.0f%% fumo", true);
            const MechPartDef* from = db.FindMechPart(slot == kIgnition ? a.ignition_id : a.water_id);
            const MechPartDef* to = db.FindMechPart(slot == kIgnition ? b.ignition_id : b.water_id);
            return tell((to != nullptr ? to->octane_bonus : 0.0f) - (from != nullptr ? from->octane_bonus : 0.0f), 0.05f, "%+.1f octanas", false);
        }
        case kIntercooler:
        case kOilCooler:
        case kFuelCooler: return tell(HeatOf(db, b, sb) - HeatOf(db, a, sa), 0.5f, "%+.0f%% calor", true);
        case kInternals: return tell(sb.max_safe_temp_c - sa.max_safe_temp_c, 0.5f, "%+.0f°C de limite", false);
        case kDriveshaft:
        case kGearset:
        case kDrive: return tell((1.0f - sb.driveline_efficiency - (1.0f - sa.driveline_efficiency)) * 100.0f, 0.05f, "%+.1f%% perdas", true);
        case kNitro: {
            if (id.rfind("bottles_", 0) == 0) return tell(static_cast<float>(b.nos_bottles - a.nos_bottles), 0.5f, "%+.0f jatos", false);
            const NitrousDef* na = db.FindNitrous(a.nos_id);
            const NitrousDef* nb = db.FindNitrous(b.nos_id);
            return tell(((nb != nullptr ? nb->power_kw_bonus : 0.0f) - (na != nullptr ? na->power_kw_bonus : 0.0f)) * 1.3596f, 0.5f, "%+.0f CV", false);
        }
        default: return tell(sb.peak_hp - sa.peak_hp, 0.5f, "%+.0f CV", false);
    }
}

struct Rating {
    const char* name;
    float value;                 // 0 to 10
};

// The car in six numbers
std::array<Rating, 6> RatingsOf(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& st) {
    const CarDef* def = db.FindCar(car.car_id);
    const std::string drive = def != nullptr ? car.Drive(*def) : std::string("RWD");
    auto ten = [](float v) { return std::clamp(v, 0.0f, 1.0f) * 10.0f; };
    const float push = drive == "AWD" ? 1.0f : (drive == "RWD" ? 0.88f : 0.74f);
    const float ton = st.peak_hp / std::max(400.0f, st.total_weight_kg) * 1000.0f;
    return {{{"Velocidade", ten((std::cbrt(st.peak_hp * st.driveline_efficiency / st.drag_mult) - 3.4f) / 9.6f)},
             {"Aceleração", ten(std::log(std::max(1.0f, ton / 55.0f)) / 3.7f)},
             {"Arranque", ten((st.base_tire_grip * (1.0f + st.diff_gain) * push - 0.62f) / 1.35f)},
             {"Passagens", ten(1.0f - (st.shift_duration_sec - 0.03f) / 0.40f)},
             {"Leveza", ten((2050.0f - st.total_weight_kg) / 1450.0f)},
             {"Travagem", ten((st.brake_force_n / std::max(400.0f, st.total_weight_kg) - 6.0f) / 26.0f)}}};
}

void DrawArrow(float x, float y, bool up, Color c) {
    if (up) DrawTriangle(Vector2{x, y - 6.0f}, Vector2{x - 6.0f, y + 5.0f}, Vector2{x + 6.0f, y + 5.0f}, c);
    else DrawTriangle(Vector2{x, y + 6.0f}, Vector2{x + 6.0f, y - 5.0f}, Vector2{x - 6.0f, y - 5.0f}, c);
}

constexpr Color kUp{96, 236, 136, 255};
constexpr Color kDown{255, 104, 88, 255};
constexpr Color kSoft{178, 192, 220, 255};

// Name, description and the six numbers, from the car as it is to the car as it would be
void DrawDetails(const GameDatabase& db, Rectangle r, const std::string& title, const std::string& text, const std::string& price, Color price_color, const OwnedCar& from, const OwnedCar& to) {
    DrawPanel(r);
    const int before = IndexOf(db, from);
    const int after = IndexOf(db, to);
    const float badge = r.x + r.width - 78.0f;
    DrawClassBadge(after, badge, r.y + 10.0f, 26.0f);
    float left = badge;
    if (before != after) {
        DrawClassBadge(before, badge - 90.0f, r.y + 10.0f, 26.0f);
        DrawTextCentered(">", badge - 12.0f, r.y + 13.0f, 20, 20.0f, after > before ? kUp : kDown);
        left -= 90.0f;
    }
    const float pw = price.empty() ? 0.0f : static_cast<float>(MeasureText(price.c_str(), 19)) + 16.0f;
    DrawTextFit(title, r.x + 16.0f, r.y + 12.0f, 20, left - pw - r.x - 28.0f, tile::kAmber);
    if (!price.empty()) DrawText(price.c_str(), static_cast<int>(left - pw), static_cast<int>(r.y + 13.0f), 19, price_color);
    DrawTextWrapped(text, Rectangle{r.x + 16.0f, r.y + 42.0f, r.width - 32.0f, r.height - 142.0f}, 15, Color{198, 210, 232, 255}, 12);

    const std::array<Rating, 6> a = RatingsOf(db, from, db.ComputeCarStats(from));
    const std::array<Rating, 6> b = RatingsOf(db, to, db.ComputeCarStats(to));
    const float col = (r.width - 32.0f) * 0.5f;
    for (size_t i = 0; i < a.size(); ++i) {
        const float x = r.x + 16.0f + (i >= 3 ? col : 0.0f);
        const float y = r.y + r.height - 90.0f + static_cast<float>(i % 3) * 28.0f;
        const float d = b[i].value - a[i].value;
        const bool changed = std::abs(d) >= 0.05f;
        const Color c = changed ? (d > 0.0f ? kUp : kDown) : Color{230, 236, 248, 255};
        DrawText(a[i].name, static_cast<int>(x), static_cast<int>(y), 16, kSoft);
        const Rectangle bar{x + 92.0f, y + 4.0f, col - 170.0f, 10.0f};
        // What it gains or loses is the piece in colour
        if (changed) DrawMeter(bar, std::max(a[i].value, b[i].value) * 0.1f, c, false, true);
        DrawMeter(bar, std::min(a[i].value, b[i].value) * 0.1f, Color{206, 216, 236, 255}, false, true, !changed);
        if (changed) DrawArrow(x + col - 62.0f, y + 9.0f, d > 0.0f, c);
        DrawText(TextFormat("%.1f", b[i].value), static_cast<int>(x + col - 50.0f), static_cast<int>(y), 17, c);
    }
}

// Torque and power against the engine speed: bright for the car as it would be, dim for the car as it is
void DrawCurves(const GameDatabase& db, Rectangle r, const OwnedCar& from, const OwnedCar& to) {
    DrawPanel(r);
    const ComputedCarStats sa = db.ComputeCarStats(from);
    const ComputedCarStats sb = db.ComputeCarStats(to);
    constexpr int kPoints = 44;
    const float rpm_max = std::ceil(std::max(sa.redline_rpm, sb.redline_rpm) / 1000.0f) * 1000.0f;
    const float top = std::ceil(std::max({sa.peak_hp, sb.peak_hp, sa.peak_torque_nm, sb.peak_torque_nm}) * 1.06f / 100.0f) * 100.0f;
    const Rectangle plot{r.x + 58.0f, r.y + 16.0f, r.width - 270.0f, r.height - 46.0f};
    for (int k = 0; k <= 4; ++k) {
        const float y = plot.y + plot.height * static_cast<float>(k) * 0.25f;
        DrawLineEx(Vector2{plot.x, y}, Vector2{plot.x + plot.width, y}, 1.0f, Color{54, 64, 86, 255});
        if (k % 2 == 0) {
            const char* const v = TextFormat("%.0f", top * (1.0f - static_cast<float>(k) * 0.25f));
            DrawText(v, static_cast<int>(plot.x - 8.0f) - MeasureText(v, 14), static_cast<int>(y - 7.0f), 14, kSoft);
        }
    }
    for (float rpm = 0.0f; rpm <= rpm_max; rpm += 1000.0f) {
        const float x = plot.x + plot.width * rpm / rpm_max;
        DrawLineEx(Vector2{x, plot.y}, Vector2{x, plot.y + plot.height}, 1.0f, Color{54, 64, 86, 160});
        if (static_cast<int>(rpm / 1000.0f) % 2 == 0) DrawTextCentered(TextFormat("%.0f", rpm / 1000.0f), x, plot.y + plot.height + 6.0f, 14, 30.0f, kSoft);
    }
    DrawText("x1000 rpm", static_cast<int>(plot.x + plot.width + 12.0f), static_cast<int>(plot.y + plot.height + 6.0f), 13, kSoft);
    auto trace = [&](const OwnedCar& car, const ComputedCarStats& st, bool bright) {
        const float boost = std::clamp(car.tuning.boost_target_bar, 0.0f, st.max_boost_bar);
        Vector2 tq0{}, hp0{};
        for (int i = 0; i < kPoints; ++i) {
            const float rpm = st.idle_rpm + (st.redline_rpm - st.idle_rpm) * static_cast<float>(i) / static_cast<float>(kPoints - 1);
            const float nm = db.SampleEngineTorqueNm(car, rpm, boost, false);
            const float x = plot.x + plot.width * rpm / rpm_max;
            const Vector2 tq{x, plot.y + plot.height * (1.0f - std::min(1.0f, nm / top))};
            const Vector2 hp{x, plot.y + plot.height * (1.0f - std::min(1.0f, nm * rpm / 7127.0f / top))};
            if (i > 0) {
                const unsigned char alpha = bright ? 255 : 86;
                DrawLineEx(tq0, tq, bright ? 3.2f : 2.0f, Color{255, 92, 82, alpha});
                DrawLineEx(hp0, hp, bright ? 3.2f : 2.0f, Color{255, 196, 52, alpha});
            }
            tq0 = tq;
            hp0 = hp;
        }
    };
    trace(from, sa, false);
    trace(to, sb, true);
    auto legend = [&](float y, const char* name, float before, float after, const char* unit, Color c) {
        const float x = plot.x + plot.width + 18.0f;
        DrawRectangleRec(Rectangle{x, y, 5.0f, 44.0f}, c);
        DrawText(name, static_cast<int>(x + 14.0f), static_cast<int>(y), 14, kSoft);
        const char* const v = TextFormat("%.0f %s", after, unit);
        DrawText(v, static_cast<int>(x + 14.0f), static_cast<int>(y + 18.0f), 24, RAYWHITE);
        const float d = after - before;
        if (std::abs(d) >= 0.5f) DrawText(TextFormat("%+.0f", d), static_cast<int>(x + 24.0f) + MeasureText(TextFormat("%.0f %s", after, unit), 24), static_cast<int>(y + 23.0f), 18, d > 0.0f ? kUp : kDown);
    };
    legend(r.y + 18.0f, "POTÊNCIA", sa.peak_hp, sb.peak_hp, "CV", Color{255, 196, 52, 255});
    legend(r.y + 78.0f, "BINÁRIO", sa.peak_torque_nm, sb.peak_torque_nm, "Nm", Color{255, 92, 82, 255});
}

// Frosted dark-glass tile for one thing of the shop, with optional tier accent strip (0=steel, 1=ice, 2=violet, 3+=gold)
void DrawShopTile(Rectangle r, bool selected, bool fitted, int tier = -1) {
    const Color accent = tier >= 0 ? PartTierColor(tier) : (fitted ? Color{78, 226, 146, 255} : Color{84, 108, 152, 255});
    const Color top = selected ? look::Mix(Color{30, 38, 56, 236}, accent, 0.28f)
                               : (fitted ? Color{22, 54, 44, 228} : look::Mix(Color{18, 24, 36, 226}, accent, tier > 0 ? 0.14f : 0.04f));
    const Color bottom = selected ? Color{18, 24, 36, 240} : (fitted ? Color{13, 30, 26, 232} : Color{11, 15, 23, 232});
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(r.height), top, bottom);
    if (tier >= 0) {
        DrawRectangleRec(Rectangle{r.x, r.y, r.width, 3.0f}, accent);
    } else if (fitted) {
        DrawRectangleRec(Rectangle{r.x, r.y, r.width, 2.5f}, Color{78, 226, 146, 220});
    }
    if (selected) look::Shine(r, accent, 0.22f);
}

void DrawShopFrame(Rectangle r, bool selected, int tier = -1) {
    if (!selected) {
        const Color rim = tier > 0 ? look::Faint(PartTierColor(tier), 0.45f) : Color{255, 255, 255, 32};
        DrawRectangleLinesEx(r, 1.2f, rim);
        return;
    }
    const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(GetTime()) * 4.6f);
    const Color col = tier >= 1 ? PartTierColor(tier) : tile::kAmber;
    look::Glow(r, col, 0.5f + 0.65f * pulse, 4.0f);
    DrawRectangleLinesEx(Rectangle{r.x - 2.0f, r.y - 2.0f, r.width + 4.0f, r.height + 4.0f}, 2.0f, col);
    look::CornerBrackets(Rectangle{r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f}, look::Mix(col, RAYWHITE, 0.25f), 11.0f, 2.4f);
}

void DrawChip(const std::string& text, float right, float y, Color back, Color ink) {
    const float w = static_cast<float>(MeasureText(text.c_str(), 14)) + 12.0f;
    DrawRectangleRounded(Rectangle{right - w, y, w, 19.0f}, 0.35f, 4, back);
    DrawText(text.c_str(), static_cast<int>(right - w + 6.0f), static_cast<int>(y + 3.0f), 14, ink);
}

int CartTotal(const GameDatabase& db, const OwnedCar& saved, const OwnedCar& draft) {
    int total = 0;
    for (const CartLineItem& item : CollectCartItems(db, saved, draft)) total += item.price;
    return total;
}

}  // namespace

void UiScreens::HandleMechUpgrades(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   float dt, int sw, int sh) {
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    if (draft_car_uid_ != car->uid) {
        draft_car_ = *car;
        draft_car_uid_ = car->uid;
        show_cart_modal_ = false;
    }
    if (DropForbidden(db, *car, draft_car_)) ShowToast("O carro deixou de ser de classe X e as peças só dessa classe saíram. Continuam a ser tuas.", Color{255, 190, 90, 255});
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    const bool asking_swap = !swap_engine_id_.empty();
    const bool window = show_cart_modal_ || asking_swap;

    // Back: one step up, and out of the shop only with the bill settled
    const bool want_back = !asking_swap && (raw_in.cancel || header_back_clicked_);
    header_back_clicked_ = false;
    if (want_back) {
        audio.TriggerUiClick();
        if (show_cart_modal_) {
            show_cart_modal_ = false;
        } else if (shop_level_ > 0) {
            --shop_level_;
        } else if (sim_on_ || CollectCartItems(db, *car, draft_car_).empty()) {
            FitForFree(db, *car);
            save_mgr.Save(save);
            screen_ = shop_back_;
            return;
        } else {
            show_cart_modal_ = true;
        }
    }
    const InputState in = window || want_back ? raw_in.WithoutMenu() : raw_in;
    g_pointer_blocked = window;
    const auto over = [&](Rectangle r) { return !window && CheckCollisionPointRec(GetMousePosition(), r); };
    const bool tapped = !window && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    // The turbo leaves the engine room when the engine loses it
    std::vector<int> places = PlacesOf(db, draft_car_, shop_category_);
    if (shop_level_ == 2 && std::find(places.begin(), places.end(), mech_tab_idx_) == places.end()) shop_level_ = 1;

    // The shoulders go through the categories, or through the places of this one
    const int turn = in.tab_next ? 1 : (in.tab_prev ? -1 : 0);
    if (turn != 0 && shop_level_ == 1) {
        do shop_category_ = (shop_category_ + turn + 6) % 6;
        while (shop_category_ == kAero);
        places = PlacesOf(db, draft_car_, shop_category_);
        shop_cursor_ = 0;
        audio.TriggerUiClick();
    } else if (turn != 0 && shop_level_ == 2) {
        const int n = static_cast<int>(places.size());
        int at = static_cast<int>(std::find(places.begin(), places.end(), mech_tab_idx_) - places.begin());
        do at = (at + turn + n) % n;
        while (places[static_cast<size_t>(at)] == kRims);
        mech_tab_idx_ = places[static_cast<size_t>(at)];
        shop_cursor_ = at;
        mech_item_idx_ = -1;
        audio.TriggerUiClick();
    }
    const bool engines = shop_level_ == 2 && mech_tab_idx_ == kEngine;

    std::vector<ShopEntry> entries;
    if (shop_level_ == 2) {
        entries = EntriesOf(db, *car, draft_car_, mech_tab_idx_, engine_type_, engine_trait_, engine_sort_);
        if (entries.empty() && engines) {
            engine_type_ = engine_trait_ = 0;
            entries = EntriesOf(db, *car, draft_car_, mech_tab_idx_, 0, 0, engine_sort_);
        }
        if (entries.empty()) {
            shop_level_ = 1;
            return;
        }
        if (mech_item_idx_ < 0) {
            // Opens on the part that is fitted
            for (size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].in_draft && mech_item_idx_ < 0) mech_item_idx_ = static_cast<int>(i);
            }
        }
        mech_item_idx_ = std::clamp(mech_item_idx_, 0, static_cast<int>(entries.size()) - 1);
    }

    // ---- Moving about: a grid of three columns, or the list of engines ---------------------------------------------
    constexpr int kCols = 3;
    const int count = shop_level_ == 0 ? 6 : (shop_level_ == 1 ? static_cast<int>(places.size()) : static_cast<int>(entries.size()));
    int& cursor = shop_level_ == 0 ? shop_category_ : (shop_level_ == 1 ? shop_cursor_ : mech_item_idx_);
    cursor = std::clamp(cursor, 0, count - 1);
    const int before = cursor;
    const float wheel = window ? 0.0f : GetMouseWheelMove();
    const int row_step = engines ? 1 : kCols;
    if (in.nav_up || wheel > 0.2f) cursor = cursor >= row_step ? cursor - row_step : (engines ? count - 1 : cursor);
    if (in.nav_down || wheel < -0.2f) cursor = cursor + row_step < count ? cursor + row_step : (engines ? 0 : (cursor / kCols < (count - 1) / kCols ? count - 1 : cursor));
    if (!engines && in.nav_left) cursor = std::max(0, cursor - 1);
    if (!engines && in.nav_right) cursor = std::min(count - 1, cursor + 1);
    if (cursor != before) audio.TriggerUiClick();

    // ---- The car, on the right -------------------------------------------------------------------------------------
    const CarDef* cdef = db.FindCar(draft_car_.car_id);
    const OwnedCar& shown = shop_level_ == 2 && !entries[static_cast<size_t>(mech_item_idx_)].in_draft ? entries[static_cast<size_t>(mech_item_idx_)].car : draft_car_;
    const ComputedCarStats shown_stats = db.ComputeCarStats(shown);
    RevEngine(db, shown, shown_stats, in, audio, dt, window ? Rectangle{} : Rectangle{946.0f, engines ? 68.0f : 396.0f, 310.0f, 52.0f});
    const Rectangle zone = engines ? Rectangle{560.0f, 62.0f, 700.0f, 218.0f} : Rectangle{560.0f, 62.0f, 700.0f, 392.0f};
    CarRenderPose pose;
    pose.px_per_meter = std::min(engines ? 98.0f : 138.0f, (zone.width - 60.0f) / (cdef != nullptr ? cdef->visual.length_m : 4.5f));
    pose.rear_bumper_screen_x = zone.x + (zone.width - (cdef != nullptr ? cdef->visual.length_m : 4.5f) * pose.px_per_meter) * 0.5f;
    pose.ground_screen_y = zone.y + zone.height - (engines ? 26.0f : 60.0f);
    const CarRenderAnchors anchors = car_renderer.DrawCarShowroom(db, draft_car_, pose);
    const int pointed = shop_level_ == 2 ? mech_tab_idx_ : (shop_level_ == 1 ? places[static_cast<size_t>(shop_cursor_)] : -1);
    if (!engines) {
        const Rectangle xray_btn{zone.x + zone.width - 134.0f, zone.y + 6.0f, 124.0f, 28.0f};
        if (show_xray_) {
            DrawCarXRayOverlay(db, shown, cdef, pose, anchors, zone, static_cast<float>(GetTime()));
        } else if (pointed >= 0 && pointed != kRims) {
            DrawCarPartLocationOverlay(zone, cdef, cdef != nullptr ? shown.Drive(*cdef) : std::string("RWD"), pose, anchors, pointed, static_cast<float>(GetTime()));
        }
        const bool xray_hov = !window && CheckCollisionPointRec(GetMousePosition(), xray_btn);
        look::Box(xray_btn, show_xray_ ? Color{22, 68, 92, 236} : (xray_hov ? Color{34, 46, 68, 232} : Color{14, 19, 30, 214}),
                  show_xray_ ? look::kIce : look::kEdge, show_xray_ ? 1.8f : 1.2f, 6.0f);
        DrawTextCentered(std::string(in.using_gamepad ? "[X] " : "") + (show_xray_ ? "RAIO-X: ON" : "RAIO-X"), xray_btn.x + xray_btn.width * 0.5f, xray_btn.y + 6.0f, 14, xray_btn.width - 10.0f,
                         show_xray_ ? look::kIce : look::kSoft);
        if (!window && ((xray_hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || in.x_pressed)) {
            show_xray_ = !show_xray_;
            audio.TriggerUiClick();
        }
    } else if (pointed >= 0 && pointed != kRims) {
        DrawCarPartLocationOverlay(zone, cdef, cdef != nullptr ? shown.Drive(*cdef) : std::string("RWD"), pose, anchors, pointed, static_cast<float>(GetTime()));
    }
    DrawTopHeader(db, save, "MECÂNICA", raw_in.using_gamepad, sw);

    // ---- The tiles, on the left ------------------------------------------------------------------------------------
    const Rectangle grid{20.0f, 106.0f, 528.0f, engines ? 544.0f : 348.0f};
    std::string path = shop_level_ == 0 ? std::string("LOJA DE PEÇAS") : std::string(kCategories[static_cast<size_t>(shop_category_)].name);
    if (shop_level_ == 2) path += "  >  " + std::string(NameOf(db, draft_car_, mech_tab_idx_).name);

    const Rectangle details = engines ? Rectangle{560.0f, 286.0f, 700.0f, 168.0f} : Rectangle{20.0f, 462.0f, 528.0f, 190.0f};
    const Rectangle curves{560.0f, 462.0f, 700.0f, 190.0f};
    const float gap = 8.0f;
    const float tw = (grid.width - gap * 2.0f) / 3.0f;
    auto cell = [&](int i, float h) { return Rectangle{grid.x + static_cast<float>(i % kCols) * (tw + gap), grid.y + static_cast<float>(i / kCols) * (h + gap), tw, h}; };

    // More rows than fit: a mark on the side, and buttons for the finger
    auto scroll_bar = [&](int rows, int visible, int first, int& at) {
        if (rows <= visible) return;
        const float track = grid.height * static_cast<float>(visible) / static_cast<float>(rows);
        DrawRectangleRec(Rectangle{grid.x + grid.width + 4.0f, grid.y, 4.0f, grid.height}, Color{255, 255, 255, 30});
        DrawRectangleRec(Rectangle{grid.x + grid.width + 4.0f, grid.y + (grid.height - track) * static_cast<float>(first) / static_cast<float>(rows - visible), 4.0f, track}, tile::kAmber);
        if (raw_in.using_gamepad) return;
        if (DrawInteractiveButton(Rectangle{grid.x + grid.width - 108.0f, 64.0f, 50.0f, 34.0f}, "▲", false)) at = std::max(0, at - kCols * (visible - 1));
        if (DrawInteractiveButton(Rectangle{grid.x + grid.width - 52.0f, 64.0f, 50.0f, 34.0f}, "▼", false)) at = std::min(count - 1, at + kCols * (visible - 1));
    };
    if (!engines) DrawRectangleRec(Rectangle{grid.x - 8.0f, 58.0f, grid.width + 18.0f, grid.y + grid.height + 6.0f - 58.0f}, Color{9, 11, 17, 226});
    DrawRibbon(path, grid.x, 64.0f, 32.0f);
    if (shop_level_ > 0 && raw_in.using_gamepad) look::Text("[L] [R]", grid.x + grid.width - look::TextWidth("[L] [R]", 16), 72.0f, 16, kSoft);
    if (shop_level_ == 0) {
        const float h = (grid.height - gap) * 0.5f;
        int open = in.confirm ? shop_category_ : -1;
        for (int i = 0; i < 6; ++i) {
            const Rectangle r = cell(i, h);
            if (over(r) && tapped) shop_category_ = open = i;
            const bool sel = shop_category_ == i;
            DrawShopTile(r, sel, false);
            DrawTileIcon(kCategoryIcons[i], Vector2{r.x + r.width * 0.5f, r.y + h * 0.42f}, 124.0f);
            DrawTextCentered(kCategories[static_cast<size_t>(i)].name, r.x + r.width * 0.5f, r.y + h - 30.0f, 17, r.width - 14.0f, sel ? RAYWHITE : Color{206, 216, 236, 255});
            DrawShopFrame(r, sel);
        }
        const ShopPlace& c = kCategories[static_cast<size_t>(shop_category_)];
        DrawDetails(db, details, c.name, c.hint, "", kSoft, *car, draft_car_);
        DrawCurves(db, curves, *car, draft_car_);
        if (open == kAero) {
            audio.TriggerUiClick();
            vis_tab_idx_ = vis_row_idx_ = 0;
            parent_ = AppScreen::MECH_UPGRADES;
            screen_ = AppScreen::VISUAL_SHOP;
            g_pointer_blocked = false;
            return;
        }
        if (open >= 0) {
            audio.TriggerUiClick();
            shop_level_ = 1;
            shop_cursor_ = 0;
        }
    } else if (shop_level_ == 1) {
        constexpr int kPlaceRows = 4;
        const int rows = (count + kCols - 1) / kCols;
        const int seen = std::clamp(rows, 2, kPlaceRows);
        const float h = std::min(170.0f, (grid.height - gap * static_cast<float>(seen - 1)) / static_cast<float>(seen));
        const int first = std::clamp(shop_cursor_ / kCols - kPlaceRows / 2, 0, std::max(0, rows - kPlaceRows));
        int open = in.confirm ? shop_cursor_ : -1;
        for (int i = first * kCols; i < std::min(count, (first + kPlaceRows) * kCols); ++i) {
            const int slot = places[static_cast<size_t>(i)];
            const Rectangle r = cell(i - first * kCols, h);
            if (over(r) && tapped) shop_cursor_ = open = i;
            const bool sel = shop_cursor_ == i;
            // What is fitted now, and how far it is from the best one
            std::string fitted;
            int stage = 0, stages = 0;
            if (slot != kRims) {
                const std::vector<ShopEntry> list = EntriesOf(db, *car, draft_car_, slot, 0, 0, 0);
                for (size_t k = 0; k < list.size(); ++k) {
                    if (!list[k].in_draft || !fitted.empty()) continue;
                    fitted = list[k].id;
                    stage = static_cast<int>(k);
                }
                stages = slot == kEngine || slot == kDrive || slot == kAspiration || slot == kGearbox || slot == kNitro ? 0 : static_cast<int>(list.size()) - 1;
            }
            DrawShopTile(r, sel, false);
            const Rectangle art{r.x + 10.0f, r.y + 3.0f, r.width - 20.0f, h - 28.0f};
            DrawIconArt(slot == kRims ? std::string("ui_rims") : PictureOf(db, draft_car_, slot, fitted), art);
            const float step = std::min(11.0f, (h - 38.0f) / static_cast<float>(std::max(1, stages)));
            for (int k = 0; k < stages; ++k) DrawRectangleRec(Rectangle{r.x + r.width - 10.0f, r.y + h - 26.0f - static_cast<float>(k + 1) * step, 5.0f, step - (step > 8.0f ? 3.0f : 2.0f)}, k < stage ? tile::kAmber : Color{255, 255, 255, 40});
            DrawTextCentered(NameOf(db, draft_car_, slot).name, r.x + r.width * 0.5f, r.y + h - 25.0f, 16, r.width - 14.0f, sel ? RAYWHITE : Color{206, 216, 236, 255});
            DrawShopFrame(r, sel);
        }
        scroll_bar(rows, kPlaceRows, first, shop_cursor_);
        const ShopPlace p = NameOf(db, draft_car_, places[static_cast<size_t>(shop_cursor_)]);
        DrawDetails(db, details, p.name, p.hint, "", kSoft, *car, draft_car_);
        DrawCurves(db, curves, *car, draft_car_);
        if (open >= 0) {
            audio.TriggerUiClick();
            if (places[static_cast<size_t>(open)] == kRims) {
                vis_tab_idx_ = 3;
                vis_row_idx_ = 0;
                parent_ = AppScreen::MECH_UPGRADES;
                screen_ = AppScreen::VISUAL_SHOP;
                g_pointer_blocked = false;
                return;
            }
            shop_level_ = 2;
            mech_tab_idx_ = places[static_cast<size_t>(open)];
            mech_item_idx_ = -1;
        }
    } else {
        int fit = in.confirm ? mech_item_idx_ : -1;
        const ComputedCarStats draft_stats = db.ComputeCarStats(draft_car_);
        if (engines) {
            DrawPanel(grid);
            const float top = DrawEngineFilters(db, cdef != nullptr ? cdef->stock_engine_id : std::string(), in, audio, grid);
            const float row_h = 53.0f;
            const int visible = static_cast<int>((grid.y + grid.height - 50.0f - top) / row_h);
            const int start = std::clamp(mech_item_idx_ - visible / 2, 0, std::max(0, count - visible));
            for (int i = start; i < std::min(count, start + visible); ++i) {
                const ShopEntry& e = entries[static_cast<size_t>(i)];
                const EngineDef* eng = db.FindEngine(e.id);
                const Rectangle r{grid.x + 10.0f, top + static_cast<float>(i - start) * row_h, grid.width - 20.0f, row_h - 6.0f};
                if (over(r) && tapped) mech_item_idx_ = fit = i;
                const bool sel = mech_item_idx_ == i;
                DrawShopTile(r, sel, e.in_draft);
                const std::string tag = e.in_draft ? "MONTADO" : (e.owned ? "JÁ TEU" : FormatMoney(e.price));
                const float tag_w = static_cast<float>(MeasureText(tag.c_str(), 17));
                constexpr float tick = 50.0f;
                DrawIconArt(PictureOf(db, draft_car_, kEngine, e.id), Rectangle{r.x + 6.0f, r.y + 1.0f, 46.0f, r.height - 2.0f});
                if (e.owned && e.price > 0) DrawOwnedTick(Vector2{r.x + 13.0f, r.y + 13.0f});
                DrawTextFit(e.label, r.x + 14.0f + tick, r.y + 5.0f, 18, r.width - 42.0f - tag_w - tick, RAYWHITE);
                DrawText(tag.c_str(), static_cast<int>(r.x + r.width - 14.0f - tag_w), static_cast<int>(r.y + 6.0f), 17, e.in_draft || e.owned ? tile::kAmber : (save.money >= e.price ? kUp : kDown));
                if (eng != nullptr) DrawTextFit(EngineSummary(*eng), r.x + 14.0f + tick, r.y + 27.0f, 14, r.width - 28.0f - tick, Color{198, 210, 234, 255});
                DrawShopFrame(r, sel);
            }
            if (count > visible) {
                const float y = grid.y + grid.height - 44.0f;
                if (DrawInteractiveButton(Rectangle{grid.x + 10.0f, y, 249.0f, 36.0f}, "▲ Mais acima", false)) mech_item_idx_ = std::max(0, mech_item_idx_ - visible);
                if (DrawInteractiveButton(Rectangle{grid.x + 269.0f, y, 249.0f, 36.0f}, "▼ Mais abaixo", false)) mech_item_idx_ = std::min(count - 1, mech_item_idx_ + visible);
            }
        } else {
            constexpr int kRows = 3;
            const float h = (grid.height - gap * 2.0f) / 3.0f;
            const int rows = (count + kCols - 1) / kCols;
            const int first = std::clamp(mech_item_idx_ / kCols - 1, 0, std::max(0, rows - kRows));
            for (int i = first * kCols; i < std::min(count, (first + kRows) * kCols); ++i) {
                const ShopEntry& e = entries[static_cast<size_t>(i)];
                const Rectangle r = cell(i - first * kCols, h);
                if (over(r) && tapped) mech_item_idx_ = fit = i;
                const bool sel = mech_item_idx_ == i;
                const int tier = StageOfPart(db, e.id);
                DrawShopTile(r, sel, e.in_draft, tier);
                DrawIconArt(PictureOf(db, draft_car_, mech_tab_idx_, e.id), Rectangle{r.x + 8.0f, r.y + 5.0f, r.width - 16.0f, h - 28.0f});
                if (e.owned && e.price > 0) DrawOwnedTick(Vector2{r.x + 15.0f, r.y + 17.0f});
                DrawTextCentered(e.label, r.x + r.width * 0.5f, r.y + h - 20.0f, 14, r.width - 10.0f, sel ? RAYWHITE : Color{206, 216, 236, 255});
                const Gain gain = GainOf(db, mech_tab_idx_, e.id, draft_car_, draft_stats, e.car, db.ComputeCarStats(e.car));
                if (!e.only_class.empty()) {
                    DrawRectangleRec(r, Color{8, 10, 16, 120});
                    DrawChip("SÓ CLASSE " + e.only_class, r.x + r.width - 5.0f, r.y + 6.0f, look::Mix(ClassColor(ClassFromName(e.only_class)).ToRaylib(), BLACK, 0.25f), RAYWHITE);
                } else if (e.in_draft) DrawChip("MONTADA", r.x + r.width - 5.0f, r.y + 6.0f, tile::kAmber, tile::kInk);
                else if (!gain.text.empty()) DrawChip(gain.text, r.x + r.width - 5.0f, r.y + 6.0f, gain.good ? Color{36, 156, 88, 255} : Color{186, 52, 48, 255}, RAYWHITE);
                DrawShopFrame(r, sel, tier);
            }
            scroll_bar(rows, kRows, first, mech_item_idx_);
        }
        const ShopEntry& sel = entries[static_cast<size_t>(mech_item_idx_)];
        const std::string price = sel.in_draft ? "MONTADA" : (sel.owned ? "JÁ É TUA" : FormatMoney(sel.price));
        std::string about = GetComponentBriefDescription(mech_tab_idx_, db, sel.id);
        if (mech_tab_idx_ == kStroke) {
            const EngineDef* e = db.FindEngine(draft_car_.engine_id);
            const MechPartDef* block = db.FindMechPart(sel.id);
            if (e != nullptr && block != nullptr && block->stage > 0) about = TextFormat("%.1f L passam a %.1f L. ", e->displacement_l, e->displacement_l * GameDatabase::PartTorque(*e, *block)) + about;
        }
        DrawDetails(db, details, sel.label, about, price, sel.in_draft || sel.owned ? tile::kAmber : (save.money >= sel.price ? kUp : kDown), *car,
                    sel.in_draft ? draft_car_ : sel.car);
        DrawCurves(db, curves, *car, sel.in_draft ? draft_car_ : sel.car);

        if (fit >= 0 && !entries[static_cast<size_t>(fit)].in_draft) {
            audio.TriggerUiClick();
            const std::string& only = entries[static_cast<size_t>(fit)].only_class;
            // A new engine takes the place of the old one with all its parts, so that is asked first
            if (!only.empty()) ShowToast("Esta peça é só para carros de classe " + only + ". Melhora o carro até lá chegares.", Color{255, 190, 90, 255});
            else if (engines) swap_engine_id_ = entries[static_cast<size_t>(fit)].id;
            else draft_car_ = entries[static_cast<size_t>(fit)].car;
        }
    }

    if (asking_swap) {
        g_pointer_blocked = false;
        DrawEngineSwapWarning(db, *car, raw_in, audio, sw, sh);
        return;
    }
    bool leave = false;
    std::string toast;
    Color toast_color{80, 235, 130, 255};
    RenderDraftCheckoutUi(db, save, save_mgr, *car, draft_car_, show_cart_modal_, sim_on_, leave, audio, toast, toast_color, raw_in, sw, sh);
    g_pointer_blocked = false;
    if (!toast.empty()) ShowToast(toast, toast_color);
    if (leave) screen_ = shop_back_;
}

void DrawRatingsLine(const GameDatabase& db, const OwnedCar& car, float x, float y, float width, bool dim) {
    const std::array<Rating, 6> all = RatingsOf(db, car, db.ComputeCarStats(car));
    const float step = width / static_cast<float>(all.size());
    for (size_t i = 0; i < all.size(); ++i) {
        const float at = x + step * static_cast<float>(i);
        DrawText(all[i].name, static_cast<int>(at), static_cast<int>(y), 14, dim ? Color{100, 110, 130, 255} : kSoft);
        DrawText(TextFormat("%.1f", all[i].value), static_cast<int>(at) + MeasureText(all[i].name, 14) + 7, static_cast<int>(y) - 1, 16, dim ? Color{130, 140, 160, 255} : RAYWHITE);
    }
}

// ---- The build made by the game ------------------------------------------------------------------------------------

void AutoBuild::Start(const OwnedCar& car, int index, int limit, long long budget) {
    saved = car;
    draft = car;
    limit_index = limit;
    lowering = limit < index;
    money = lowering ? 0 : budget;   // going down is free: only what is already in the garage
    steps = 0;
    working = true;
    done = false;
    short_of_money = false;
}

void AutoBuild::StepDown(const GameDatabase& db) {
    const int now = PerformanceIndex(db, draft);
    if (now <= limit_index) {
        lowering = false;
        return;
    }
    // The car just under the limit if one change is enough; otherwise the change that takes the most away. Tyres and brakes
    // are the last to go: a car that grips is nicer to drive
    OwnedCar best;
    int best_index = -1;
    auto consider = [&](const OwnedCar& c) {
        const int index = PerformanceIndex(db, c);
        if (index >= now || CartTotal(db, saved, c) > 0) return;
        const bool fits = index <= limit_index;
        const bool best_fits = best_index >= 0 && best_index <= limit_index;
        if (best_index >= 0 && (fits != best_fits ? best_fits : (fits ? index <= best_index : index >= best_index))) return;
        best = c;
        best_index = index;
    };
    auto look_at = [&](std::initializer_list<int> slots) {
        for (int slot : slots) {
            if (!Offered(db, draft, slot)) continue;
            for (const ShopEntry& e : EntriesOf(db, saved, draft, slot, 0, 0, 0)) {
                if (!e.in_draft && e.only_class.empty() && (e.owned || e.price == 0)) consider(e.car);
            }
        }
    };
    look_at({kIntake, kExhaust, kCams, kInternals, kEcu, kHead, kStroke, kIgnition, kPulleys, kWastegate, kWaterMeth, kBooster, kAspiration, kNitro, kGearbox, kShifter, kGearset, kDriveshaft, kUndertray, kWeight});
    if (best_index < 0) look_at({kClutch, kDifferential, kTractionBars, kTires});
    if (best_index < 0) {
        // Nothing left to take off but the engine itself
        const CarDef* def = db.FindCar(draft.car_id);
        const EngineDef* stock = def != nullptr ? db.FindEngine(def->stock_engine_id) : nullptr;
        if (stock != nullptr && stock->id != draft.engine_id) consider(WithEngine(db, saved, draft, *stock));
    }
    if (best_index < 0 || ++steps >= 40) {
        working = false;
        done = true;
        return;
    }
    draft = best;
}

void AutoBuild::Step(const GameDatabase& db) {
    if (!working) return;
    if (lowering) {
        StepDown(db);
        return;
    }
    const int now = PerformanceIndex(db, draft);
    const int spent = CartTotal(db, saved, draft);
    OwnedCar best;
    float best_worth = 0.0f;
    short_of_money = false;
    auto consider = [&](const OwnedCar& c) {
        const int index = PerformanceIndex(db, c);
        if (index > limit_index || index - now < 2) return;
        const int cost = CartTotal(db, saved, c);
        if (cost > money) {
            short_of_money = true;
            return;
        }
        // Points for each dollar, with a little weight for the parts that take the car further at once
        const float worth = static_cast<float>(index - now) / std::sqrt(static_cast<float>(std::max(0, cost - spent)) + 260.0f);
        if (worth > best_worth) {
            best_worth = worth;
            best = c;
        }
    };
    for (int slot : {kIntake, kExhaust, kCams, kInternals, kEcu, kHead, kStroke, kIgnition, kPulleys, kWeight, kClutch, kTires, kIntercooler, kWaterMeth, kWastegate, kOilCooler, kFuelCooler, kDifferential,
                     kTractionBars, kDriveshaft, kShifter, kGearset, kUndertray, kGearbox, kBooster, kAspiration}) {
        if (!Offered(db, draft, slot)) continue;
        if (slot == kAspiration && Boosted(db, draft)) continue;
        for (const ShopEntry& e : EntriesOf(db, saved, draft, slot, 0, 0, 0)) {
            if (!e.in_draft && e.only_class.empty()) consider(e.car);
        }
    }
    if (best_worth > 0.0f && ++steps < 40) {
        draft = best;
        return;
    }
    // Enough octane for the boost that came with the parts
    const std::string fuel = SafeFuel(db, draft, 26.0f);
    if (!fuel.empty() && fuel != draft.tuning.fuel_id) {
        OwnedCar safe = draft;
        safe.tuning.fuel_id = fuel;
        if (PerformanceIndex(db, safe) <= limit_index) draft = safe;
    }
    working = false;
    done = true;
}

void UiScreens::DrawAutoBuild(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    const OwnedCar* car = nullptr;
    for (const OwnedCar& c : save.garage) {
        if (c.uid == save.active_car_uid) car = &c;
    }
    if (car == nullptr) {
        show_auto_build_ = false;
        return;
    }
    const int index = IndexOf(db, *car);
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 190});
    const Rectangle md{sw * 0.5f - 380.0f, 128.0f, 760.0f, 448.0f};
    look::Box(md, Color{17, 21, 31, 253}, tile::kAmber, 2.0f);
    DrawRibbon("MELHORIA AUTOMÁTICA", md.x + 22.0f, md.y + 20.0f, 36.0f);
    DrawClassBadge(index, md.x + md.width - 106.0f, md.y + 22.0f, 32.0f);

    if (auto_build_.working) {
        auto_build_.Step(db);
        const int now = IndexOf(db, auto_build_.draft);
        DrawTextCentered("A escolher as peças que mais rendem...", md.x + 380.0f, md.y + 150.0f, 22, 700.0f, RAYWHITE);
        const Rectangle bar{md.x + 80.0f, md.y + 210.0f, 600.0f, 14.0f};
        const float way = static_cast<float>(auto_build_.limit_index - index);
        const float k = std::clamp(static_cast<float>(now - index) / (std::abs(way) < 1.0f ? 1.0f : way), 0.03f, 1.0f);
        DrawMeter(bar, k, tile::kAmber);
        DrawClassBadge(now, md.x + 380.0f - 51.0f, md.y + 250.0f, 40.0f);
        return;
    }
    if (auto_build_.done) {
        show_auto_build_ = false;
        const int now = IndexOf(db, auto_build_.draft);
        const int cost = CartTotal(db, *car, auto_build_.draft);
        if (now > auto_build_.limit_index) {
            ShowToast(TextFormat("Nem com as peças de origem este carro desce à classe %s.", ClassName(ClassOf(auto_build_.limit_index))), Color{255, 190, 90, 255});
            auto_build_ = AutoBuild{};
            return;
        }
        if (now >= index && now - index < 2) {
            ShowToast(auto_build_.short_of_money ? "O dinheiro não chega para nenhuma peça que ajude." : "Este carro já está no máximo que dá nessa classe.", Color{255, 190, 90, 255});
            auto_build_ = AutoBuild{};
            return;
        }
        OpenShop(*car, -1, -1, AppScreen::UPGRADES_HUB);
        draft_car_ = auto_build_.draft;
        show_cart_modal_ = cost > 0;
        const std::string change = TextFormat("De %s %d para %s %d", ClassName(ClassOf(index)), index, ClassName(ClassOf(now)), now);
        ShowToast(cost > 0 ? change + " por " + FormatMoney(cost) + (auto_build_.short_of_money ? ", o que o teu dinheiro dá" : "") : change + ", sem gastar nada. Se gostares, guarda.");
        auto_build_ = AutoBuild{};
        return;
    }

    DrawTextWrapped("Escolhe até que classe queres levar o carro. Para subir, o jogo procura as peças que mais rendem pelo teu dinheiro. Para descer, tira peças até caber na classe, sem gastar nada: as que já compraste continuam a ser tuas.",
                    Rectangle{md.x + 28.0f, md.y + 74.0f, md.width - 56.0f, 90.0f}, 18, Color{204, 214, 234, 255});
    g_pad_menu.Begin(in, 11, static_cast<int>(ClassOf(index)));
    int picked = -1;
    const float w = (md.width - 56.0f + 8.0f) / static_cast<float>(kCarClasses);
    for (int c = 0; c < kCarClasses; ++c) {
        const CarClass k = static_cast<CarClass>(c);
        const RGBAColor col = ClassColor(k);
        const bool down = ClassLimit(k) < index;
        const Rectangle r{md.x + 28.0f + w * static_cast<float>(c), md.y + 178.0f, w - 8.0f, 122.0f};
        const float light = down ? 0.5f : 0.8f;
        const Color back{static_cast<unsigned char>(col.r * light), static_cast<unsigned char>(col.g * light), static_cast<unsigned char>(col.b * light), 255};
        if (DrawInteractiveButton(r, "", false, back)) picked = c;
        DrawRectangleRec(Rectangle{r.x + 8.0f, r.y + 8.0f, r.width - 16.0f, 64.0f}, back);
        DrawTextCentered(ClassName(k), r.x + r.width * 0.5f, r.y + 20.0f, 42, r.width - 20.0f, RAYWHITE);
        DrawTextCentered(TextFormat("até %d", ClassLimit(k)), r.x + r.width * 0.5f, r.y + 78.0f, 16, r.width - 12.0f, Color{220, 228, 242, 255});
        DrawTextCentered(down ? "descer" : (ClassOf(index) == k ? "a tua" : "subir"), r.x + r.width * 0.5f, r.y + 98.0f, 14, r.width - 12.0f, down ? Color{255, 190, 120, 255} : Color{140, 240, 170, 255});
    }
    DrawTextFit("Tens " + FormatMoney(save.money), md.x + 28.0f, md.y + 320.0f, 20, 400.0f, kUp);
    const bool back = DrawInteractiveButton(Rectangle{md.x + 28.0f, md.y + 366.0f, md.width - 56.0f, 54.0f}, in.using_gamepad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});
    g_pad_menu.End();
    if (picked >= 0) {
        audio.TriggerUiClick();
        auto_build_.Start(*car, index, ClassLimit(static_cast<CarClass>(picked)), save.money);
    } else if (back || in.cancel) {
        audio.TriggerUiClick();
        show_auto_build_ = false;
    }
}

}  // namespace drag
