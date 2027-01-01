// Tuning screen: gearbox, engine map, chassis and shift lights, each setting with an explanation beside it
#include "ui_screens.h"
#include "mech_illustrations.h"
#include "ui_text.h"
#include "ui_widgets.h"
#include "../physics/auto_tune.h"
#include "../audio/engine_state.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr const char* kTabs[4] = {"CAIXA", "MOTOR", "CHASSIS", "LUZES"};

struct Tip {
    const char* title;
    const char* text;
};

const Tip kTipGear{"Relações da caixa",
                   "Número maior = mudança mais curta: acelera mais, mas acaba mais cedo. Se patinas em 1ª, baixa o número. Se a rotação cai muito ao passar, aproxima esta mudança da anterior."};
const Tip kTipFinal{"Diferencial final",
                    "Encurta ou estica todas as mudanças de uma vez. Sobe se chegas à meta sem usar a última mudança; desce se bates no corte antes da meta. Quanto maior a distância, mais baixo."};
const Tip kTipLaunch{"Launch control",
                     "Rotação a que o motor espera na linha. Sobe se o carro sai mole ou o turbo está vazio; desce se patina no arranque. Vai até ao corte, mas perto dele o motor aquece mais na linha."};
const Tip kTipStall{"Launch control (conversor)",
                    "Até onde o motor sobe antes de o carro andar. Vai até ao corte. Sem trava de transmissão, os travões só o seguram a 80%. Alto demais, perdes força a escorregar em cada passagem."};
const Tip kTipFuel{"Combustível",
                   "As octanas dizem quanta pressão e ignição o motor aguenta sem detonar. Usa o mais barato que deixe a barra da detonação no verde. O preço é por corrida."};
const Tip kTipDieselFuel{"Gasóleo",
                         "Um Diesel não detona como os motores a gasolina, por isso aqui não há octanas. O gasóleo de corrida queima mais depressa e deixa menos fumo. O preço é por corrida."};
const Tip kTipInjection{"Avanço da injeção",
                        "Injetar mais cedo dá tempo ao gasóleo para queimar todo. Cada grau dá um pouco mais de força até aos +5; depois disso só perdes."};
const Tip kTipDieselMixture{"Quantidade de gasóleo",
                            "Número mais baixo = mais gasóleo: mais binário, mais calor e mais fumo preto. De origem fica nos 1.30, limpo. Abaixo de 1.15 larga uma nuvem até o turbo encher."};
const Tip kTipVtec{"Ponto do VTEC",
                   "Rotação a que entra a came brava. Cedo demais o motor perde força em baixo; tarde demais fica preso na came mansa. O ponto certo é onde as duas dão o mesmo: aí não se sente degrau. Vê no banco de potência."};
const Tip kTipBoost{"Pressão do turbo",
                    "Mais pressão = mais cavalos, mais calor e mais octanas. Sobe até a barra chegar ao amarelo e pára aí. Se o carro só patina, menos pressão pode ser mais rápido."};
const Tip kTipSpark{"Avanço da ignição",
                    "Zero é o mapa seguro de origem. Cada grau dá um pouco mais de força até aos +5; depois disso só perdes. Se a barra ficar vermelha, recua 2 graus."};
const Tip kTipMixture{"Mistura (lambda)",
                      "Número mais baixo = mais gasolina, motor mais fresco. O melhor anda por 0.82 com turbo e 0.88 sem turbo. Acima de 0.92 aquece muito e pode partir."};
const Tip kTipAntilag{"Anti-lag",
                      "Mantém o turbo cheio na linha, com estouros no escape. Suave chega para quase tudo. Forte arranca com mais pressão, mas aquece muito o motor."};
const Tip kTipBov{"Válvula de descarga (BOV)",
                  "Escolhe o som da válvula quando largas o acelerador ou passas de caixa: Clássica (Psssh), Turbo Flutter (Stu-tu-tu!) ou Race Whistle agudo."};
const Tip kTipStiff{"Dureza das molas",
                    "Tração atrás: macia (0.30 a 0.45), para o peso ir para as rodas de trás. Tração à frente: dura (0.80 ou mais), para o peso não fugir da frente. Tração total: a meio."};
const Tip kTipHeight{"Altura",
                     "Mais alto passa mais peso para trás no arranque; mais baixo segura-o. Sobe num tração atrás que patina, baixa num tração à frente."};
const Tip kTipFront{"Amortecedor da frente",
                    "Solto (perto de 0) deixa a frente subir depressa e carrega logo as rodas de trás. Preso (perto de 1) segura a frente: é o que quer um tração à frente."};
const Tip kTipRear{"Amortecedor de trás",
                   "Solto demais, o carro salta e os pneus agarram aos soluços. Preso demais, o peso chega tarde. Começa em 0.55 e mexe 0.05 de cada vez."};
const Tip kTipDiff{"Aperto do autoblocante",
                   "Quanto mais apertado, mais as duas rodas puxam juntas. Tração atrás e total: perto de 100%. Tração à frente: a meio, senão o volante luta contigo e perdes tração."};
const Tip kTipWheelie{"Barra anti-cavalinho",
                      "Baixa segura a frente logo de início; alta deixa-a levantar um pouco, o que carrega mais as rodas de trás. Se a frente sobe demais e perdes tempo, baixa."};
const Tip kTipPressure{"Pressão dos pneus",
                       "Menos pressão agarra mais no arranque, mas o pneu aquece com a velocidade e pode rebentar. Em 1/4 de milha podes baixar; em 1 milha deixa perto do normal."};
const Tip kTipLights{"Luzes de mudança",
                     "Em automático seguem o melhor ponto de cada mudança. Passa quando acende a verde. Se as tuas mãos são lentas, personaliza e põe a verde 200 RPM mais cedo."};

}  // namespace

void UiScreens::HandleTuningMenu(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 int sw, int sh) {
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    const ComputedCarStats stats = db.ComputeCarStats(*car);
    const TuningLimits lim = TuningLimits::Of(db, *car);
    CarTuning& tune = car->tuning;
    const bool pad = in.using_gamepad;

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "AFINAÇÃO", pad, sw);

    if (in.cancel || header_back_clicked_) {
        header_back_clicked_ = false;
        save_mgr.Save(save);
        screen_ = parent_;
        audio.TriggerUiClick();
        return;
    }

    CarRenderPose pose;
    pose.px_per_meter = 104.0f;
    pose.rear_bumper_screen_x = 80.0f;
    pose.ground_screen_y = 392.0f;
    car_renderer.DrawCarShowroom(db, *car, pose);

    // ---- Left: buttons, prediction and the drawing that goes with the tab ------------------------------------------
    // On the strip without an end what counts is the top speed, as in the longest one
    if (free_run_dist_idx_ >= kTimedDistances) free_run_dist_idx_ = kTimedDistances - 1;
    const RaceDistance& distance = kDistances[free_run_dist_idx_];
    const char* const short_name[kTimedDistances] = {"1/4 de milha", "1/2 milha", "1 milha", "2 milhas"};
    if (DrawInteractiveButton(Rectangle{24.0f, 66.0f, 292.0f, 38.0f}, TextFormat("%sAfinar para: %s", pad ? "[X] " : "", short_name[free_run_dist_idx_]), false, Color{58, 92, 165, 255}) || in.x_pressed) {
        free_run_dist_idx_ = (free_run_dist_idx_ + 1) % kTimedDistances;
        tune_time_sec_ = 0.0f;
        tune_before_sec_ = 0.0f;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{326.0f, 66.0f, 304.0f, 38.0f}, pad ? "[Y] Afinação automática" : "Afinação automática", true, Color{36, 160, 92, 255}) || in.y_pressed) {
        AutoTune(db, *car, RaceConditions{}, distance.meters, save.traction_help);
        save_mgr.Save(save);
        audio.TriggerBackfire(0.5f);
        ShowToast("Afinado para esta distância. Agora podes mexer a partir daqui.");
        return;
    }

    // The time this setup should make, worked out again a moment after the last change
    float stamp = tune.final_drive * 7.0f + tune.launch_control_rpm * 0.013f + tune.stall_rpm * 0.017f + tune.boost_target_bar * 11.0f + tune.ignition_deg * 1.3f + tune.lambda * 97.0f +
                  tune.damper_front * 3.1f + tune.damper_rear * 5.3f + tune.diff_lock * 7.7f + tune.wheelie_bar * 1.9f + tune.suspension_stiffness * 13.0f + tune.ride_height_offset_mm * 0.37f +
                  tune.tire_pressure_psi * 0.71f + static_cast<float>(tune.antilag) * 23.0f + static_cast<float>(tune.weight_balance) * 43.0f + stats.vtec_rpm * 0.041f + db.FuelOf(*car).octane * 0.9f + db.FuelOf(*car).power * 53.0f + (save.traction_help ? 501.0f : 0.0f) +
                  static_cast<float>(free_run_dist_idx_) * 1009.0f + static_cast<float>(car->uid) * 211.0f;
    for (size_t g = 0; g < tune.gear_ratios.size(); ++g) stamp += tune.gear_ratios[g] * (31.0f + static_cast<float>(g) * 3.0f);
    if (stamp != tune_stamp_) {
        tune_stamp_ = stamp;
        tune_wait_ = 0.30f;
    } else if (tune_wait_ > 0.0f) {
        tune_wait_ -= GetFrameTime();
        if (tune_wait_ <= 0.0f) {
            const float t = SimulateRun(db, *car, RaceConditions{}, distance.meters, save.traction_help).et_sec;
            if (tune_car_uid_ != car->uid || tune_time_sec_ <= 0.0f) tune_before_sec_ = t;
            else if (std::abs(t - tune_time_sec_) > 0.0005f) tune_before_sec_ = tune_time_sec_;
            tune_car_uid_ = car->uid;
            tune_time_sec_ = t;
        }
    }
    const Rectangle guess{24.0f, 112.0f, 606.0f, 34.0f};
    DrawRectangleRec(guess, Color{12, 16, 25, 235});
    if (tune_wait_ > 0.0f) {
        DrawTextFit("A simular a corrida...", 40.0f, 120.0f, 17, 560.0f, Color{170, 186, 214, 255});
    } else {
        const float gain = tune_time_sec_ - tune_before_sec_;
        DrawTextFit(tune_time_sec_ > 0.0f ? TextFormat("Tempo previsto: %.2f s", tune_time_sec_) : "Tempo previsto: não chega ao fim", 40.0f, 120.0f, 18, 300.0f, RAYWHITE);
        const char* change = std::abs(gain) < 0.005f ? "igual ao que tinhas" : (gain < 0.0f ? TextFormat("%.2f s mais rápido", -gain) : TextFormat("%.2f s mais lento", gain));
        DrawTextFit(change, 350.0f, 120.0f, 18, 270.0f, std::abs(gain) < 0.005f ? Color{170, 186, 214, 255} : (gain < 0.0f ? Color{92, 244, 134, 255} : Color{255, 128, 96, 255}));
    }

    const Rectangle card{24.0f, 410.0f, 606.0f, 294.0f};
    look::Box(card, Color{12, 16, 25, 240}, Color{65, 84, 118, 220}, 1.5f);
    if (tune_tab_ == 1) DrawEngineMapCard(db, *car, stats, card);
    else if (tune_tab_ == 2) DrawChassisCard(db, *car, stats, card);
    else DrawGearChart(db, *car, stats, card);

    if (DrawInteractiveButton(Rectangle{card.x + 16.0f, card.y + 248.0f, 278.0f, 36.0f}, pad ? "[-] Repor tudo" : "Repor tudo", false, Color{135, 58, 48, 255}) || in.minus_pressed) {
        const std::string fuel = tune.fuel_id;
        const int keep_ballast = tune.weight_balance;
        CarTuning fresh;
        fresh.boost_target_bar = tune.boost_target_bar;
        fresh.launch_control_rpm = tune.launch_control_rpm;
        fresh.fuel_id = fuel;
        fresh.weight_balance = keep_ballast;
        tune = fresh;
        db.InstallGearbox(*car, car->gearbox_id);
        save_mgr.Save(save);
        ShowToast("Afinação reposta.");
        return;
    }
    if (DrawInteractiveButton(Rectangle{card.x + 306.0f, card.y + 248.0f, 284.0f, 36.0f}, pad ? "[+] Ir à mecânica" : "Ir à mecânica", false, Color{48, 92, 168, 255}) || in.plus_pressed) {
        save_mgr.Save(save);
        // The parts behind each tab: gearbox, ECU, suspension
        const int category[4] = {2, 0, 1, 2};
        const int slot[4] = {kGearbox, kEcu, kSuspension, kGearbox};
        OpenShop(*car, category[tune_tab_], slot[tune_tab_], AppScreen::UPGRADES_HUB);
        audio.TriggerUiClick();
        return;
    }

    // ---- Right: tabs, settings and the explanation of the one that is selected -------------------------------------
    int want_tab = tune_tab_;
    if (in.tab_prev) want_tab = (tune_tab_ + 3) % 4;
    if (in.tab_next) want_tab = (tune_tab_ + 1) % 4;
    for (int i = 0; i < 4; ++i) {
        if (DrawInteractiveButton(Rectangle{645.0f + 154.0f * static_cast<float>(i), 66.0f, 149.0f, 38.0f}, kTabs[i], tune_tab_ == i, Color{40, 158, 112, 255})) want_tab = i;
    }
    if (want_tab != tune_tab_) {
        tune_tab_ = want_tab;
        tune_row_idx_ = 0;
        audio.TriggerUiClick();
        return;
    }

    const Rectangle panel{645.0f, 112.0f, 615.0f, 592.0f};
    DrawRectangleRec(panel, Color{14, 18, 26, 238});
    const Rectangle help{panel.x + 12.0f, panel.y + panel.height - 148.0f, panel.width - 24.0f, 136.0f};

    const int gears = static_cast<int>(tune.gear_ratios.size());
    const bool stall = lim.stall_max > 0.0f;
    int rows = 0;
    switch (tune_tab_) {
        case 0: rows = gears + 2; break;
        case 1: rows = stats.vtec_rpm > 0.0f ? 7 : 6; break;
        case 2: rows = 7; break;
        default: rows = tune.shift_light_custom ? 4 : 1; break;
    }
    tune_row_idx_ = std::clamp(tune_row_idx_, 0, rows - 1);
    if (in.nav_up) { tune_row_idx_ = (tune_row_idx_ + rows - 1) % rows; audio.TriggerUiClick(); }
    if (in.nav_down) { tune_row_idx_ = (tune_row_idx_ + 1) % rows; audio.TriggerUiClick(); }
    const int dir = in.nav_right ? 1 : (in.nav_left ? -1 : 0);

    float y = panel.y + 12.0f;
    const float row_h = std::min(50.0f, (help.y - y - 6.0f) / static_cast<float>(rows));
    int row = 0;
    const Tip* tip = &kTipGear;
    std::string note;
    auto box = [&]() { return Rectangle{panel.x + 14.0f, y, panel.width - 28.0f, row_h - 5.0f}; };

    auto slider = [&](const char* name, float& val, float lo, float hi, float step, const char* text, Color col, const Tip& about, const char* locked = nullptr) {
        const bool sel = tune_row_idx_ == row;
        const Rectangle r = box();
        if (locked != nullptr) {
            DrawRectangleRec(r, Color{20, 24, 32, 220});
            DrawTextFit(TextFormat("%s:  %s", name, locked), r.x + 14.0f, r.y + r.height * 0.5f - 8.0f, 16, r.width - 28.0f, Color{128, 138, 158, 255});
            if (sel) DrawFocusRow(r);
            if (CheckCollisionPointRec(GetMousePosition(), r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) tune_row_idx_ = row;
        } else {
            float norm = (hi > lo) ? std::clamp((val - lo) / (hi - lo), 0.0f, 1.0f) : 0.0f;
            float picked = 0.0f;
            if (DrawSliderRow(r, name, text, norm, sel, picked, col)) {
                tune_row_idx_ = row;
                val = std::clamp(lo + std::round(picked * (hi - lo) / step) * step, lo, hi);
            } else if (sel && dir != 0) {
                val = std::clamp(std::round((val + static_cast<float>(dir) * step) / step) * step, lo, hi);
            }
        }
        if (tune_row_idx_ == row) tip = &about;
        y += row_h;
        ++row;
    };
    // Returns -1 or 1 when the player asks for the previous or the next option
    auto choice = [&](const char* text, bool lit, Color col, const Tip& about) {
        const bool sel = tune_row_idx_ == row;
        const Rectangle r = box();
        int move = 0;
        if (DrawInteractiveButton(r, text, lit, col)) {
            tune_row_idx_ = row;
            move = 1;
        } else if (sel && (dir != 0 || in.confirm)) {
            move = dir != 0 ? dir : 1;
        }
        if (sel) DrawFocusRow(r);
        if (tune_row_idx_ == row) tip = &about;
        if (move != 0) audio.TriggerUiClick();
        y += row_h;
        ++row;
        return move;
    };

    if (tune_tab_ == 0) {
        for (int g = 0; g < gears; ++g) {
            float& ratio = tune.gear_ratios[static_cast<size_t>(g)];
            slider(TextFormat("%dª mudança", g + 1), ratio, 0.38f, 5.60f, 0.02f, TextFormat("%.2f", ratio), SKYBLUE, kTipGear);
        }
        slider("Diferencial final", tune.final_drive, kLongestFinal, 6.50f, 0.02f, TextFormat("%.2f", tune.final_drive), GOLD, kTipFinal);
        if (stall) {
            const float top = std::floor(std::max(lim.stall_max, stats.LimiterRpm()) / 50.0f) * 50.0f;
            slider("Launch control (conversor)", tune.stall_rpm, 1800.0f, top, 50.0f,
                   stats.transbrake ? TextFormat("%.0f RPM", tune.stall_rpm) : TextFormat("%.0f RPM (%.0f na linha)", tune.stall_rpm, tune.stall_rpm * 0.8f), Color{235, 95, 255, 255}, kTipStall);
            // Here the converter decides, and nothing left from another gearbox may hold it back
            tune.launch_control_rpm = std::max(tune.launch_control_rpm, tune.stall_rpm);
        } else {
            slider("Launch control", tune.launch_control_rpm, std::ceil((stats.idle_rpm + 600.0f) / 50.0f) * 50.0f, std::floor(stats.LimiterRpm() / 50.0f) * 50.0f, 50.0f,
                   TextFormat("%.0f RPM", tune.launch_control_rpm), Color{235, 95, 255, 255}, kTipLaunch,
                   stats.torque_converter ? TextFormat("o conversor de origem segura-o às %.0f RPM", stats.stall_rpm * 0.8f) : nullptr);
        }
    } else if (tune_tab_ == 1) {
        const FuelDef* fuel = &db.FuelOf(*car);
        const int move = choice(TextFormat("<  %s  -  %s por corrida  >", fuel->name.c_str(), FormatMoney(fuel->run_price).c_str()), true, Color{150, 104, 24, 255}, stats.diesel ? kTipDieselFuel : kTipFuel);
        if (move != 0) {
            const auto& fuels = db.Fuels();
            int at = 0;
            for (size_t i = 0; i < fuels.size(); ++i) {
                if (fuels[i].id == fuel->id) at = static_cast<int>(i);
            }
            const int n = static_cast<int>(fuels.size());
            for (int k = 0; k < n; ++k) {
                at = (at + move + n) % n;
                if (fuels[static_cast<size_t>(at)].diesel != stats.diesel) continue;
                if (db.PartStage(car->ecu_id) >= fuels[static_cast<size_t>(at)].min_ecu) break;
                ShowToast(fuels[static_cast<size_t>(at)].name + ": precisa de uma ECU programável.", Color{255, 190, 90, 255});
            }
            tune.fuel_id = fuels[static_cast<size_t>(at)].id;
        }
        if (tune_row_idx_ == 0) note = fuel->description;
        const float bar = std::clamp(tune.boost_target_bar, 0.0f, stats.max_boost_bar);
        tune.boost_target_bar = bar;
        slider("Pressão do turbo", tune.boost_target_bar, 0.0f, stats.max_boost_bar, 0.02f, TextFormat("%.2f bar", bar), Color{255, 85, 95, 255}, kTipBoost,
               stats.max_boost_bar > 0.01f ? nullptr : "este motor não tem turbo nem compressor");
        slider(stats.diesel ? "Avanço da injeção" : "Avanço da ignição", tune.ignition_deg, -lim.ignition_deg, lim.ignition_deg, 0.5f, TextFormat("%+.1f graus", tune.ignition_deg), Color{255, 206, 70, 255}, stats.diesel ? kTipInjection : kTipSpark,
               lim.ignition_deg > 0.0f ? nullptr : "precisa de uma ECU reprogramada");
        if (stats.diesel) {
            // The same setting on the scale of a Diesel, that always has air to spare
            const float shown = 1.30f + (tune.lambda - 0.84f) * 2.2f;
            slider("Gasóleo (lambda)", tune.lambda, 0.72f, 1.00f, 0.01f, TextFormat("%.2f %s", shown, stats.smoke > 0.70f ? "fumo preto" : (stats.smoke > 0.35f ? "algum fumo" : "limpo")), Color{110, 214, 170, 255}, kTipDieselMixture,
                   lim.mixture ? nullptr : "precisa de uma ECU programável");
        } else slider("Mistura (lambda)", tune.lambda, 0.72f, 1.00f, 0.01f, TextFormat("%.2f %s", tune.lambda, tune.lambda < 0.80f ? "rica" : (tune.lambda > 0.90f ? "pobre" : "")), Color{110, 214, 170, 255}, kTipMixture,
               lim.mixture ? nullptr : "precisa de uma ECU programável");
        if (stats.vtec_rpm > 0.0f) {
            OwnedCar factory = *car;
            factory.tuning.vtec_rpm = 0.0f;
            const float origin = db.VtecPoint(factory);
            float point = std::round(stats.vtec_rpm / 50.0f) * 50.0f;
            const float shown = point;
            slider("Ponto do VTEC", point, std::ceil(origin * 0.60f / 50.0f) * 50.0f, std::floor(origin * 1.25f / 50.0f) * 50.0f, 50.0f, TextFormat("%.0f RPM", shown), Color{240, 62, 54, 255}, kTipVtec,
                   lim.vtec ? nullptr : TextFormat("às %.0f RPM; para mudar, ECU programável", origin));
            if (point != shown) tune.vtec_rpm = point;
            if (tune_row_idx_ == row - 1) note = TextFormat("De origem entra às %.0f RPM.", origin);
        }
        if (lim.antilag) {
            const char* const lag[3] = {"Anti-lag: DESLIGADO", "Anti-lag: SUAVE", "Anti-lag: FORTE"};
            const int step = choice(lag[tune.antilag], tune.antilag > 0, tune.antilag == 2 ? Color{190, 60, 40, 255} : Color{160, 98, 32, 255}, kTipAntilag);
            if (step != 0) tune.antilag = (tune.antilag + step + 3) % 3;
        } else {
            float none = 0.0f;
            slider("Anti-lag", none, 0.0f, 1.0f, 1.0f, "", GRAY, kTipAntilag, stats.diesel ? "um Diesel não precisa" : "precisa de turbo e de uma ECU programável");
        }
        if (stats.has_turbo) {
            static constexpr const char* kBovNames[3] = {
                "Válvula BOV: Clássica (Psssh)",
                "Válvula BOV: Turbo Flutter (Stu-tu-tu!)",
                "Válvula BOV: Race Whistle (Agudo)"
            };
            tune.bov_style = std::clamp(tune.bov_style, 0, 2);
            const int bstep = choice(kBovNames[tune.bov_style], tune.bov_style > 0, Color{42, 132, 178, 255}, kTipBov);
            if (bstep != 0) {
                tune.bov_style = (tune.bov_style + bstep + 3) % 3;
                SynthControlParams sp;
                sp.engine = MakeEngineSound(db, *car, stats, stats.idle_rpm + 1500.0f, 0.0f, 1.0f);
                audio.SetParams(sp);
                audio.TriggerBOV(0.95f);
            }
        }
    } else if (tune_tab_ == 2) {
        const char* const fixed = lim.dampers ? nullptr : "precisa de coilovers ou amortecedores de drag";
        const float normal = VehicleSetup::TirePressureRef(car->tires_id);
        const float under = normal - tune.tire_pressure_psi;
        slider(under > 9.0f ? "Pneus: podem rebentar" : (under > 5.0f ? "Pneus: aquecem a andar" : "Pressão dos pneus"), tune.tire_pressure_psi, 12.0f, 44.0f, 0.5f,
               TextFormat("%.1f PSI", tune.tire_pressure_psi), under > 9.0f ? RED : ORANGE, kTipPressure);
        slider("Dureza das molas", tune.suspension_stiffness, 0.10f, 1.00f, 0.05f, TextFormat("%.2f", tune.suspension_stiffness), Color{140, 220, 95, 255}, kTipStiff);
        slider("Altura", tune.ride_height_offset_mm, -45.0f, 25.0f, 1.0f, TextFormat("%+.0f mm", tune.ride_height_offset_mm), GREEN, kTipHeight);
        slider("Amortecedor da frente", tune.damper_front, 0.0f, 1.0f, 0.05f, TextFormat("%.2f", tune.damper_front), Color{96, 200, 255, 255}, kTipFront, fixed);
        slider("Amortecedor de trás", tune.damper_rear, 0.0f, 1.0f, 0.05f, TextFormat("%.2f", tune.damper_rear), Color{96, 200, 255, 255}, kTipRear, fixed);
        slider("Autoblocante", tune.diff_lock, 0.0f, 1.0f, 0.05f, TextFormat("%.0f%%", tune.diff_lock * 100.0f), GOLD, kTipDiff,
               lim.differential ? nullptr : (db.PartStage(car->diff_id) >= 3 ? "bloqueio total, não se regula" : "precisa de um diferencial autoblocante"));
        slider("Barra anti-cavalinho", tune.wheelie_bar, 0.0f, 1.0f, 0.05f, TextFormat("%.0f%%", tune.wheelie_bar * 100.0f), Color{220, 160, 255, 255}, kTipWheelie,
               lim.wheelie_bar ? nullptr : "não está montada");
        if (tune_row_idx_ == 0) note = TextFormat("Estes pneus foram feitos para %.0f PSI.", normal);
    } else {
        const VehicleSetup setup = VehicleSetup::Build(db, *car, stats);
        const ShiftLights best = ShiftLights::Automatic(setup.best_shift[std::min<size_t>(1, setup.best_shift.size() - 1)], stats);
        const std::string mode = tune.shift_light_custom ? std::string("Luzes: PERSONALIZADAS") : std::string(TextFormat("Luzes: AUTOMÁTICAS (verde perto das %.0f RPM)", best.green));
        if (choice(mode.c_str(), tune.shift_light_custom, Color{150, 104, 24, 255}, kTipLights) != 0) {
            tune.shift_light_custom = !tune.shift_light_custom;
            // Start from the automatic points the first time, or when the engine has changed since
            if (tune.shift_light_custom && (tune.shift_green_rpm == CarTuning{}.shift_green_rpm || tune.shift_red_rpm > stats.max_rpm || tune.shift_green_rpm < stats.redline_rpm * 0.5f)) {
                tune.shift_yellow_rpm = best.yellow;
                tune.shift_green_rpm = best.green;
                tune.shift_red_rpm = best.red;
            }
        } else if (tune.shift_light_custom) {
            const float lo = std::round(stats.redline_rpm * 0.40f / 100.0f) * 100.0f;
            const float hi = std::floor(stats.max_rpm / 50.0f) * 50.0f;
            slider("Luz amarela", tune.shift_yellow_rpm, lo, hi, 50.0f, TextFormat("%.0f RPM", tune.shift_yellow_rpm), Color{255, 206, 40, 255}, kTipLights);
            slider("Luz verde", tune.shift_green_rpm, lo, hi, 50.0f, TextFormat("%.0f RPM", tune.shift_green_rpm), Color{52, 226, 108, 255}, kTipLights);
            slider("Luz vermelha", tune.shift_red_rpm, lo, hi, 50.0f, TextFormat("%.0f RPM", tune.shift_red_rpm), Color{255, 60, 50, 255}, kTipLights);
            tune.shift_green_rpm = std::max(tune.shift_green_rpm, tune.shift_yellow_rpm);
            tune.shift_red_rpm = std::max(tune.shift_red_rpm, tune.shift_green_rpm);
        }
    }

    look::Box(help, Color{22, 30, 46, 250}, Color{70, 128, 190, 220}, 1.4f);
    DrawTextFit(tip->title, help.x + 14.0f, help.y + 9.0f, 18, help.width - 28.0f, Color{120, 214, 255, 255});
    std::string text = tip->text;
    if (!note.empty()) text += " " + note;
    DrawTextWrapped(text, Rectangle{help.x + 14.0f, help.y + 34.0f, help.width - 28.0f, help.height - 40.0f}, 16, Color{220, 230, 246, 255});
}

void UiScreens::DrawGearChart(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, Rectangle card) const {
    // Engine speed against road speed, one tooth per gear
    const CarDef* cdef = db.FindCar(car.car_id);
    const GearboxDef* box = db.FindGearbox(car.gearbox_id);
    const CarTuning& tune = car.tuning;
    const size_t gears = tune.gear_ratios.size();
    DrawTextFit(TextFormat("%s  |  %zu velocidades  |  passagem %.0f ms", box != nullptr ? box->name.c_str() : "Caixa", gears, stats.shift_duration_sec * 1000.0f),
                card.x + 16.0f, card.y + 10.0f, 17, card.width - 32.0f, Color{250, 210, 55, 255});

    const float wheel_circ = 2.0f * 3.1415926f * (cdef != nullptr ? cdef->chassis.TireRadius(car.rim_size_inch, car.tire_profile) : 0.32f);
    auto speed_at = [&](size_t g, float rpm) {
        const float ratio = std::max(0.4f, tune.gear_ratios[g] * tune.final_drive);
        return ((rpm / 60.0f) / ratio) * wheel_circ * 3.6f;
    };
    const Rectangle plot{card.x + 46.0f, card.y + 42.0f, card.width - 64.0f, 168.0f};
    float v_top = 100.0f;
    for (size_t g = 0; g < gears; ++g) v_top = std::max(v_top, speed_at(g, stats.redline_rpm));
    v_top *= 1.04f;
    for (int k = 0; k <= 4; ++k) {
        const float y = plot.y + plot.height * (1.0f - static_cast<float>(k) / 4.0f);
        DrawRectangle(static_cast<int>(plot.x), static_cast<int>(y), static_cast<int>(plot.width), 1, Color{44, 54, 76, 255});
        DrawText(TextFormat("%.1f", stats.redline_rpm * static_cast<float>(k) / 4000.0f), static_cast<int>(card.x + 16), static_cast<int>(y - 7), 13, Color{140, 154, 182, 255});
    }
    for (size_t g = 0; g < gears; ++g) {
        const float v1 = speed_at(g, stats.redline_rpm);
        const float v0 = (g == 0) ? 0.0f : speed_at(g - 1, stats.redline_rpm);
        const float rpm0 = (g == 0) ? 0.0f : std::min(stats.redline_rpm, stats.redline_rpm * v0 / std::max(1.0f, v1));
        const Vector2 p0{plot.x + plot.width * v0 / v_top, plot.y + plot.height * (1.0f - rpm0 / stats.redline_rpm)};
        const Vector2 p1{plot.x + plot.width * v1 / v_top, plot.y};
        const Color gc = ColorFromHSV(205.0f - 200.0f * static_cast<float>(g) / static_cast<float>(std::max<size_t>(1, gears - 1)), 0.72f, 1.0f);
        if (v1 > v0) {
            DrawLineEx(p0, p1, 3.0f, gc);
            if (g + 1 < gears) {
                const float v2 = speed_at(g + 1, stats.redline_rpm);
                DrawLineEx(p1, Vector2{p1.x, plot.y + plot.height * (1.0f - std::min(1.0f, v1 / std::max(1.0f, v2)))}, 1.4f, Color{130, 142, 168, 180});
            }
        }
        const float slot = plot.width / static_cast<float>(gears);
        DrawTextCentered(TextFormat("%zuª %.0f", g + 1, v1), plot.x + slot * (static_cast<float>(g) + 0.5f), plot.y + plot.height + 8.0f, 15, slot - 4.0f, gc);
    }
    DrawText("km/h", static_cast<int>(card.x + 14), static_cast<int>(plot.y + plot.height + 9), 13, Color{140, 154, 182, 255});
}

void UiScreens::DrawEngineMapCard(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, Rectangle card) const {
    const float boost = std::clamp(car.tuning.boost_target_bar, 0.0f, stats.max_boost_bar);
    const bool nitro = car.nos_id != "nos_none";
    const float missing = db.KnockExcess(car, boost, nitro, 22.0f, 100.0f);
    const float octane = db.FuelOf(car).octane;

    DrawTextFit(TextFormat("%.0f CV às %.0f RPM", stats.peak_hp, stats.peak_hp_rpm), card.x + 16.0f, card.y + 10.0f, 22, 320.0f, RAYWHITE);
    DrawTextFit(TextFormat("%.0f Nm às %.0f RPM", stats.peak_torque_nm, stats.peak_torque_rpm), card.x + 340.0f, card.y + 13.0f, 18, 250.0f, Color{96, 220, 255, 255});

    if (stats.diesel) {
        // No octane here: what counts is how much of the fuel finds no air
        const Rectangle r{card.x + 18.0f, card.y + 84.0f, card.width - 36.0f, 24.0f};
        DrawTextFit("Fumo: gasóleo a mais para o ar que entra", r.x, r.y - 32.0f, 16, r.width, Color{186, 200, 226, 255});
        DrawRectangleGradientH(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(r.height), Color{176, 186, 204, 255}, Color{16, 16, 18, 255});
        DrawRectangleLinesEx(r, 1.0f, Color{120, 132, 158, 255});
        const float at = r.x + r.width * std::clamp(stats.smoke, 0.0f, 1.0f);
        DrawRectangleRec(Rectangle{at - 3.0f, r.y - 6.0f, 6.0f, r.height + 12.0f}, Color{250, 210, 55, 255});
        const char* const words = stats.smoke > 0.70f ? "Nuvem preta até o turbo encher, e um rasto daí em diante." : stats.smoke > 0.35f ? "Fumo no arranque e a cada mudança." : stats.smoke > 0.12f ? "Um bafo cinzento ao acelerar a fundo." : "Limpo: quase não se vê fumo.";
        DrawTextFit(words, r.x, r.y + 42.0f, 17, r.width, RAYWHITE);
        DrawTextFit(stats.smoke > 0.60f ? "Todo esse gasóleo aquece o motor: vigia a temperatura nas corridas longas." : "Ainda aceita mais gasóleo, com uma ECU programável.", r.x, r.y + 68.0f, 16, r.width, Color{186, 200, 226, 255});
        return;
    }

    // Octane that the map asks for, on a scale where the colours follow the fuel in the tank
    const Rectangle bar{card.x + 18.0f, card.y + 84.0f, card.width - 36.0f, 24.0f};
    const float lo = 84.0f;
    const float hi = 122.0f;
    auto x_of = [&](float o) { return bar.x + bar.width * std::clamp((o - lo) / (hi - lo), 0.0f, 1.0f); };
    DrawTextFit("Detonação: octanas que este mapa pede e as que tens", bar.x, bar.y - 32.0f, 16, bar.width, Color{186, 200, 226, 255});
    DrawRectangleRec(Rectangle{bar.x, bar.y, x_of(octane - 2.0f) - bar.x, bar.height}, Color{34, 128, 74, 255});
    DrawRectangleRec(Rectangle{x_of(octane - 2.0f), bar.y, x_of(octane) - x_of(octane - 2.0f), bar.height}, Color{196, 150, 32, 255});
    DrawRectangleRec(Rectangle{x_of(octane), bar.y, bar.x + bar.width - x_of(octane), bar.height}, Color{146, 36, 36, 255});
    const float mark = x_of(octane + missing);
    DrawRectangleRec(Rectangle{mark - 3.0f, bar.y - 6.0f, 6.0f, bar.height + 12.0f}, RAYWHITE);
    DrawTextCentered(TextFormat("pede %.0f", octane + missing), std::clamp(mark, bar.x + 44.0f, bar.x + bar.width - 44.0f), bar.y + 32.0f, 16, 120.0f, RAYWHITE);
    const char* verdict = missing > 3.0f   ? "PERIGO: o motor vai detonar e pode partir em poucas corridas."
                          : missing > 0.0f ? "A detonar ao de leve: perde cavalos e fica mais perto de partir."
                          : missing > -2.0f ? "No limite. Num dia de calor pode começar a detonar."
                                            : "Seguro: há folga para mais ignição ou mais pressão.";
    DrawTextFit(verdict, bar.x, bar.y + 58.0f, 17, bar.width, missing > 0.0f ? Color{255, 122, 96, 255} : (missing > -2.0f ? Color{255, 206, 84, 255} : Color{104, 240, 140, 255}));
    const std::string safe = SafeFuel(db, car, 22.0f);
    if (missing > 0.0f && !safe.empty() && safe != car.tuning.fuel_id) {
        DrawTextFit("Com " + db.FindFuel(safe)->name + " este mapa já é seguro.", bar.x, bar.y + 84.0f, 16, bar.width, Color{186, 200, 226, 255});
    } else if (nitro) {
        DrawTextFit("Conta já com o nitro, que também pede octanas.", bar.x, bar.y + 84.0f, 16, bar.width, Color{186, 200, 226, 255});
    }
}

void UiScreens::DrawChassisCard(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, Rectangle card) const {
    const CarDef* cdef = db.FindCar(car.car_id);
    if (cdef == nullptr) return;
    const VehicleSetup setup = VehicleSetup::Build(db, car, stats);
    const std::string& drive = car.Drive(*cdef);
    const float front = setup.front_share * 100.0f;
    DrawTextFit(TextFormat("Tração %s   |   %.0f kg   |   peso %.0f%% à frente e %.0f%% atrás", drive.c_str(), setup.mass, front, 100.0f - front), card.x + 16.0f, card.y + 12.0f, 17, card.width - 32.0f,
                Color{250, 210, 55, 255});

    // How the weight moves in the first second and a half of a launch
    const Rectangle plot{card.x + 18.0f, card.y + 62.0f, card.width - 36.0f, 118.0f};
    DrawTextFit("Peso nas rodas motrizes durante o arranque", plot.x, plot.y - 24.0f, 16, plot.width, Color{186, 200, 226, 255});
    DrawRectangleRec(plot, Color{16, 22, 34, 255});
    const float pull = 7.0f;
    const float settled = pull * setup.cg_over_wb * setup.transfer_gain / 9.81f;
    const float still = drive == "FWD" ? setup.front_share : (drive == "AWD" ? 1.0f : 1.0f - setup.front_share);
    const float sign = drive == "FWD" ? -1.0f : (drive == "AWD" ? 0.0f : 1.0f);
    float a = 0.0f;
    float rate = 0.0f;
    float peak = 0.0f;
    float when = 0.0f;
    Vector2 last{plot.x, 0.0f};
    auto y_of = [&](float share) { return plot.y + plot.height * (1.0f - std::clamp((share - 0.30f) / 0.75f, 0.0f, 1.0f)); };
    last.y = y_of(still);
    for (int i = 1; i <= 180; ++i) {
        for (int k = 0; k < 4; ++k) {
            const float h = 1.5f / 720.0f;
            rate += (setup.body_rate * setup.body_rate * (pull - a) - 2.0f * setup.body_damping * setup.body_rate * rate) * h;
            a += rate * h;
        }
        if (a / pull > peak) peak = a / pull;
        if (when == 0.0f && a > pull * 0.9f) when = static_cast<float>(i) * 1.5f / 180.0f;
        const Vector2 p{plot.x + plot.width * static_cast<float>(i) / 180.0f, y_of(still + sign * settled * a / pull)};
        DrawLineEx(last, p, 3.0f, Color{96, 226, 255, 255});
        last = p;
    }
    DrawTextFit(TextFormat("%.0f%%", still * 100.0f), plot.x + 6.0f, y_of(still) + (sign < 0.0f ? -20.0f : 5.0f), 14, 60.0f, Color{160, 176, 206, 255});
    const char* verdict = drive == "AWD" ? "As quatro rodas puxam: a suspensão conta menos do que os pneus e o autoblocante."
                          : peak > 1.16f ? "Salta depois do arranque: prende mais o amortecedor de trás."
                          : when > 0.24f ? "O peso demora a chegar: solta os amortecedores ou endurece as molas."
                                         : "O peso muda depressa e sem saltos.";
    DrawTextFit(verdict, plot.x, plot.y + plot.height + 10.0f, 17, plot.width, (peak > 1.16f || when > 0.24f) && drive != "AWD" ? Color{255, 206, 84, 255} : Color{104, 240, 140, 255});
    DrawTextFit(TextFormat("Pneus: %.2f  |  Diff: +%.1f%%  |  Downforce @250: %+.0f kgf (FR %+.0f / TR %+.0f)",
                           stats.base_tire_grip, stats.diff_gain * 100.0f, setup.DownforceKgAt250(), setup.FrontDownforceKgAt250(), setup.RearDownforceKgAt250()),
                plot.x, plot.y + plot.height + 36.0f, 15, plot.width, Color{186, 200, 226, 255});
}

}  // namespace drag
