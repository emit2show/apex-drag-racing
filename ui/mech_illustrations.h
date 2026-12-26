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

inline std::string GetComponentBriefDescription(int tab_idx, const GameDatabase& db, const std::string& item_id) {
    switch (tab_idx) {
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
            if (item_id == "clutch_discs") return "Discos novos para a embraiagem montada. Gasta, patina com menos binário; queimada, já não passa força às rodas.";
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
        case 16: {
            if (item_id == "wear_engine") return "Gasta-se com rotações altas, pressão, nitro, calor e detonação. Gasto, perde cavalos e parte com mais facilidade.";
            if (item_id == "wear_turbo") return "Gasta-se com pressão no máximo e com o anti-lag. Gasto, já não chega à pressão toda.";
            if (item_id == "wear_gearbox") return "Gasta-se em cada passagem com carga. Gasta, passa mais devagar e abaixo dos 40% pode falhar mudanças.";
            return "Gastam-se a patinar e no burnout, mais depressa os macios. Gastos, agarram menos.";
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

inline void DrawComponentIllustration(Rectangle box, int tab_idx, const GameDatabase& db, const std::string& item_id) {
    DrawRectangleRounded(box, 0.10f, 6, Color{11, 15, 24, 248});
    DrawRectangleRoundedLinesEx(box, 0.10f, 6, 1.8f, Color{72, 115, 175, 225});

    // Subtle technical blueprint grid inside component box
    for (float gx = box.x + 18.0f; gx < box.x + box.width; gx += 22.0f) {
        DrawLine(static_cast<int>(gx), static_cast<int>(box.y + 24), static_cast<int>(gx), static_cast<int>(box.y + box.height - 6), Color{24, 34, 52, 160});
    }
    for (float gy = box.y + 30.0f; gy < box.y + box.height; gy += 22.0f) {
        DrawLine(static_cast<int>(box.x + 4), static_cast<int>(gy), static_cast<int>(box.x + box.width - 4), static_cast<int>(gy), Color{24, 34, 52, 160});
    }

    DrawText("PEÇA / COMPONENTE", static_cast<int>(box.x + 12), static_cast<int>(box.y + 6), 12, Color{135, 195, 255, 255});

    float cx = box.x + box.width * 0.5f;
    float cy = box.y + box.height * 0.55f;

    int stage = 1;
    if (const MechPartDef* mp = db.FindMechPart(item_id)) stage = mp->stage;
    Color hi_metal = (stage >= 3) ? Color{245, 195, 65, 255} : Color{200, 212, 228, 255};
    Color accent = (stage >= 3) ? Color{235, 55, 65, 255} : ((stage >= 1) ? Color{45, 165, 245, 255} : Color{120, 130, 145, 255});

    if (tab_idx == 14) {
        // Core with its tubes and tanks, taller the bigger the stage; frost on the coldest ones
        const float w = 112.0f + 14.0f * static_cast<float>(stage);
        const float h = 50.0f + 14.0f * static_cast<float>(stage);
        const Rectangle core{cx - w * 0.5f, cy - h * 0.5f - 6.0f, w, h};
        DrawRectangleRounded(Rectangle{core.x - 15.0f, core.y - 4.0f, 20.0f, core.height + 8.0f}, 0.5f, 6, hi_metal);
        DrawRectangleRounded(Rectangle{core.x + core.width - 5.0f, core.y - 4.0f, 20.0f, core.height + 8.0f}, 0.5f, 6, hi_metal);
        DrawRectangleRec(core, Color{52, 60, 76, 255});
        for (float y = core.y + 5.0f; y < core.y + core.height - 3.0f; y += 10.0f) {
            DrawRectangleRec(Rectangle{core.x, y, core.width, 4.0f}, Color{168, 178, 196, 255});
            for (float x = core.x + 3.0f; x < core.x + core.width - 3.0f; x += 6.0f) DrawLineEx(Vector2{x, y + 4.0f}, Vector2{x + 3.0f, y + 10.0f}, 1.2f, Color{120, 130, 150, 255});
        }
        DrawRectangleRounded(Rectangle{core.x - 34.0f, core.y + 4.0f, 24.0f, 13.0f}, 0.4f, 5, accent);
        DrawRectangleRounded(Rectangle{core.x + core.width + 10.0f, core.y + core.height - 17.0f, 24.0f, 13.0f}, 0.4f, 5, accent);
        return;
    }

    if (tab_idx == 15 && item_id.rfind("susp", 0) == 0) {
        // Shock absorber inside its spring
        const Color coil = item_id == "susp_stock" ? Color{120, 130, 150, 255} : (item_id == "susp_s1" ? Color{70, 170, 255, 255} : Color{255, 176, 48, 255});
        DrawRectangleRounded(Rectangle{cx - 5.0f, cy - 62.0f, 10.0f, 70.0f}, 0.5f, 6, Color{206, 214, 228, 255});
        DrawRectangleRounded(Rectangle{cx - 13.0f, cy - 4.0f, 26.0f, 58.0f}, 0.3f, 6, Color{66, 76, 96, 255});
        for (int i = 0; i < 6; ++i) {
            const float y = cy - 48.0f + static_cast<float>(i) * 13.0f;
            DrawLineEx(Vector2{cx - 25.0f, y + 9.0f}, Vector2{cx + 25.0f, y}, 7.0f, coil);
        }
        DrawCircleV(Vector2{cx, cy - 64.0f}, 9.0f, Color{170, 180, 200, 255});
        DrawCircleV(Vector2{cx, cy + 58.0f}, 9.0f, Color{170, 180, 200, 255});
        return;
    }
    if (tab_idx == 15 && item_id.rfind("wheelie", 0) == 0) {
        // Bar behind the rear wheel, with its little wheels near the ground
        const Color bar = item_id == "wheelie_none" ? Color{70, 80, 100, 255} : Color{255, 176, 48, 255};
        DrawLineEx(Vector2{cx - 74.0f, cy + 58.0f}, Vector2{cx + 74.0f, cy + 58.0f}, 3.0f, Color{120, 130, 150, 255});
        DrawCircleV(Vector2{cx + 34.0f, cy + 14.0f}, 42.0f, Color{30, 35, 46, 255});
        DrawCircleV(Vector2{cx + 34.0f, cy + 14.0f}, 22.0f, Color{170, 180, 200, 255});
        DrawLineEx(Vector2{cx + 34.0f, cy - 6.0f}, Vector2{cx - 56.0f, cy + 38.0f}, 7.0f, bar);
        DrawCircleV(Vector2{cx - 60.0f, cy + 46.0f}, 11.0f, bar);
        return;
    }
    if (tab_idx == 15) {
        // Differential between two half shafts; the plates show how tightly it holds them together
        const int plates = item_id == "diff_stock" ? 0 : (item_id == "diff_s1" ? 3 : (item_id == "diff_s2" ? 5 : 7));
        DrawRectangleRounded(Rectangle{cx - 86.0f, cy - 5.0f, 172.0f, 10.0f}, 0.5f, 6, Color{170, 180, 200, 255});
        for (float side : {-1.0f, 1.0f}) DrawRectangleRounded(Rectangle{cx + side * 82.0f - 9.0f, cy - 34.0f, 18.0f, 68.0f}, 0.4f, 6, Color{34, 40, 52, 255});
        DrawCircleV(Vector2{cx, cy}, 40.0f, Color{92, 104, 128, 255});
        DrawCircleV(Vector2{cx, cy}, 31.0f, Color{42, 50, 66, 255});
        for (int i = 0; i < plates; ++i) {
            const float x = cx + (static_cast<float>(i) - static_cast<float>(plates - 1) * 0.5f) * 7.5f;
            DrawRectangleRounded(Rectangle{x - 2.0f, cy - 22.0f, 4.0f, 44.0f}, 0.5f, 4, Color{255, 176, 48, 255});
        }
        if (plates == 0) DrawRing(Vector2{cx, cy}, 9.0f, 15.0f, 0.0f, 360.0f, 24, Color{170, 180, 200, 255});
        return;
    }
    if (tab_idx == 16) {
        // Spanner
        const Color steel{196, 206, 224, 255};
        DrawLineEx(Vector2{cx - 40.0f, cy + 40.0f}, Vector2{cx + 26.0f, cy - 26.0f}, 17.0f, steel);
        DrawCircleV(Vector2{cx + 36.0f, cy - 36.0f}, 25.0f, steel);
        DrawLineEx(Vector2{cx + 36.0f, cy - 36.0f}, Vector2{cx + 66.0f, cy - 66.0f}, 19.0f, Color{11, 15, 24, 255});
        DrawCircleV(Vector2{cx - 44.0f, cy + 44.0f}, 19.0f, steel);
        DrawCircleV(Vector2{cx - 44.0f, cy + 44.0f}, 8.0f, Color{11, 15, 24, 255});
        return;
    }

    if (tab_idx == 13) {
        // Car seen from above: engine, shafts and the wheels that push, in colour
        const bool front = item_id != "RWD";
        const bool rear = item_id != "FWD";
        const Color on{255, 196, 52, 255};
        const Color off{96, 106, 124, 255};
        const float top = cy - 62.0f;
        const float bottom = cy + 42.0f;
        DrawRectangleRounded(Rectangle{cx - 34.0f, top - 22.0f, 68.0f, bottom - top + 44.0f}, 0.4f, 8, Color{34, 42, 58, 255});
        DrawRectangleRounded(Rectangle{cx - 13.0f, top + 8.0f, 26.0f, 24.0f}, 0.25f, 4, Color{190, 200, 216, 255});
        if (rear) DrawLineEx(Vector2{cx, top + 30.0f}, Vector2{cx, bottom}, 5.0f, on);
        DrawLineEx(Vector2{cx - 42.0f, top}, Vector2{cx + 42.0f, top}, 5.0f, front ? on : off);
        DrawLineEx(Vector2{cx - 42.0f, bottom}, Vector2{cx + 42.0f, bottom}, 5.0f, rear ? on : off);
        for (const float side : {-1.0f, 1.0f}) {
            DrawRectangleRounded(Rectangle{cx + side * 48.0f - 8.0f, top - 17.0f, 16.0f, 34.0f}, 0.4f, 5, front ? on : off);
            DrawRectangleRounded(Rectangle{cx + side * 48.0f - 8.0f, bottom - 17.0f, 16.0f, 34.0f}, 0.4f, 5, rear ? on : off);
        }
        DrawTextCentered(item_id, cx, box.y + box.height - 24.0f, 16, box.width - 12.0f, Color{250, 210, 60, 255});
        return;
    }

    if (tab_idx == 12) {
        // Gear stack: one cog per speed, taller first gears on the left
        const GearboxDef* gb = db.FindGearbox(item_id);
        const int n = (gb != nullptr && gb->gears > 0) ? gb->gears : 5;
        const float shaft_y = cy - 14.0f;
        DrawLineEx(Vector2{box.x + 14.0f, shaft_y}, Vector2{box.x + box.width - 14.0f, shaft_y}, 7.0f, Color{150, 158, 172, 255});
        DrawLineEx(Vector2{box.x + 14.0f, shaft_y + 46.0f}, Vector2{box.x + box.width - 14.0f, shaft_y + 46.0f}, 7.0f, Color{120, 128, 142, 255});
        const float step = (box.width - 48.0f) / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            const float x = box.x + 24.0f + step * (static_cast<float>(i) + 0.5f);
            const float t = static_cast<float>(i) / static_cast<float>(std::max(1, n - 1));
            const float r_top = 14.0f + 18.0f * t;
            const float w = std::max(5.0f, step * 0.62f);
            DrawRectangleRounded(Rectangle{x - w * 0.5f, shaft_y - r_top, w, r_top * 2.0f}, 0.25f, 3, (i % 2 == 0) ? Color{204, 212, 226, 255} : Color{232, 178, 62, 255});
            const float r_bot = 46.0f - r_top;
            DrawRectangleRounded(Rectangle{x - w * 0.5f, shaft_y + 46.0f - r_bot, w, r_bot * 2.0f}, 0.25f, 3, Color{146, 154, 170, 255});
            const char* lbl = TextFormat("%d", i + 1);
            DrawText(lbl, static_cast<int>(x - MeasureText(lbl, 13) * 0.5f), static_cast<int>(box.y + box.height - 34.0f), 13, RAYWHITE);
        }
        const char* kind = gb == nullptr ? "" : (gb->type == "DCT" ? "DUPLA EMBRAIAGEM" : gb->type == "AUTO" ? "SEMIAUTOMÁTICA" : gb->type == "SEQ" ? "SEQUENCIAL" : gb->type == "DOG" ? "DOG-BOX" : gb->type == "H" ? "MANUAL EM H" : "DE ORIGEM");
        DrawText(kind, static_cast<int>(cx - MeasureText(kind, 13) * 0.5f), static_cast<int>(box.y + box.height - 18.0f), 13, Color{250, 210, 65, 255});
        return;
    }

    switch (tab_idx) {
        case 0: { // Admissao: Tubo + Filtro Conico Plissado
            DrawRectangleRounded(Rectangle{cx - 72.0f, cy - 12.0f, 68.0f, 24.0f}, 0.4f, 6, hi_metal);
            DrawRectangle(static_cast<int>(cx - 10), static_cast<int>(cy - 15), 10, 30, Color{40, 115, 230, 255}); // silicone coupler
            Vector2 f0{cx + 2.0f, cy - 34.0f}, f1{cx + 2.0f, cy + 34.0f}, f2{cx + 66.0f, cy + 22.0f}, f3{cx + 66.0f, cy - 22.0f};
            Color cone_c = (stage == 0) ? Color{70, 76, 88, 255} : Color{215, 42, 48, 255};
            DrawTriangle(f0, f1, f2, cone_c);
            DrawTriangle(f0, f2, f3, cone_c);
            for (int i = 0; i < 6; ++i) {
                float lx = cx + 10.0f + i * 9.5f;
                float hh = 31.0f - i * 1.8f;
                DrawLineEx(Vector2{lx, cy - hh}, Vector2{lx, cy + hh}, 2.0f, Color{120, 20, 26, 220});
            }
            DrawRectangle(static_cast<int>(cx + 64), static_cast<int>(cy - 22), 7, 44, hi_metal);
            break;
        }
        case 1: { // Escape: Coletor tubular + Panela Titanium Burnt Tip
            DrawLineEx(Vector2{cx - 76.0f, cy - 18.0f}, Vector2{cx - 32.0f, cy}, 6.0f, hi_metal);
            DrawLineEx(Vector2{cx - 76.0f, cy + 18.0f}, Vector2{cx - 32.0f, cy}, 6.0f, hi_metal);
            DrawLineEx(Vector2{cx - 34.0f, cy}, Vector2{cx - 8.0f, cy}, 10.0f, hi_metal);
            DrawRectangleRounded(Rectangle{cx - 10.0f, cy - 22.0f, 62.0f, 44.0f}, 0.25f, 6, Color{178, 188, 204, 255});
            DrawRectangleRoundedLinesEx(Rectangle{cx - 10.0f, cy - 22.0f, 62.0f, 44.0f}, 0.25f, 6, 2.0f, hi_metal);
            DrawRectangleRounded(Rectangle{cx + 50.0f, cy - 13.0f, 26.0f, 26.0f}, 0.2f, 4, (stage >= 2) ? Color{65, 145, 255, 255} : hi_metal);
            if (stage >= 2) DrawRectangle(static_cast<int>(cx + 66), static_cast<int>(cy - 12), 8, 24, Color{175, 75, 235, 230});
            break;
        }
        case 2: { // Cames: Dupla Arvore de Cames + Polias
            for (int r = 0; r < 2; ++r) {
                float ry = cy - 20.0f + r * 40.0f;
                DrawCircleV(Vector2{cx - 58.0f, ry}, 16.0f, accent);
                DrawCircleV(Vector2{cx - 58.0f, ry}, 7.0f, Color{22, 26, 36, 255});
                DrawRectangle(static_cast<int>(cx - 42), static_cast<int>(ry - 5), 112, 10, hi_metal);
                for (int l = 0; l < 4; ++l) {
                    float lx = cx - 26.0f + l * 27.0f;
                    float up = ((l + r) % 2 == 0) ? -9.0f : 3.0f;
                    DrawEllipse(static_cast<int>(lx), static_cast<int>(ry + up * 0.4f), 7, 13, Color{235, 210, 130, 255});
                }
            }
            break;
        }
        case 3: { // Pistoes & Bielas Forjadas
            DrawRectangleRounded(Rectangle{cx - 32.0f, cy - 56.0f, 64.0f, 40.0f}, 0.18f, 6, hi_metal);
            DrawLineEx(Vector2{cx - 30.0f, cy - 46.0f}, Vector2{cx + 30.0f, cy - 46.0f}, 2.2f, Color{55, 65, 80, 255});
            DrawLineEx(Vector2{cx - 30.0f, cy - 39.0f}, Vector2{cx + 30.0f, cy - 39.0f}, 2.2f, Color{55, 65, 80, 255});
            DrawCircleV(Vector2{cx, cy - 30.0f}, 8.0f, Color{40, 46, 58, 255});
            DrawRectangle(static_cast<int>(cx - 9), static_cast<int>(cy - 20), 18, 48, Color{170, 182, 198, 255});
            DrawRectangle(static_cast<int>(cx - 4), static_cast<int>(cy - 16), 8, 40, Color{110, 120, 136, 255}); // H-beam slot
            DrawRing(Vector2{cx, cy + 40.0f}, 12.0f, 21.0f, 0.0f, 360.0f, 24, hi_metal);
            break;
        }
        case 4: { // ECU Programavel
            Rectangle ecu{cx - 58.0f, cy - 42.0f, 116.0f, 78.0f};
            DrawRectangleRounded(ecu, 0.14f, 6, Color{28, 36, 52, 255});
            DrawRectangleRoundedLinesEx(ecu, 0.14f, 6, 2.2f, accent);
            for (int f = 0; f < 5; ++f) {
                DrawLine(static_cast<int>(ecu.x + 12), static_cast<int>(ecu.y + 10 + f * 6),
                         static_cast<int>(ecu.x + ecu.width - 12), static_cast<int>(ecu.y + 10 + f * 6), Color{65, 82, 112, 255});
            }
            Rectangle scr{cx - 44.0f, cy - 6.0f, 88.0f, 32.0f};
            DrawRectangleRounded(scr, 0.15f, 4, Color{10, 22, 18, 255});
            DrawLineEx(Vector2{scr.x + 6, scr.y + 26}, Vector2{scr.x + 34, scr.y + 12}, 2.5f, Color{65, 245, 130, 255});
            DrawLineEx(Vector2{scr.x + 34, scr.y + 12}, Vector2{scr.x + 64, scr.y + 7}, 2.5f, Color{65, 245, 130, 255});
            DrawLineEx(Vector2{scr.x + 64, scr.y + 7}, Vector2{scr.x + 82, scr.y + 10}, 2.5f, Color{255, 85, 75, 255});
            DrawRectangle(static_cast<int>(cx - 34), static_cast<int>(ecu.y + ecu.height), 68, 10, Color{195, 175, 85, 255});
            break;
        }
        case 5: { // Reducao de Peso: Backet em Carbono + Furos de Alivio
            DrawLineEx(Vector2{cx - 24.0f, cy - 52.0f}, Vector2{cx - 12.0f, cy + 28.0f}, 14.0f, Color{45, 50, 62, 255});
            DrawLineEx(Vector2{cx - 14.0f, cy + 28.0f}, Vector2{cx + 38.0f, cy + 24.0f}, 14.0f, Color{45, 50, 62, 255});
            DrawLineEx(Vector2{cx - 22.0f, cy - 50.0f}, Vector2{cx - 10.0f, cy + 26.0f}, 8.0f, accent);
            DrawRectangleRounded(Rectangle{cx - 64.0f, cy + 38.0f, 128.0f, 16.0f}, 0.3f, 4, hi_metal);
            for (int h = 0; h < 5; ++h) {
                DrawCircleV(Vector2{cx - 44.0f + h * 22.0f, cy + 46.0f}, 5.0f, Color{11, 15, 24, 255});
            }
            DrawText("-KG", static_cast<int>(cx + 16), static_cast<int>(cy - 34), 20, Color{85, 245, 145, 255});
            break;
        }
        case 6: { // Travoes: Disco Perfurado + Pinca Multipistao
            DrawRing(Vector2{cx, cy}, 20.0f, 52.0f, 0.0f, 360.0f, 36, Color{176, 186, 200, 255});
            DrawCircleV(Vector2{cx, cy}, 20.0f, Color{44, 50, 62, 255});
            for (int s = 0; s < 10; ++s) {
                float a = s * 0.6283185f;
                DrawCircleV(Vector2{cx + std::cos(a) * 34.0f, cy + std::sin(a) * 34.0f}, 2.5f, Color{35, 40, 50, 255});
                DrawCircleV(Vector2{cx + std::cos(a + 0.22f) * 44.0f, cy + std::sin(a + 0.22f) * 44.0f}, 2.5f, Color{35, 40, 50, 255});
            }
            DrawRing(Vector2{cx, cy}, 30.0f, 57.0f, 135.0f, 225.0f, 16, Color{230, 40, 45, 255});
            break;
        }
        case 7: { // Embraiagem Ceramica Multidisco
            DrawRing(Vector2{cx, cy}, 16.0f, 52.0f, 0.0f, 360.0f, 32, Color{185, 152, 95, 255});
            DrawRing(Vector2{cx, cy}, 24.0f, 38.0f, 0.0f, 360.0f, 24, Color{58, 66, 82, 255});
            for (int p = 0; p < 6; ++p) {
                float a = p * 1.0471975f;
                Vector2 sp{cx + std::cos(a) * 31.0f, cy + std::sin(a) * 31.0f};
                DrawCircleV(sp, 6.0f, accent);
            }
            DrawCircleV(Vector2{cx, cy}, 11.0f, hi_metal);
            break;
        }
        case 8: { // Pneus Drag Slick
            DrawCircleV(Vector2{cx, cy}, 54.0f, Color{24, 27, 32, 255});
            DrawRing(Vector2{cx, cy}, 33.0f, 54.0f, 0.0f, 360.0f, 36, Color{34, 38, 46, 255});
            DrawRing(Vector2{cx, cy}, 43.0f, 47.0f, 200.0f, 340.0f, 16, Color{245, 200, 45, 235}); // Drag slick sidewall lettering
            DrawCircleV(Vector2{cx, cy}, 31.0f, hi_metal);
            DrawCircleV(Vector2{cx, cy}, 23.0f, Color{20, 24, 32, 255});
            for (int s = 0; s < 5; ++s) {
                float a = s * 1.256637f;
                DrawLineEx(Vector2{cx, cy}, Vector2{cx + std::cos(a) * 28.0f, cy + std::sin(a) * 28.0f}, 5.0f, hi_metal);
            }
            break;
        }
        case 9: { // Turbo Single / Twin / Supercharger
            const ForcedInductionDef* fi = db.FindForcedInduction(item_id);
            std::string ftype = fi ? fi->type : "SINGLE_TURBO";
            if (ftype == "SUPERCHARGER") {
                DrawRectangleRounded(Rectangle{cx - 52.0f, cy - 30.0f, 104.0f, 54.0f}, 0.25f, 6, hi_metal);
                for (int r = 0; r < 5; ++r) {
                    DrawLineEx(Vector2{cx - 42.0f, cy - 20.0f + r * 9.0f}, Vector2{cx + 42.0f, cy - 20.0f + r * 9.0f}, 2.5f, Color{65, 75, 92, 255});
                }
                DrawCircleV(Vector2{cx - 56.0f, cy - 10.0f}, 14.0f, Color{42, 46, 56, 255});
                DrawCircleV(Vector2{cx - 56.0f, cy + 32.0f}, 12.0f, Color{42, 46, 56, 255});
                DrawLineEx(Vector2{cx - 66.0f, cy - 10.0f}, Vector2{cx - 66.0f, cy + 32.0f}, 4.0f, Color{25, 28, 34, 255});
            } else {
                int count = (ftype == "TWIN_TURBO") ? 2 : 1;
                for (int t = 0; t < count; ++t) {
                    float tx = (count == 1) ? cx : (cx - 32.0f + t * 64.0f);
                    float tr = (count == 1) ? 42.0f : 28.0f;
                    DrawRectangleRounded(Rectangle{tx, cy - tr, tr * 1.15f, tr * 0.55f}, 0.3f, 4, hi_metal);
                    DrawCircleV(Vector2{tx, cy}, tr, hi_metal);
                    DrawCircleV(Vector2{tx, cy}, tr * 0.62f, Color{24, 30, 42, 255});
                    for (int b = 0; b < 8; ++b) {
                        float a = b * 0.785398f;
                        DrawLineEx(Vector2{tx, cy}, Vector2{tx + std::cos(a) * tr * 0.56f, cy + std::sin(a) * tr * 0.56f}, 2.2f, Color{95, 210, 255, 255});
                    }
                    DrawCircleV(Vector2{tx, cy}, tr * 0.16f, GOLD);
                }
            }
            break;
        }
        case 10: { // Garrafa de Nitro N2O
            if (item_id.rfind("bottles_", 0) == 0) {
                const int n = item_id.back() - '0';
                for (int i = 0; i < n; ++i) {
                    const float x = cx + (static_cast<float>(i) - static_cast<float>(n - 1) * 0.5f) * 44.0f;
                    DrawCircleV(Vector2{x, cy - 26.0f}, 17.0f, Color{24, 132, 235, 255});
                    DrawRectangleRounded(Rectangle{x - 17.0f, cy - 28.0f, 34.0f, 76.0f}, 0.3f, 6, Color{24, 132, 235, 255});
                    DrawRectangleRec(Rectangle{x - 5.0f, cy - 52.0f, 10.0f, 11.0f}, Color{225, 185, 55, 255});
                    DrawTextCentered("N2O", x, cy + 2.0f, 13, 32.0f, RAYWHITE);
                }
                break;
            }
            Rectangle bot{cx - 24.0f, cy - 34.0f, 48.0f, 82.0f};
            Color bc = (item_id == "nos_none") ? Color{70, 78, 92, 255} : Color{24, 132, 235, 255};
            DrawCircleV(Vector2{cx, cy - 30.0f}, 24.0f, bc);
            DrawRectangleRounded(bot, 0.25f, 6, bc);
            DrawRectangle(static_cast<int>(cx - 7), static_cast<int>(cy - 62), 14, 12, Color{225, 185, 55, 255});
            DrawCircleV(Vector2{cx + 14.0f, cy - 56.0f}, 8.0f, RAYWHITE);
            DrawCircleLines(static_cast<int>(cx + 14), static_cast<int>(cy - 56), 8.0f, GOLD);
            DrawText("N2O", static_cast<int>(cx - 17), static_cast<int>(cy - 2), 17, RAYWHITE);
            break;
        }
        default: { // Engine Swap (I4/I6, V8/V10/V12, Rotary, Boxer)
            const EngineDef* eng = db.FindEngine(item_id);
            std::string lay = eng ? eng->layout : "I6";
            if (lay.find("ROTARY") != std::string::npos) {
                DrawCircleV(Vector2{cx, cy}, 44.0f, Color{65, 74, 90, 255});
                DrawCircleV(Vector2{cx, cy}, 34.0f, Color{22, 26, 36, 255});
                Vector2 r0{cx, cy - 28.0f}, r1{cx - 25.0f, cy + 16.0f}, r2{cx + 25.0f, cy + 16.0f};
                DrawTriangle(r0, r1, r2, Color{235, 180, 55, 255});
                DrawCircleV(Vector2{cx, cy + 2.0f}, 9.0f, hi_metal);
            } else if (lay.find("V") == 0 || lay.find("W") == 0) {
                DrawLineEx(Vector2{cx - 12.0f, cy + 26.0f}, Vector2{cx - 48.0f, cy - 26.0f}, 24.0f, hi_metal);
                DrawLineEx(Vector2{cx + 12.0f, cy + 26.0f}, Vector2{cx + 48.0f, cy - 26.0f}, 24.0f, hi_metal);
                DrawLineEx(Vector2{cx - 34.0f, cy - 34.0f}, Vector2{cx - 58.0f, cy - 18.0f}, 10.0f, Color{220, 48, 48, 255});
                DrawLineEx(Vector2{cx + 34.0f, cy - 34.0f}, Vector2{cx + 58.0f, cy - 18.0f}, 10.0f, Color{220, 48, 48, 255});
                DrawCircleV(Vector2{cx, cy + 26.0f}, 18.0f, Color{62, 70, 86, 255});
            } else {
                DrawRectangleRounded(Rectangle{cx - 46.0f, cy - 16.0f, 92.0f, 48.0f}, 0.16f, 6, Color{135, 145, 162, 255});
                DrawRectangleRounded(Rectangle{cx - 50.0f, cy - 34.0f, 100.0f, 20.0f}, 0.25f, 6, Color{215, 45, 52, 255});
                for (int c = 0; c < 4; ++c) {
                    DrawCircleV(Vector2{cx - 30.0f + c * 20.0f, cy - 24.0f}, 5.0f, hi_metal);
                }
            }
            if (eng) {
                int tw = MeasureText(eng->code.c_str(), 13);
                DrawText(eng->code.c_str(), static_cast<int>(cx - tw * 0.5f), static_cast<int>(box.y + box.height - 22), 13, Color{250, 210, 65, 255});
            }
            break;
        }
    }
}

inline void DrawCarPartLocationOverlay(Rectangle car_zone,
                                       const CarDef* cdef,
                                       const std::string& drive,
                                       const CarRenderPose& pose,
                                       const CarRenderAnchors& anchors,
                                       int tab_idx,
                                       float anim_t) {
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
        case 16:  // Reparações
            targets.push_back(eng_pos);
            targets.push_back(drive == "FWD" ? fw : rw);
            zone_label = "LOCAL: PEÇAS DE DESGASTE";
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

inline void DrawStatDeltaWithArrow(float x,
                                   float y,
                                   float w,
                                   const char* stat_name,
                                   const char* transition_txt,
                                   float raw_diff,
                                   const char* gain_badge_txt,
                                   bool lower_is_better = false) {
    Rectangle row{x, y, w, 32.0f};
    DrawRectangleRounded(row, 0.22f, 4, Color{20, 26, 38, 225});

    bool changed = (std::abs(raw_diff) > 0.04f);
    bool is_up = (raw_diff > 0.0f);
    bool is_good = lower_is_better ? (raw_diff < -0.04f) : (raw_diff > 0.04f);

    Color badge_col = !changed ? Color{140, 152, 172, 255}
                    : (is_good ? Color{55, 235, 120, 255} : Color{255, 82, 82, 255});

    DrawText(stat_name, static_cast<int>(x + 10), static_cast<int>(y + 8), 14, Color{215, 225, 240, 255});
    DrawText(transition_txt, static_cast<int>(x + 145), static_cast<int>(y + 8), 14, RAYWHITE);

    // Right side pill with vector UP / DOWN triangle arrow + explicit gain/loss text
    Rectangle pill{x + w - 260.0f, y + 3.0f, 252.0f, 26.0f};
    DrawRectangleRounded(pill, 0.35f, 4, changed ? Color{badge_col.r, badge_col.g, badge_col.b, 38} : Color{32, 38, 50, 180});
    DrawRectangleRoundedLinesEx(pill, 0.35f, 4, 1.3f, badge_col);

    float ax = pill.x + 15.0f;
    float ay = pill.y + pill.height * 0.5f;
    if (!changed) {
        DrawRectangle(static_cast<int>(ax - 5), static_cast<int>(ay - 1.5f), 10, 3, badge_col);
    } else if (is_up) {
        DrawTriangle(Vector2{ax, ay - 6.5f}, Vector2{ax - 6.5f, ay + 5.5f}, Vector2{ax + 6.5f, ay + 5.5f}, badge_col);
    } else {
        DrawTriangle(Vector2{ax, ay + 6.5f}, Vector2{ax + 6.5f, ay - 5.5f}, Vector2{ax - 6.5f, ay - 5.5f}, badge_col);
    }

    DrawText(gain_badge_txt, static_cast<int>(pill.x + 28), static_cast<int>(pill.y + 6), 13, badge_col);
}

struct CartLineItem {
    std::string category;
    std::string label;
    std::string unlock_key;
    int price = 0;
    int slot_kind = 0;
};

// New friction discs for a clutch the car already has
inline int ClutchDiscPrice(const GameDatabase& db, const std::string& clutch_id) {
    const MechPartDef* mp = db.FindMechPart(clutch_id);
    return std::max(280, mp != nullptr ? static_cast<int>(static_cast<float>(mp->price) * 0.35f) / 10 * 10 : 0);
}

// Below this a part can let go at any moment
inline constexpr float kWornOut = 0.10f;

struct PartCondition {
    const char* name = "";
    float health = 1.0f;
    int shop_tab = 0;     // where it is repaired in the workshop, and which line
    int shop_item = 0;
};

// Everything that wears on a car, the turbo only if it has one
inline std::vector<PartCondition> CarCondition(const OwnedCar& car, bool has_turbo) {
    constexpr int kRepairs = 16;
    constexpr int kClutch = 7;
    constexpr int kLast = 99;  // the list stops at its last line, the new discs
    std::vector<PartCondition> out;
    out.push_back({"Motor", car.Health(WearPart::ENGINE), kRepairs, 0});
    if (has_turbo) out.push_back({"Turbo", car.Health(WearPart::TURBO), kRepairs, 1});
    out.push_back({"Caixa", car.Health(WearPart::GEARBOX), kRepairs, has_turbo ? 2 : 1});
    out.push_back({"Pneus", car.Health(WearPart::TIRES), kRepairs, has_turbo ? 3 : 2});
    out.push_back({"Embraiagem", car.ClutchHealth(), kClutch, kLast});
    return out;
}

inline bool IsWornOut(const std::vector<PartCondition>& parts) {
    return std::any_of(parts.begin(), parts.end(), [](const PartCondition& p) { return p.health < kWornOut; });
}

inline Color ConditionColor(float health) {
    if (health < kWornOut) return Color{255, 62, 54, 255};
    if (health < 0.35f) return Color{255, 138, 58, 255};
    return health < 0.65f ? Color{250, 208, 84, 255} : Color{92, 226, 134, 255};
}

inline const char* WearName(WearPart part) {
    switch (part) {
        case WearPart::ENGINE: return "Motor";
        case WearPart::TURBO: return "Turbo";
        case WearPart::GEARBOX: return "Caixa de velocidades";
        case WearPart::TIRES: return "Pneus motrizes";
    }
    return "";
}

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
    if (const auto now = draft.clutch_health.find(draft.clutch_id); now != draft.clutch_health.end()) {
        const auto before = orig.clutch_health.find(draft.clutch_id);
        if (before != orig.clutch_health.end() && now->second > before->second + 0.001f) {
            items.push_back(CartLineItem{"Embraiagem", "Discos novos", "", ClutchDiscPrice(db, draft.clutch_id), 14});
        }
    }
    for (int k = 0; k < 4; ++k) {
        const std::string key = draft.WearKey(kWearParts[k]);
        const auto now = draft.health.find(key);
        const auto before = orig.health.find(key);
        if (now == draft.health.end() || before == orig.health.end() || now->second <= before->second + 0.001f) continue;
        OwnedCar worn = draft;
        worn.health = orig.health;
        items.push_back(CartLineItem{"Reparação", WearName(kWearParts[k]), "", db.RepairPrice(worn, kWearParts[k]), 43 + k});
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
            items.push_back(CartLineItem{"Engine Swap", eng->code + " - " + eng->name, eng->id, eng->swap_price, 11});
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
        case 14: draft.clutch_health = orig.clutch_health; break;
        case 15: draft.intercooler_id = kit.intercooler_id; break;
        case 16: draft.oil_cooler_id = kit.oil_cooler_id; break;
        case 17: draft.fuel_cooler_id = kit.fuel_cooler_id; break;
        case 40: draft.diff_id = orig.diff_id; break;
        case 41: draft.suspension_id = orig.suspension_id; break;
        case 42: draft.wheelie_id = orig.wheelie_id; break;
        case 43: case 44: case 45: case 46: {
            const std::string key = draft.WearKey(kWearParts[slot_kind - 43]);
            const auto before = orig.health.find(key);
            if (before != orig.health.end()) draft.health[key] = before->second;
            else draft.health.erase(key);
            break;
        }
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
    // The buyer takes the repairs off the price
    int repairs = 0;
    for (WearPart part : kWearParts) repairs += db.RepairPrice(oc, part);
    out_base_val = std::max(out_base_val / 3, out_base_val - repairs);
    return out_base_val + out_upgrades_val;
}

}  // namespace drag
