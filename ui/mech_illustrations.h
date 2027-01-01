#pragma once

#include "../core/game_db.h"
#include "../core/types.h"
#include "../render/car_renderer.h"
#include "ui_text.h"
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

namespace drag {

// Places of the car where a part goes. Several of them share a picture and a description
enum ShopSlot : int {
    kIntake = 0, kExhaust, kCams, kInternals, kEcu, kWeight, kBrakes, kClutch, kTires, kAspiration, kNitro, kEngine, kGearbox, kDrive,
    kIntercooler, kOilCooler, kFuelCooler, kDifferential, kSuspension, kWheelieBar, kBooster,
    kHead, kStroke, kIgnition, kPulleys, kWastegate, kWaterMeth, kDriveshaft, kTractionBars, kUndertray, kShifter, kGearset
};

inline int ArtOf(int slot) {
    if (slot >= kIntercooler && slot <= kFuelCooler) return 14;
    if (slot >= kDifferential && slot <= kWheelieBar) return 15;
    switch (slot) {
        case kBooster:
        case kWastegate: return kAspiration;
        case kHead: return kCams;
        case kStroke: return kInternals;
        case kIgnition: return kEcu;
        case kPulleys: return kIntake;
        case kWaterMeth: return 14;
        case kDriveshaft: return kDrive;
        case kTractionBars: return 15;
        case kUndertray: return kWeight;
        case kShifter:
        case kGearset: return kGearbox;
        default: return slot;
    }
}

inline std::string GetComponentBriefDescription(int slot, const GameDatabase& db, const std::string& item_id) {
    if (const MechPartDef* written = db.FindMechPart(item_id); written != nullptr && !written->text.empty()) return written->text;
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

    DrawRectangleRounded(Rectangle{car_zone.x + 6.0f, car_zone.y + 4.0f, MeasureText(zone_label, 13) + 12.0f, 20.0f}, 0.3f, 6, Color{8, 12, 20, 205});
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

// Tier color for shop part cards and X-Ray nodes: 0 = Origem, 1 = Street, 2 = Sport, 3+ = Pro/Max
inline Color PartTierColor(int stage) {
    if (stage >= 7) return Color{255, 74, 110, 255};   // Dragster / Red
    if (stage >= 4) return Color{255, 132, 48, 255};   // Race / Orange
    if (stage >= 3) return Color{255, 202, 74, 255};   // Pro / Gold
    if (stage == 2) return Color{186, 108, 255, 255};  // Sport / Violet
    if (stage == 1) return Color{72, 208, 255, 255};   // Street / Ice Blue
    return Color{124, 142, 174, 255};                  // Origem / Steel
}

inline int StageOfPart(const GameDatabase& db, const std::string& id) {
    if (const MechPartDef* mp = db.FindMechPart(id); mp != nullptr) return mp->stage;
    if (const ForcedInductionDef* fi = db.FindForcedInduction(id); fi != nullptr) {
        if (fi->type == "STOCK") return 0;
        if (id.find("dragster") != std::string::npos) return 7;
        if (id.find("mega") != std::string::npos || id.find("giant") != std::string::npos) return 4;
        if (id.find("pro") != std::string::npos || id.find("s3") != std::string::npos) return 3;
        if (id.find("s2") != std::string::npos || fi->type == "TWIN_TURBO") return 2;
        return 1;
    }
    if (const NitrousDef* n = db.FindNitrous(id); n != nullptr) {
        if (n->power_kw_bonus <= 0.0f) return 0;
        return n->power_kw_bonus >= 90.0f ? 3 : (n->power_kw_bonus >= 55.0f ? 2 : 1);
    }
    if (const GearboxDef* g = db.FindGearbox(id); g != nullptr) {
        if (g->id == "gearbox_stock") return 0;
        return g->price >= 6000 ? 3 : (g->price >= 2500 ? 2 : 1);
    }
    return 0;
}

// Automatic 1-line engineering diagnostic highlighting the car's biggest mechanical bottleneck
inline std::string WeakestPointDiagnostic(const GameDatabase& db, const OwnedCar& car) {
    const ComputedCarStats st = db.ComputeCarStats(car);
    const int tires_s = StageOfPart(db, car.tires_id);
    const int clutch_s = StageOfPart(db, car.clutch_id);
    const int susp_s = StageOfPart(db, car.suspension_id);
    const int diff_s = StageOfPart(db, car.diff_id);
    const int ic_s = StageOfPart(db, car.intercooler_id);
    const int int_s = StageOfPart(db, car.internals_id);
    const int brk_s = StageOfPart(db, car.brakes_id);

    if (st.peak_hp > 320.0f && tires_s <= 1) return "Ponto fraco: Pneus — demasiada potência para a aderência atual.";
    if (st.peak_hp > 520.0f && tires_s <= 2) return "Ponto fraco: Pneus — precisa de Drag Slick para agarrar no arranque.";
    if (st.peak_hp > 360.0f && st.shift_duration_sec > 0.17f && clutch_s <= 1) return "Ponto fraco: Embraiagem/Caixa — passagens lentas a travar o tempo.";
    if ((st.has_turbo || st.has_supercharger) && st.max_boost_bar >= 1.3f && ic_s == 0) return "Ponto fraco: Intercooler — ar quente a roubar potência e fiabilidade.";
    if (st.peak_hp > 480.0f && int_s <= 1) return "Ponto fraco: Internos — bloco perto do limite térmico sob carga.";
    if (st.peak_hp > 400.0f && diff_s == 0) return "Ponto fraco: Diferencial — uma roda patina sozinha no arranque.";
    if (st.peak_hp > 450.0f && susp_s == 0) return "Ponto fraco: Suspensão — transfere melhor o peso no arranque.";
    if (st.peak_hp > 600.0f && brk_s == 0) return "Ponto fraco: Travões — discos de origem fracos para o burnout e meta.";
    if (st.peak_hp < 240.0f) return "Equilibrado: pronto para mais caudal de ar, ECU ou sobrealimentação.";
    return "Conjunto equilibrado: afina relações de caixa e pressão de pneus para cortar décimas.";
}

// Holographic engineering X-Ray overlay directly on top of the preview car in the mechanical shop
inline void DrawCarXRayOverlay(const GameDatabase& db,
                               const OwnedCar& car,
                               const CarDef* cdef,
                               const CarRenderPose& pose,
                               const CarRenderAnchors& anchors,
                               Rectangle zone,
                               float anim_t) {
    const float len_px = (cdef ? cdef->visual.length_m : 4.4f) * pose.px_per_meter;
    const float wheel_r = (cdef ? cdef->visual.wheel_radius_m : 0.32f) * pose.px_per_meter;
    const float rx_f = cdef ? cdef->visual.rear_axle_x : 0.20f;
    const float fx_f = cdef ? cdef->visual.front_axle_x : 0.80f;
    const Vector2 rw{pose.rear_bumper_screen_x + rx_f * len_px, pose.ground_screen_y - wheel_r};
    const Vector2 fw{pose.rear_bumper_screen_x + fx_f * len_px, pose.ground_screen_y - wheel_r};
    const float wb = std::max(80.0f, fw.x - rw.x);
    const float body_y = rw.y - wb * 0.20f;
    const float pulse = 0.5f + 0.5f * std::sin(anim_t * 4.2f);

    bool rear_or_mid = false;
    if (cdef) {
        const std::string& id = cdef->id;
        rear_or_mid = cdef->category == "Supercar" || id.find("911") != std::string::npos || id.find("nsx") != std::string::npos ||
                      id.find("mr2") != std::string::npos || id.find("r5_turbo") != std::string::npos ||
                      id.find("beetle") != std::string::npos || id.find("c8") != std::string::npos;
    }
    const Vector2 eng = rear_or_mid ? Vector2{rw.x + wb * 0.22f, body_y} : anchors.engine_bay_pos;
    const Vector2 ic = rear_or_mid ? Vector2{rw.x + wb * 0.34f, body_y + 8.0f} : Vector2{fw.x + wb * 0.16f, body_y + 10.0f};
    const Vector2 box = Vector2{eng.x + (rear_or_mid ? -wb * 0.14f : -wb * 0.22f), body_y + 14.0f};
    const Vector2 nos = Vector2{rw.x - wb * 0.08f, body_y - 6.0f};

    // Subtle dark blueprint tint + sweeping vertical cyan scanline
    DrawRectangleRec(Rectangle{zone.x, zone.y + 4.0f, zone.width, zone.height - 8.0f}, Color{4, 14, 24, 96});
    const float scan_x = zone.x + std::fmod(anim_t * 145.0f, zone.width);
    BeginBlendMode(BLEND_ADDITIVE);
    DrawRectangleGradientH(static_cast<int>(scan_x - 36.0f), static_cast<int>(zone.y + 6.0f), 36, static_cast<int>(zone.height - 12.0f), Color{50, 210, 255, 0}, Color{50, 210, 255, 34});
    DrawLineEx(Vector2{scan_x, zone.y + 6.0f}, Vector2{scan_x, zone.y + zone.height - 6.0f}, 1.6f, Color{96, 232, 255, 110});
    EndBlendMode();

    // Compute installed tier per subsystem
    const int eng_tier = std::max({StageOfPart(db, car.intake_id), StageOfPart(db, car.exhaust_id), StageOfPart(db, car.camshaft_id), StageOfPart(db, car.internals_id), StageOfPart(db, car.ecu_id)});
    const int fi_tier = std::max(StageOfPart(db, car.fi_id), StageOfPart(db, car.intercooler_id));
    const int trans_tier = std::max({StageOfPart(db, car.clutch_id), StageOfPart(db, car.gearbox_id), StageOfPart(db, car.diff_id)});
    const int susp_tier = std::max(StageOfPart(db, car.suspension_id), StageOfPart(db, car.bars_id));
    const int brk_tier = StageOfPart(db, car.brakes_id);
    const int nos_tier = StageOfPart(db, car.nos_id);
    const int tire_tier = StageOfPart(db, car.tires_id);

    const Color c_eng = PartTierColor(eng_tier);
    const Color c_fi = PartTierColor(fi_tier);
    const Color c_tr = PartTierColor(trans_tier);
    const Color c_su = PartTierColor(susp_tier);
    const Color c_br = PartTierColor(brk_tier);
    const Color c_no = PartTierColor(nos_tier);
    const Color c_ti = PartTierColor(tire_tier);

    // Holographic chassis rails & driveline shaft
    DrawLineEx(Vector2{rw.x - wheel_r * 0.6f, rw.y + 2.0f}, Vector2{fw.x + wheel_r * 0.6f, fw.y + 2.0f}, 2.2f, Color{72, 208, 255, 95});
    DrawLineEx(box, rw, 3.0f, Color{c_tr.r, c_tr.g, c_tr.b, 185});
    const std::string drv = cdef != nullptr ? car.Drive(*cdef) : std::string("RWD");
    if (drv == "AWD" || drv == "FWD") DrawLineEx(box, fw, 2.6f, Color{c_tr.r, c_tr.g, c_tr.b, 185});
    // Exhaust pipe run
    DrawLineEx(eng, anchors.exhaust_screen_pos, 2.2f, Color{c_eng.r, c_eng.g, c_eng.b, 140});
    // Intercooler charge pipe
    DrawLineEx(ic, eng, 2.4f, Color{c_fi.r, c_fi.g, c_fi.b, 165});
    if (nos_tier > 0) DrawLineEx(nos, eng, 2.0f, Color{c_no.r, c_no.g, c_no.b, 175});

    // Engine block & gearbox wireframe silhouettes
    const Rectangle eng_box{eng.x - 24.0f, eng.y - 16.0f, 48.0f, 32.0f};
    DrawRectangleRounded(eng_box, 0.25f, 4, Color{c_eng.r, c_eng.g, c_eng.b, 65});
    DrawRectangleRoundedLinesEx(eng_box, 0.25f, 4, 2.0f, c_eng);
    const Rectangle tr_box{box.x - 16.0f, box.y - 10.0f, 32.0f, 20.0f};
    DrawRectangleRounded(tr_box, 0.25f, 4, Color{c_tr.r, c_tr.g, c_tr.b, 65});
    DrawRectangleRoundedLinesEx(tr_box, 0.25f, 4, 1.8f, c_tr);
    // Intercooler core
    DrawRectangleRounded(Rectangle{ic.x - 8.0f, ic.y - 12.0f, 16.0f, 24.0f}, 0.2f, 3, Color{c_fi.r, c_fi.g, c_fi.b, 75});
    DrawRectangleRoundedLinesEx(Rectangle{ic.x - 8.0f, ic.y - 12.0f, 16.0f, 24.0f}, 0.2f, 3, 1.6f, c_fi);
    // Brake discs & tire grip rings + suspension struts
    for (const Vector2& w : {rw, fw}) {
        DrawRing(w, wheel_r * 0.42f, wheel_r * 0.56f, 0.0f, 360.0f, 22, c_br);
        DrawRing(w, wheel_r * 0.88f, wheel_r * 0.99f, 0.0f, 360.0f, 26, Color{c_ti.r, c_ti.g, c_ti.b, 195});
        DrawLineEx(Vector2{w.x, w.y - wheel_r * 0.5f}, Vector2{w.x, w.y - wheel_r * 1.45f}, 2.4f, c_su);
    }
    if (nos_tier > 0) {
        DrawRectangleRounded(Rectangle{nos.x - 14.0f, nos.y - 7.0f, 28.0f, 14.0f}, 0.45f, 4, Color{c_no.r, c_no.g, c_no.b, 95});
        DrawRectangleRoundedLinesEx(Rectangle{nos.x - 14.0f, nos.y - 7.0f, 28.0f, 14.0f}, 0.45f, 4, 1.8f, c_no);
    }

    // Crisp engineering callout tags — mathematically guaranteed ZERO overlap & ZERO crossing leader lines!
    struct XTag {
        Vector2 pt;
        std::string lbl;
        Color col;
        float tw = 0.0f;
        float x = 0.0f;
        float y = 0.0f;
    };
    std::vector<XTag> tags;
    auto push_tag = [&](Vector2 pt, const char* name, int tier, Color col) {
        XTag t;
        t.pt = pt;
        t.lbl = tier > 0 ? std::string(name) + " S" + std::to_string(tier) : std::string(name) + " STD";
        t.col = col;
        t.tw = static_cast<float>(MeasureText(t.lbl.c_str(), 12)) + 16.0f;
        t.x = pt.x - t.tw * 0.5f;
        tags.push_back(std::move(t));
    };
    push_tag(eng, "MOTOR", eng_tier, c_eng);
    push_tag(ic, "TURBO/IC", fi_tier, c_fi);
    push_tag(box, "CAIXA/DIFF", trans_tier, c_tr);
    push_tag(rw, "PNEUS/SUSP", std::max(tire_tier, susp_tier), PartTierColor(std::max(tire_tier, susp_tier)));
    if (nos_tier > 0) push_tag(nos, "NITRO", nos_tier, c_no);

    // Sort left-to-right by anchor X so leader lines never cross
    std::sort(tags.begin(), tags.end(), [](const XTag& a, const XTag& b) { return a.pt.x < b.pt.x; });

    const float pad_x = 10.0f;
    const float gap_x = 8.0f;
    const float min_x = zone.x + pad_x;
    const float max_x = zone.x + zone.width - pad_x;
    const float row_y = zone.y + 46.0f;  // Safely below the top-right LIGAR/ACELERAR rev pads (y = zone.y + 6..42)
    float total_w = 0.0f;
    for (const XTag& t : tags) total_w += t.tw;
    total_w += gap_x * static_cast<float>(std::max<size_t>(1, tags.size()) - 1);

    if (total_w <= (max_x - min_x)) {
        // Single clean horizontal row with guaranteed minimum gap_x separation
        for (size_t i = 0; i < tags.size(); ++i) {
            tags[i].y = row_y;
            tags[i].x = std::clamp(tags[i].x, min_x, max_x - tags[i].tw);
            if (i > 0 && tags[i].x < tags[i - 1].x + tags[i - 1].tw + gap_x) {
                tags[i].x = tags[i - 1].x + tags[i - 1].tw + gap_x;
            }
        }
        // Push back left if the right-most tag overflowed max_x
        if (!tags.empty() && tags.back().x + tags.back().tw > max_x) {
            tags.back().x = max_x - tags.back().tw;
            for (int i = static_cast<int>(tags.size()) - 2; i >= 0; --i) {
                const float lim = tags[static_cast<size_t>(i) + 1].x - gap_x - tags[static_cast<size_t>(i)].tw;
                if (tags[static_cast<size_t>(i)].x > lim) tags[static_cast<size_t>(i)].x = lim;
            }
        }
    } else {
        // Tight zone fallback: two cleanly staggered rows (even on row 0, odd on row 1) with independent non-overlap pass
        for (int row = 0; row < 2; ++row) {
            float prev_end = min_x - gap_x;
            for (size_t i = static_cast<size_t>(row); i < tags.size(); i += 2) {
                tags[i].y = row_y + static_cast<float>(row) * 26.0f;
                tags[i].x = std::max(std::clamp(tags[i].x, min_x, max_x - tags[i].tw), prev_end + gap_x);
                prev_end = tags[i].x + tags[i].tw;
            }
        }
    }

    for (const XTag& t : tags) {
        const float cx = t.x + t.tw * 0.5f;
        const float bot = t.y + 21.0f;
        const float knee_y = std::min(t.pt.y, bot + 10.0f);
        DrawLineEx(Vector2{cx, bot}, Vector2{cx, knee_y}, 1.3f, Color{t.col.r, t.col.g, t.col.b, 175});
        DrawLineEx(Vector2{cx, knee_y}, t.pt, 1.3f, Color{t.col.r, t.col.g, t.col.b, 175});
        DrawCircleV(t.pt, 3.8f + pulse * 1.2f, t.col);
        const Rectangle pill{t.x, t.y, t.tw, 21.0f};
        DrawRectangleRec(pill, Color{10, 11, 15, 236});
        DrawRectangleRec(Rectangle{pill.x, pill.y, 3.0f, pill.height}, t.col);
        DrawRectangleLinesEx(pill, 1.2f, t.col);
        DrawText(t.lbl.c_str(), static_cast<int>(t.x + 8.0f), static_cast<int>(t.y + 4.0f), 12, t.col);
    }

    // Compact weakest-point diagnostic bar sitting neatly beside the bottom-left RAIO-X toggle (zero overlap!)
    const std::string diag = WeakestPointDiagnostic(db, car);
    const Rectangle bar{zone.x + 158.0f, zone.y + zone.height - 34.0f, std::max(120.0f, zone.width - 166.0f), 28.0f};
    DrawRectangleRec(bar, Color{10, 11, 15, 232});
    DrawRectangleLinesEx(bar, 1.2f, Color{0, 229, 255, 165});
    DrawTextFit(diag, bar.x + 10.0f, bar.y + 7.0f, 13, bar.width - 18.0f, Color{206, 236, 255, 255});
}


// Lines of the bill for the parts of kMechSlots are numbered from here on
inline constexpr int kMechCartKind = 100;

struct CartLineItem {
    std::string category;
    std::string label;
    std::string unlock_key;
    int price = 0;
    int slot_kind = 0;
};

inline std::vector<CartLineItem> CollectCartItems(const GameDatabase& db, const OwnedCar& orig, const OwnedCar& draft) {
    std::vector<CartLineItem> items;
    // The parts of the engine stay with it: another engine needs its own
    const bool new_engine = draft.engine_id != orig.engine_id;
    for (size_t i = 0; i < std::size(kMechSlots); ++i) {
        const MechSlot& ms = kMechSlots[i];
        const std::string& now = draft.*ms.car;
        const bool engine_part = ms.kit != nullptr;
        const std::string key = engine_part ? OwnedCar::EnginePartKey(draft.engine_id, now) : now;
        if ((now != orig.*ms.car || (engine_part && new_engine)) && orig.unlocked_items.count(key) == 0) {
            const MechPartDef* mp = db.FindMechPart(now);
            if (mp && mp->price > 0) {
                items.push_back(CartLineItem{ms.label, mp->name, key, mp->price, kMechCartKind + static_cast<int>(i)});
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

    if (draft.tuning.weight_balance != orig.tuning.weight_balance && draft.tuning.weight_balance > 0) {
        const BallastPreset& bp = kBallastPresets[std::clamp(draft.tuning.weight_balance, 0, 5)];
        if (bp.price > 0 && orig.unlocked_items.count(bp.key) == 0) {
            items.push_back(CartLineItem{"Gravidade", bp.name, bp.key, bp.price, 14});
        }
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
    const CarDef* orig_car_def = db.FindCar(orig.car_id);
    for (const auto& vs : vslots) {
        if (vs.d != vs.o && vs.d != 0) {
            std::string key = std::string(vs.jcat) + "_" + std::to_string(vs.d);
            if (orig.unlocked_items.count(key) == 0) {
                if (vs.kind == 25 && orig_car_def != nullptr) {
                    if (const SpoilerItem* sp = db.FindSpoilerFor(*orig_car_def, vs.d)) {
                        if (sp->price > 0) items.push_back(CartLineItem{vs.cat, sp->name, key, sp->price, vs.kind});
                        continue;
                    }
                }
                if (vs.d >= 10 && (vs.kind == 21 || vs.kind == 22 || vs.kind == 23 || vs.kind == 29)) {
                    const char* grp = vs.kind == 21 ? "front" : (vs.kind == 22 ? "rear" : (vs.kind == 23 ? "skirt" : "exhaust"));
                    if (const SpoilerItem* ap = db.FindAeroPart(grp, vs.d)) {
                        if (ap->price > 0) items.push_back(CartLineItem{vs.cat, ap->name, key, ap->price, vs.kind});
                        continue;
                    }
                }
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
inline constexpr const char* kEngineTraits[6] = {"Todos", "Diesel", "VTEC", "Turbo", "Compressor", "Atmosférico"};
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
        case 1: return e.diesel;
        case 2: return e.vtec_rpm > 0.0f;
        case 3: return e.stock_aspiration.find("TURBO") != std::string::npos;
        case 4: return e.stock_aspiration == "SUPERCHARGER";
        case 5: return e.stock_aspiration == "NA";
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
    if (e.diesel) kind += " Diesel";
    if (EngineHasTrait(e, 3)) kind += " turbo";
    if (EngineHasTrait(e, 4)) kind += " compressor";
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
        car.tuning.final_drive = std::clamp(cdef->final_drive * st.redline_rpm / std::max(3500.0f, stock->redline_rpm), kLongestFinal, 5.40f);
    }
    if (car.gearbox_id != "gearbox_stock") db.InstallGearbox(car, car.gearbox_id);
    car.tuning.launch_control_rpm = std::clamp(car.tuning.launch_control_rpm, st.idle_rpm + 800.0f, st.redline_rpm - 200.0f);
    return car;
}

inline void RevertCartSlot(const GameDatabase& db, const OwnedCar& orig, OwnedCar& draft, int slot_kind) {
    const EngineKit kit = orig.KitOf(draft.engine_id);
    if (slot_kind >= kMechCartKind) {
        const MechSlot& ms = kMechSlots[static_cast<size_t>(slot_kind - kMechCartKind)];
        const float before = db.ComputeCarStats(draft).redline_rpm;
        draft.*ms.car = ms.kit != nullptr ? kit.*ms.kit : orig.*ms.car;
        // The final drive had been changed along with the revs of the engine
        if (ms.car == &OwnedCar::stroke_id) draft.tuning.final_drive = std::clamp(draft.tuning.final_drive * db.ComputeCarStats(draft).redline_rpm / std::max(1000.0f, before), kLongestFinal, 7.0f);
        return;
    }
    switch (slot_kind) {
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
        case 14: draft.tuning.weight_balance = orig.tuning.weight_balance; break;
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
    for (const MechSlot& ms : kMechSlots) {
        if (const MechPartDef* mp = db.FindMechPart(oc.*ms.car)) upg_sum += mp->price;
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
        for (const MechSlot& ms : kMechSlots) {
            const MechPartDef* mp = ms.kit != nullptr ? db.FindMechPart(k.*ms.kit) : nullptr;
            if (mp != nullptr) upg_sum += mp->price;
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
