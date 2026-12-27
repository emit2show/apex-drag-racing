#pragma once

#include "../core/game_db.h"
#include "../core/types.h"
#include "../render/car_renderer.h"
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace drag {

// Places of the car where a part goes. Several of them share a picture and a description
enum ShopSlot : int {
    kIntake = 0, kExhaust, kCams, kInternals, kEcu, kWeight, kBrakes, kClutch, kTires, kAspiration, kNitro, kEngine, kGearbox, kDrive,
    kIntercooler, kOilCooler, kFuelCooler, kDifferential, kSuspension, kWheelieBar, kBooster
};

inline int ArtOf(int slot) {
    if (slot >= kIntercooler && slot <= kFuelCooler) return 14;
    if (slot >= kDifferential && slot <= kWheelieBar) return 15;
    return slot == kBooster ? static_cast<int>(kAspiration) : slot;
}

inline std::string GetComponentBriefDescription(int slot, const GameDatabase& db, const std::string& item_id) {
    switch (ArtOf(slot)) {
        case 0: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 3) return "Admissão direta em carbono de alto caudal: injeta ar mais frio e denso nos cilindros para ganhar CV em altas RPM.";
            if (mp && mp->stage >= 1) return "Filtro desportivo de baixa restrição: melhora a respiração do motor e a resposta imediata do acelerador.";
            return "Caixa de filtro de ar de origem: silenciosa e restritiva, limita o caudal de ar em altas rotações.";
        }
        case 1: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 3) return "Linha completa em titânio de competição: elimina contrapressão dos gases, reduz peso e torna o som mais grave.";
            if (mp && mp->stage >= 1) return "Escape desportivo em inox com coletores dimensionados: liberta binário, cavalos e rateres nas trocas de caixa.";
            return "Sistema de escape original com catalisador e panela pesada de fábrica.";
        }
        case 2: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 2) return "Árvores de cames agressivas de alta abertura: mantêm as válvulas abertas mais tempo e sobem o limite de RPM (Redline).";
            if (mp && mp->stage == 1) return "Cames desportivas de estrada: alargam a faixa de potência útil e aumentam a rotação máxima do motor.";
            return "Árvores de cames de origem afinadas para suavidade a baixas rotações.";
        }
        case 3: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 2) return "Pistões e bielas forjadas H-Beam: suportam pressões extremas de Turbo/Nitro, mais RPM e temperaturas elevadas sem partir.";
            if (mp && mp->stage == 1) return "Internos reforçados com parafusos ARP: aumentam a margem térmica e fiabilidade sob carga contínua.";
            return "Pistões e bielas fundidas de origem: adequados para potência standard, vulneráveis a excesso de pressão ou calor.";
        }
        case 4: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 2) return "Centralina Standalone programável: otimiza avanço de ignição, mistura, Launch Control e desbloqueia mais RPM.";
            if (mp && mp->stage == 1) return "Reprogramação Stage 1 da ECU: afina mapas de combustível e ignição para ganhos imediatos de binário e potência.";
            return "Mapa eletrónico de fábrica conservador com limitador de rotações original.";
        }
        case 5: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 3) return "Chassis aliviado de Drag com painéis em carbono e acrílico: corta dezenas de quilos para arranques muito mais rápidos.";
            if (mp && mp->stage >= 1) return "Remoção de isolamentos e bancos desportivos leves: reduz a massa total a acelerar em cada mudança.";
            return "Interior completo de fábrica com bancos, forros e isolamento acústico original.";
        }
        case 6: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 2) return "Discos perfurados/cerâmicos e pinças multipistão: seguram o carro firme no Burnout, reduzem peso e travam a mais de 300 km/h.";
            if (mp && mp->stage == 1) return "Pastilhas desportivas e discos ventilados: melhoram o controlo no aquecimento dos pneus (Burnout) e na travagem final.";
            return "Discos e pinças de travão originais de estrada.";
        }
        case 7: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 2) return "Embraiagem multidisco cerâmica/carbono: corta drasticamente o tempo de passagem de caixa sem patinar com alto binário.";
            if (mp && mp->stage == 1) return "Prensa reforçada e volante de motor leve: engates de mudanças mais rápidos e subida de RPM mais viva.";
            return "Embraiagem orgânica de origem: confortável, mas mais lenta nas trocas de caixa a fundo.";
        }
        case 8: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp && mp->stage >= 3) return "Pneus Drag Slick de parede macia: deformam no arranque para colar ao asfalto (após Burnout) e eliminar o wheelspin.";
            if (mp && mp->stage >= 1) return "Composto Semi-Slick / Drag Radial: aumenta fortemente a tração nas primeiras mudanças após aquecer os pneus.";
            return "Pneus radiais de estrada: pouca aderência com motores potentes, patinam facilmente no arranque.";
        }
        case 9: {
            const ForcedInductionDef* fi = db.FindForcedInduction(item_id);
            if (fi) {
                if (fi->type == "TWIN_TURBO") return "Sistema Twin-Turbo: dois turbos comprimem enorme volume de ar com resposta rápida, multiplicando CV e binário.";
                if (fi->type == "SINGLE_TURBO") return "Big Single Turbo: turbina de grande dimensão capaz de pressões elevadas (BAR) para potência explosiva em altas RPM.";
                if (fi->type == "SUPERCHARGER") return "Compressor Volumétrico acionado por correia: entrega pressão e binário instantâneos logo desde o ralentim, sem lag.";
            }
            return "Aspiração / sobrealimentação original de fábrica do motor instalado.";
        }
        case 10: {
            if (item_id.rfind("bottles_", 0) == 0) return "Cada garrafa é um jato: um toque no nitro abre uma e ela esvazia até ao fim. As outras esperam pelo toque seguinte.";
            const NitrousDef* nos = db.FindNitrous(item_id);
            if (nos && nos->power_kw_bonus > 0.0f) {
                return TextFormat("Sistema de Óxido Nitroso (N2O): injeta oxigénio líquido a pedido p/ +%.0f CV instantâneos durante %.1fs (aquece o motor).",
                                  nos->power_kw_bonus * 1.3596f, nos->capacity_sec);
            }
            return "Sem sistema de Nitro instalado. Adiciona uma garrafa N2O para ganhares um jato extra manual em corrida.";
        }
        case 12: {
            const GearboxDef* box = db.FindGearbox(item_id);
            return box != nullptr ? box->description : std::string();
        }
        case 14: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp == nullptr) return std::string();
            if (mp->category == "intercooler") {
                return mp->stage == 0 ? "O de fábrica. Com mais pressão no turbo, o ar entra quente no motor." : "Arrefece o ar que sai do turbo: o motor aquece menos e ganha binário. Só faz efeito em motores sobrealimentados.";
            }
            if (mp->category == "oil_cooler") {
                return mp->stage == 0 ? "O de fábrica, pensado para estrada." : "Mais área para o ar levar o calor do óleo. Quanto mais depressa o carro anda, mais arrefece.";
            }
            return mp->stage == 0 ? "Combustível à temperatura do depósito." : "Combustível mais frio baixa a temperatura da combustão e afasta o limite do motor.";
        }
        case 15: {
            const MechPartDef* mp = db.FindMechPart(item_id);
            if (mp == nullptr) return std::string();
            if (mp->category == "differential") {
                switch (mp->stage) {
                    case 0: return "Manda a força para a roda que agarra menos: com potência, uma patina sozinha.";
                    case 1: return "Prende em parte as duas rodas motrizes. O aperto regula-se na Afinação.";
                    case 2: return "Prende quase a cem por cento e aguenta mais binário. Regula-se na Afinação.";
                    default: return "As duas rodas giram sempre juntas: o máximo de tração a direito. Castiga mais a caixa e estraga um tração à frente.";
                }
            }
            if (mp->category == "suspension") {
                return mp->stage == 0 ? "Amortecedores de estrada, sem regulação." : "Regulas os amortecedores da frente e de trás na Afinação, para mandares o peso para onde faz falta no arranque.";
            }
            return mp->stage == 0 ? "Sem barra: com muita tração, a frente pode levantar demais e perdes tempo." : "Rodinhas atrás que seguram a frente quando ela levanta. A altura regula-se na Afinação.";
        }
        case 13: {
            const DrivetrainDef* d = db.FindDrivetrain(item_id);
            return d != nullptr ? d->description : std::string();
        }
        default: {
            const EngineDef* eng = db.FindEngine(item_id);
            if (eng) {
                return TextFormat("Swap completo p/ %s (%.1fL %s): muda curva de binário, peso na frente, som real e Redline p/ %.0f RPM.",
                                  eng->code.c_str(), eng->displacement_l, eng->layout.c_str(), eng->redline_rpm);
            }
            return "Substitui o bloco completo do motor por outro propulsor icónico.";
        }
    }
}

inline void DrawCarPartLocationOverlay(Rectangle car_zone,
                                       const CarDef* cdef,
                                       const std::string& drive,
                                       const CarRenderPose& pose,
                                       const CarRenderAnchors& anchors,
                                       int slot,
                                       float anim_t) {
    const int tab_idx = ArtOf(slot);
    float len_px = (cdef ? cdef->visual.length_m : 4.4f) * pose.px_per_meter;
    float wheel_r = (cdef ? cdef->visual.wheel_radius_m : 0.32f) * pose.px_per_meter;
    float rx_f = cdef ? cdef->visual.rear_axle_x : 0.20f;
    float fx_f = cdef ? cdef->visual.front_axle_x : 0.80f;
    Vector2 rw{pose.rear_bumper_screen_x + rx_f * len_px, pose.ground_screen_y - wheel_r};
    Vector2 fw{pose.rear_bumper_screen_x + fx_f * len_px, pose.ground_screen_y - wheel_r};
    float wb = std::max(80.0f, fw.x - rw.x);
    float body_y = rw.y - wb * 0.22f;

    bool rear_or_mid_engine = false;
    if (cdef) {
        const std::string& id = cdef->id;
        if (cdef->category == "Supercar" || id.find("911") != std::string::npos || id.find("nsx") != std::string::npos ||
            id.find("mr2") != std::string::npos || id.find("r5_turbo") != std::string::npos ||
            id.find("beetle") != std::string::npos || id.find("c8") != std::string::npos) {
            rear_or_mid_engine = true;
        }
    }
    Vector2 eng_pos = rear_or_mid_engine
        ? Vector2{rw.x + wb * 0.22f, body_y}
        : anchors.engine_bay_pos;

    std::vector<Vector2> targets;
    const char* zone_label = "LOCAL: COFRE DO MOTOR";

    switch (tab_idx) {
        case 0: // Admissao
            targets.push_back(rear_or_mid_engine ? Vector2{rw.x + wb * 0.34f, body_y - 6.0f} : Vector2{fw.x + wb * 0.16f, body_y + 4.0f});
            zone_label = "LOCAL: ADMISSÃO DE AR FRONTAL";
            break;
        case 1: // Escape
            targets.push_back(anchors.exhaust_screen_pos);
            targets.push_back(Vector2{(rw.x + fw.x) * 0.5f, rw.y + 4.0f});
            zone_label = "LOCAL: LINHA INFERIOR & PONTEIRA TRASEIRA";
            break;
        case 2: // Cames
            targets.push_back(Vector2{eng_pos.x, eng_pos.y - 12.0f});
            zone_label = "LOCAL: CABEÇA DO MOTOR (VÁLVULAS)";
            break;
        case 3: // Pistoes
            targets.push_back(Vector2{eng_pos.x, eng_pos.y + 4.0f});
            zone_label = "LOCAL: INTERIOR DO BLOCO DO MOTOR";
            break;
        case 4: // ECU
            targets.push_back(Vector2{fw.x - wb * 0.36f, body_y - 8.0f});
            zone_label = "LOCAL: CENTRALINA (CORTA-FOGO / TABLIER)";
            break;
        case 5: // Peso
            targets.push_back(Vector2{(rw.x + fw.x) * 0.5f, body_y - 16.0f});
            zone_label = "LOCAL: CHASSIS & HABITÁCULO";
            break;
        case 6: // Travoes
            targets.push_back(rw);
            targets.push_back(fw);
            zone_label = "LOCAL: CUBOS & DISCOS DAS 4 RODAS";
            break;
        case 7: // Embraiagem
            targets.push_back(Vector2{eng_pos.x + (rear_or_mid_engine ? -wb * 0.12f : -wb * 0.18f), body_y + 10.0f});
            zone_label = "LOCAL: ENTRE MOTOR & CAIXA DE VELOCIDADES";
            break;
        case 15:  // Chassis
            targets.push_back(rw);
            targets.push_back(fw);
            zone_label = "LOCAL: EIXOS E SUSPENSÃO";
            break;
        case 14:  // Arrefecimento
            targets.push_back(Vector2{fw.x + wb * 0.24f, body_y + 8.0f});
            zone_label = "LOCAL: FRENTE DO CARRO, NO CAMINHO DO AR";
            break;
        case 13:  // Tração
        case 8: { // Pneus motrizes
            const std::string& dt = drive;
            if (dt == "FWD") {
                targets.push_back(fw);
                zone_label = "LOCAL: EIXO MOTRIZ DIANTEIRO (FWD)";
            } else if (dt == "AWD") {
                targets.push_back(rw);
                targets.push_back(fw);
                zone_label = "LOCAL: 4 RODAS MOTRIZES (AWD)";
            } else {
                targets.push_back(rw);
                zone_label = "LOCAL: EIXO MOTRIZ TRASEIRO (RWD)";
            }
            break;
        }
        case 9: // Turbo / SC
            targets.push_back(Vector2{eng_pos.x + 8.0f, eng_pos.y - 4.0f});
            zone_label = "LOCAL: COLETOR / COFRE DO MOTOR";
            break;
        case 10: // Nitro
            targets.push_back(Vector2{rw.x - wb * 0.10f, body_y - 6.0f});
            targets.push_back(eng_pos);
            zone_label = "LOCAL: GARRAFA NA MALA -> INJEÇÃO NO MOTOR";
            break;
        case 12: // Caixa
            targets.push_back(Vector2{eng_pos.x + (rear_or_mid_engine ? -wb * 0.16f : -wb * 0.24f), body_y + 14.0f});
            zone_label = "LOCAL: CAIXA DE VELOCIDADES";
            break;
        default: // Engine Swap
            targets.push_back(eng_pos);
            zone_label = rear_or_mid_engine ? "LOCAL: COFRE CENTRAL/TRASEIRO DO MOTOR" : "LOCAL: COFRE DIANTEIRO DO MOTOR";
            break;
    }

    DrawText(zone_label, static_cast<int>(car_zone.x + 12), static_cast<int>(car_zone.y + 8), 13, Color{105, 235, 255, 255});

    float pulse = 0.5f + 0.5f * std::sin(anim_t * 6.0f);
    Vector2 badge_anchor{car_zone.x + 28.0f, car_zone.y + 30.0f};

    if (targets.size() == 2 && (tab_idx == 1 || tab_idx == 10)) {
        DrawLineEx(targets[0], targets[1], 2.5f, Color{65, 225, 255, 160});
    }

    for (size_t i = 0; i < targets.size(); ++i) {
        Vector2 t = targets[i];
        t.x = std::clamp(t.x, car_zone.x + 18.0f, car_zone.x + car_zone.width - 18.0f);
        t.y = std::clamp(t.y, car_zone.y + 34.0f, car_zone.y + car_zone.height - 14.0f);
        float r_outer = 14.0f + pulse * 6.0f;
        DrawCircleV(t, r_outer, Color{255, 195, 35, 55});
        DrawRing(t, r_outer - 2.2f, r_outer, 0.0f, 360.0f, 24, Color{255, 210, 45, 235});
        DrawCircleV(t, 5.0f, Color{65, 240, 255, 255});
        if (i == 0) {
            DrawLineEx(Vector2{badge_anchor.x, badge_anchor.y}, Vector2{t.x, badge_anchor.y}, 1.8f, Color{105, 235, 255, 185});
            DrawLineEx(Vector2{t.x, badge_anchor.y}, t, 1.8f, Color{105, 235, 255, 185});
        }
    }
}


struct CartLineItem {
    std::string category;
    std::string label;
    std::string unlock_key;
    int price = 0;
    int slot_kind = 0;
};

inline std::vector<CartLineItem> CollectCartItems(const GameDatabase& db, const OwnedCar& orig, const OwnedCar& draft) {
    std::vector<CartLineItem> items;
    struct MechSlot { const char* cat; const std::string* o; const std::string* d; int kind; };
    const MechSlot mslots[15] = {
        {"Admissão",   &orig.intake_id,    &draft.intake_id,    0},
        {"Escape",     &orig.exhaust_id,   &draft.exhaust_id,   1},
        {"Cames",      &orig.camshaft_id,  &draft.camshaft_id,  2},
        {"Pistões",    &orig.internals_id, &draft.internals_id, 3},
        {"ECU",        &orig.ecu_id,       &draft.ecu_id,       4},
        {"Peso",       &orig.weight_id,    &draft.weight_id,    5},
        {"Travões",    &orig.brakes_id,    &draft.brakes_id,    6},
        {"Embraiagem", &orig.clutch_id,    &draft.clutch_id,    7},
        {"Pneus",      &orig.tires_id,     &draft.tires_id,     8},
        {"Intercooler", &orig.intercooler_id, &draft.intercooler_id, 15},
        {"Radiador óleo", &orig.oil_cooler_id, &draft.oil_cooler_id, 16},
        {"Rad. combustível", &orig.fuel_cooler_id, &draft.fuel_cooler_id, 17},
        {"Diferencial", &orig.diff_id, &draft.diff_id, 40},
        {"Suspensão", &orig.suspension_id, &draft.suspension_id, 41},
        {"Anti-cavalinho", &orig.wheelie_id, &draft.wheelie_id, 42},
    };
    // Slots 0 to 4, the coolers and the turbo belong to the engine: another engine needs its own
    const bool new_engine = draft.engine_id != orig.engine_id;
    for (const auto& ms : mslots) {
        const bool engine_part = ms.kind <= 4 || (ms.kind >= 15 && ms.kind <= 17);
        const std::string key = engine_part ? OwnedCar::EnginePartKey(draft.engine_id, *ms.d) : *ms.d;
        if ((*ms.d != *ms.o || (engine_part && new_engine)) && orig.unlocked_items.count(key) == 0) {
            const MechPartDef* mp = db.FindMechPart(*ms.d);
            if (mp && mp->price > 0) {
                items.push_back(CartLineItem{ms.cat, mp->name, key, mp->price, ms.kind});
            }
        }
    }
    if ((draft.fi_id != orig.fi_id || new_engine) && !orig.OwnsEnginePart(draft.engine_id, draft.fi_id)) {
        const ForcedInductionDef* fi = db.FindForcedInduction(draft.fi_id);
        if (fi && fi->price > 0) {
            items.push_back(CartLineItem{"Turbo / SC", fi->name, OwnedCar::EnginePartKey(draft.engine_id, fi->id), fi->price, 9});
        }
    }
    if (draft.nos_id != "nos_none" && draft.nos_bottles > orig.OwnedBottles()) {
        items.push_back(CartLineItem{"Nitro N2O", TextFormat("%d garrafas", draft.nos_bottles), "nos_bottles_" + std::to_string(draft.nos_bottles),
                                     db.BottlePrice(orig.OwnedBottles(), draft.nos_bottles), 18});
    }
    if (draft.nos_id != orig.nos_id && orig.unlocked_items.count(draft.nos_id) == 0) {
        const NitrousDef* nos = db.FindNitrous(draft.nos_id);
        if (nos && nos->price > 0) {
            items.push_back(CartLineItem{"Nitro N2O", nos->name, nos->id, nos->price, 10});
        }
    }
    if (draft.engine_id != orig.engine_id && orig.unlocked_items.count(draft.engine_id) == 0) {
        const CarDef* cdef = db.FindCar(orig.car_id);
        const EngineDef* eng = db.FindEngine(draft.engine_id);
        bool is_stock = (cdef && draft.engine_id == cdef->stock_engine_id);
        if (eng && !is_stock && eng->swap_price > 0) {
            items.push_back(CartLineItem{"Motor", eng->code + " - " + eng->name, eng->id, eng->swap_price, 11});
        }
    }

    if (draft.gearbox_id != orig.gearbox_id && orig.unlocked_items.count(draft.gearbox_id) == 0) {
        const GearboxDef* gb = db.FindGearbox(draft.gearbox_id);
        if (gb && gb->price > 0) items.push_back(CartLineItem{"Caixa", gb->name, gb->id, gb->price, 12});
    }

    if (const CarDef* cdef = db.FindCar(orig.car_id); cdef != nullptr && draft.Drive(*cdef) != orig.Drive(*cdef) && draft.Drive(*cdef) != cdef->drivetrain) {
        const DrivetrainDef* d = db.FindDrivetrain(draft.drive);
        const std::string key = "drive_" + draft.drive;
        if (d != nullptr && orig.unlocked_items.count(key) == 0) items.push_back(CartLineItem{"Tração", d->name, key, d->price, 13});
    }

    const BodyKitDef* kit = db.FindBodyKit(draft.bodykit_preset);
    if (kit != nullptr && draft.bodykit_preset != orig.bodykit_preset) {
        std::string key = "bodykit_" + std::to_string(kit->style);
        if (orig.unlocked_items.count(key) == 0) {
            items.push_back(CartLineItem{"Body Kit", kit->name, key, kit->price, 20});
        }
    }

    struct VisSlot { const char* cat; const char* jcat; int o; int d; int kind; };
    const VisSlot vslots[10] = {
        {"Para-choques Fr.", "front_bumper",   orig.front_bumper_style,   draft.front_bumper_style,   21},
        {"Para-choques Tr.", "rear_bumper",    orig.rear_bumper_style,    draft.rear_bumper_style,    22},
        {"Saias Laterais",   "side_skirt",     orig.side_skirt_style,     draft.side_skirt_style,     23},
        {"Capô",             "hood",           orig.hood_style,           draft.hood_style,           24},
        {"Aileron / Asa",    "spoiler",        orig.spoiler_style,        draft.spoiler_style,        25},
        {"Óticas",           "headlights",     orig.headlights_style,     draft.headlights_style,     26},
        {"Farolins",         "taillights",     orig.taillights_style,     draft.taillights_style,     27},
        {"Jantes",           "rims",           orig.rims_style,           draft.rims_style,           28},
        {"Ponteira Escape",  "exhaust_visual", orig.exhaust_visual_style, draft.exhaust_visual_style, 29},
        {"Interior",         "interior",       orig.interior_style,       draft.interior_style,       30},
    };
    for (const auto& vs : vslots) {
        if (vs.d != vs.o && vs.d != 0) {
            std::string key = std::string(vs.jcat) + "_" + std::to_string(vs.d);
            if (orig.unlocked_items.count(key) == 0) {
                const VisualPartDef* vp = db.FindVisualPart(vs.jcat, vs.d);
                if (vp && vp->price > 0) {
                    items.push_back(CartLineItem{vs.cat, vp->name, key, vp->price, vs.kind});
                }
            }
        }
    }
    return items;
}

// Filters of the engine list
inline constexpr const char* kEngineTypes[9] = {"Todos", "L4", "L5", "L6", "V6", "V8", "V10, V12, W", "Boxer", "Rotativo"};
inline constexpr const char* kEngineTraits[5] = {"Todos", "VTEC", "Turbo", "Compressor", "Atmosférico"};
inline constexpr const char* kEngineOrders[3] = {"preço", "potência", "peso"};

inline int EngineType(const EngineDef& e) {
    const std::string& l = e.layout;
    if (l == "I4") return 1;
    if (l == "I5") return 2;
    if (l == "I6") return 3;
    if (l == "V6") return 4;
    if (l == "V8" || l == "V8_FLAT") return 5;
    if (l == "BOXER4" || l == "FLAT6") return 7;
    if (l == "ROTARY") return 8;
    return 6;  // V10, V12 and the W engines
}

inline bool EngineHasTrait(const EngineDef& e, int trait) {
    switch (trait) {
        case 1: return e.vtec_rpm > 0.0f;
        case 2: return e.stock_aspiration.find("TURBO") != std::string::npos;
        case 3: return e.stock_aspiration == "SUPERCHARGER";
        case 4: return e.stock_aspiration == "NA";
        default: return true;
    }
}

inline std::vector<const EngineDef*> FindSwapEngines(const GameDatabase& db, const std::string& stock_id, int type, int trait) {
    std::vector<const EngineDef*> out;
    for (const EngineDef& e : db.Engines()) {
        if ((e.swappable || e.id == stock_id) && (type == 0 || EngineType(e) == type) && EngineHasTrait(e, trait)) out.push_back(&e);
    }
    return out;
}

inline std::string EngineSummary(const EngineDef& e) {
    const std::string& l = e.layout;
    std::string kind = l == "ROTARY" ? "Rotativo" : l == "BOXER4" ? "Boxer 4" : l == "FLAT6" ? "Boxer 6" : l == "V8_FLAT" ? "V8 plano" : l[0] == 'I' ? "L" + l.substr(1) : l;
    if (e.vtec_rpm > 0.0f) kind += " VTEC";
    if (EngineHasTrait(e, 2)) kind += " turbo";
    if (EngineHasTrait(e, 3)) kind += " compressor";
    return kind + TextFormat("  |  %.1f L  |  %.0f CV  |  %.0f Nm  |  %.0f kg  |  %.0f rpm", e.displacement_l, e.peak_hp, e.peak_torque_nm, e.weight_kg, e.redline_rpm);
}

// Puts another engine in the car with the parts that engine has, never the ones of the engine that leaves
inline OwnedCar WithEngine(const GameDatabase& db, const OwnedCar& owned, const OwnedCar& draft, const EngineDef& eng) {
    OwnedCar car = draft;
    car.engine_kits = owned.engine_kits;
    car.engine_kits[owned.engine_id] = owned.Kit();
    car.engine_id = eng.id;
    car.SetKit(owned.KitOf(eng.id));
    if (eng.id == owned.engine_id) {
        car.tuning = owned.tuning;
        if (car.gearbox_id != owned.gearbox_id) db.InstallGearbox(car, car.gearbox_id);
        return car;
    }
    const ComputedCarStats st = db.ComputeCarStats(car);
    const ForcedInductionDef* fi = db.FindForcedInduction(car.fi_id);
    car.tuning.boost_target_bar = (fi == nullptr || fi->type == "STOCK") ? eng.stock_boost_bar : std::min(st.max_boost_bar, fi->max_boost_bar * 0.85f);
    const CarDef* cdef = db.FindCar(car.car_id);
    const EngineDef* stock = cdef ? db.FindEngine(cdef->stock_engine_id) : nullptr;
    if (stock != nullptr) {
        car.tuning.final_drive = std::clamp(cdef->final_drive * st.redline_rpm / std::max(3500.0f, stock->redline_rpm), 2.20f, 5.40f);
    }
    if (car.gearbox_id != "gearbox_stock") db.InstallGearbox(car, car.gearbox_id);
    car.tuning.launch_control_rpm = std::clamp(car.tuning.launch_control_rpm, st.idle_rpm + 800.0f, st.redline_rpm - 200.0f);
    return car;
}

inline void RevertCartSlot(const GameDatabase& db, const OwnedCar& orig, OwnedCar& draft, int slot_kind) {
    const EngineKit kit = orig.KitOf(draft.engine_id);
    switch (slot_kind) {
        case 0: draft.intake_id = kit.intake_id; break;
        case 1: draft.exhaust_id = kit.exhaust_id; break;
        case 2: draft.camshaft_id = kit.camshaft_id; break;
        case 3: draft.internals_id = kit.internals_id; break;
        case 4: draft.ecu_id = kit.ecu_id; break;
        case 5: draft.weight_id = orig.weight_id; break;
        case 6: draft.brakes_id = orig.brakes_id; break;
        case 7: draft.clutch_id = orig.clutch_id; break;
        case 8: draft.tires_id = orig.tires_id; break;
        case 9: {
            draft.fi_id = kit.fi_id;
            const EngineDef* eng = db.FindEngine(draft.engine_id);
            draft.tuning.boost_target_bar = draft.engine_id == orig.engine_id ? orig.tuning.boost_target_bar : (eng ? eng->stock_boost_bar : 0.0f);
            break;
        }
        case 10: draft.nos_id = orig.nos_id; break;
        case 18: draft.nos_bottles = orig.OwnedBottles(); break;
        case 11:
            if (const EngineDef* eng = db.FindEngine(orig.engine_id)) draft = WithEngine(db, orig, draft, *eng);
            break;
        case 12:
            draft.gearbox_id = orig.gearbox_id;
            draft.tuning.gear_ratios = orig.tuning.gear_ratios;
            draft.tuning.final_drive = orig.tuning.final_drive;
            break;
        case 13: draft.drive = orig.drive; break;
        case 15: draft.intercooler_id = kit.intercooler_id; break;
        case 16: draft.oil_cooler_id = kit.oil_cooler_id; break;
        case 17: draft.fuel_cooler_id = kit.fuel_cooler_id; break;
        case 40: draft.diff_id = orig.diff_id; break;
        case 41: draft.suspension_id = orig.suspension_id; break;
        case 42: draft.wheelie_id = orig.wheelie_id; break;
        case 20: draft.bodykit_preset = orig.bodykit_preset; break;
        case 21: draft.front_bumper_style = orig.front_bumper_style; break;
        case 22: draft.rear_bumper_style = orig.rear_bumper_style; break;
        case 23: draft.side_skirt_style = orig.side_skirt_style; break;
        case 24: draft.hood_style = orig.hood_style; break;
        case 25: draft.spoiler_style = orig.spoiler_style; break;
        case 26: draft.headlights_style = orig.headlights_style; break;
        case 27: draft.taillights_style = orig.taillights_style; break;
        case 28: draft.rims_style = orig.rims_style; break;
        case 29: draft.exhaust_visual_style = orig.exhaust_visual_style; break;
        case 30: draft.interior_style = orig.interior_style; break;
        default: break;
    }
}

inline int ComputeCarResaleValue(const GameDatabase& db, const OwnedCar& oc, int& out_base_val, int& out_upgrades_val) {
    const CarDef* cdef = db.FindCar(oc.car_id);
    out_base_val = static_cast<int>(std::round((cdef ? cdef->price : 5000) * 0.70));

    int upg_sum = 0;
    const std::string mids[15] = {
        oc.intake_id, oc.exhaust_id, oc.camshaft_id, oc.internals_id,
        oc.ecu_id, oc.weight_id, oc.brakes_id, oc.clutch_id, oc.tires_id,
        oc.intercooler_id, oc.oil_cooler_id, oc.fuel_cooler_id, oc.diff_id, oc.suspension_id, oc.wheelie_id
    };
    for (const auto& pid : mids) {
        if (const MechPartDef* mp = db.FindMechPart(pid)) upg_sum += mp->price;
    }
    if (const ForcedInductionDef* fi = db.FindForcedInduction(oc.fi_id)) upg_sum += fi->price;
    if (const NitrousDef* nos = db.FindNitrous(oc.nos_id)) upg_sum += nos->price;
    upg_sum += db.BottlePrice(1, oc.OwnedBottles());
    if (const GearboxDef* gb = db.FindGearbox(oc.gearbox_id)) upg_sum += gb->price;
    if (const DrivetrainDef* d = db.FindDrivetrain(oc.drive)) upg_sum += d->price;
    if (cdef && oc.engine_id != cdef->stock_engine_id) {
        if (const EngineDef* eng = db.FindEngine(oc.engine_id)) upg_sum += eng->swap_price;
    }
    // Engines on the shelf go with the car
    for (const auto& [engine, k] : oc.engine_kits) {
        if (engine == oc.engine_id) continue;
        const EngineDef* eng = db.FindEngine(engine);
        if (eng != nullptr && cdef && engine != cdef->stock_engine_id) upg_sum += eng->swap_price;
        for (const std::string* pid : {&k.intake_id, &k.exhaust_id, &k.camshaft_id, &k.internals_id, &k.ecu_id, &k.intercooler_id, &k.oil_cooler_id, &k.fuel_cooler_id}) {
            if (const MechPartDef* mp = db.FindMechPart(*pid)) upg_sum += mp->price;
        }
        if (const ForcedInductionDef* fi = db.FindForcedInduction(k.fi_id)) upg_sum += fi->price;
    }
    if (const BodyKitDef* kit = db.FindBodyKit(oc.bodykit_preset)) upg_sum += kit->price;

    struct VPair { const char* cat; int st; };
    const VPair vps[10] = {
        {"front_bumper", oc.front_bumper_style}, {"rear_bumper", oc.rear_bumper_style},
        {"side_skirt", oc.side_skirt_style},     {"hood", oc.hood_style},
        {"spoiler", oc.spoiler_style},           {"headlights", oc.headlights_style},
        {"taillights", oc.taillights_style},     {"rims", oc.rims_style},
        {"exhaust_visual", oc.exhaust_visual_style}, {"interior", oc.interior_style},
    };
    for (const auto& v : vps) {
        if (v.st > 0) {
            if (const VisualPartDef* vp = db.FindVisualPart(v.cat, v.st)) upg_sum += vp->price;
        }
    }
    out_upgrades_val = static_cast<int>(std::round(upg_sum * 0.50));
    return out_base_val + out_upgrades_val;
}

}  // namespace drag
