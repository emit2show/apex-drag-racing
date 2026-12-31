#include "app.h"
#include "ota_updater.h"
#include "video.h"
#include "../physics/car_news.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>
#include <utility>

namespace drag {

namespace {

enum class TourStage : int {
    GARAGE = 0,
    GOTO_DEALER,
    DEALER,
    GOTO_MECH,
    MECH,
    GOTO_VISUAL,
    VISUAL,
    GOTO_TUNING,
    TUNING,
    GOTO_DYNO,
    DYNO,
    GOTO_CAREER,
    CAREER,
    RACE,
    RESULTS,
    SCRIPT,
    CATALOG,
    DONE
};

OwnedCar BuildShowcaseCar(const GameDatabase& db, const std::string& car_id, int uid, int style_seed,
                          RGBAColor paint, PaintFinish finish, bool neon) {
    const CarDef* def = db.FindCar(car_id);
    if (def == nullptr) def = &db.Cars().front();
    OwnedCar car = db.CreateStockOwnedCar(*def, uid);

    car.intake_id = "intake_s3";
    car.exhaust_id = "exhaust_s3";
    car.camshaft_id = "cam_s2";
    car.internals_id = "internals_s3";
    car.ecu_id = "ecu_s3";
    car.weight_id = "weight_s2";
    car.clutch_id = "clutch_s3";
    car.tires_id = "tires_s4";
    car.fi_id = "fi_single_pro";
    car.nos_id = "nos_100";
    car.tuning.launch_control_rpm = 7200.0f;

    car.front_bumper_style = (style_seed + 3) % 10;
    car.rear_bumper_style = (style_seed + 2) % 10;
    car.side_skirt_style = (style_seed + 4) % 10;
    car.hood_style = (style_seed + 1) % 10;
    car.spoiler_style = (style_seed + 6) % 10;
    car.bodykit_preset = style_seed == 1 ? 4 : 5;
    car.headlights_style = (style_seed + 2) % 10;
    car.taillights_style = (style_seed + 5) % 10;
    car.rims_style = 10 + (style_seed * 37 + 58) % 100;
    car.exhaust_visual_style = (style_seed + 3) % 10;
    car.interior_style = (style_seed + 8) % 10;
    car.rim_size_inch = std::min(19, def->chassis.MaxRim());
    car.tire_profile = def->chassis.MinProfile(car.rim_size_inch) * 0.4f + def->chassis.MaxProfile(car.rim_size_inch) * 0.6f;
    car.rim_color = RGBAColor{30, 32, 36, 255};
    car.paint_color = paint;
    car.paint_finish = finish;
    car.window_tint = 0.75f;
    car.neon_enabled = neon;
    car.neon_color = RGBAColor{0, 220, 255, 230};

    VinylLayer stripe;
    stripe.shape = "twin";
    stripe.pos_x = 0.50f;
    stripe.pos_y = 0.45f;
    stripe.scale_x = 0.80f;
    stripe.scale_y = 0.10f;
    stripe.color = RGBAColor{245, 245, 250, 220};
    car.vinyls.push_back(stripe);

    VinylLayer number;
    number.shape = "numberdisc";
    number.pos_x = 0.55f;
    number.pos_y = 0.50f;
    number.scale_x = 0.16f;
    number.scale_y = 0.30f;
    number.color = RGBAColor{20, 20, 24, 235};
    car.vinyls.push_back(number);
    return car;
}

// The rest of the tour is a list of presses on the gamepad and pictures to take. One letter is one press:
// A B X Y, U D L R on the d-pad, l r shoulders, z Z triggers, P pause, + and -; "." waits, "~" waits for the end of the race, "@" goes to a tile of the
// menus and opens it, "w20" waits twenty presses, "s" starts and ends a stroke, "&" waits for the line, "%" waits for slow motion, "^" for its end, and anything longer is a picture
constexpr const char* kScript[] = {
    ".", "Y", "%", "27a_repeticao_arranque.png", "^", "%", "w6", "27b_repeticao_meta.png", "B", ".", "A", "Z", "Z", ".", "08b_carreira_milha.png", "Y", ".", "08e_carreira_classes.png", "r", "r", "r", ".", ".", ".", ".", "08f_classe_b.png", "l", "l", "l", "A", ".", "01c_garagem_classe.png", "B", "Y", "B",
    // The four pages of the main menu
    ".", "01g_menu_corrida.png", "l", "l", ".", ".", "01h_menu_comprar.png", "l", ".", ".", "01i_menu_opcoes.png",
    // Test drive from the dealership, and another gauge from the pause menu
    "@MY_CARS", ".", "01b_garagem.png", "R", "+", ".", "01d_vender.png", "R", "A", ".", "B", "@DEALER", "r", "r", "r", "D", "D", "D", "D", ".", "02e_versao.png", "R", ".", "02f_diesel.png", "l", "l", "l", "D", "D", "X", "X", "X", ".", "02d_classe.png", "X", "X", "X", "X", "D", "D", "Y", ".", "02b_testar.png", "D", "A",
    ".", ".", ".", ".", ".", ".", "02c_teste.png", "P", ".", "D", "D", "10c_pausa_teste.png", "A", ".", ".", "18_velocimetro.png", "R", "R", ".", ".", "18b_velocimetro.png", "A", ".", "D", "D", "D", "D", "A", ".", "B",
    // The shop: categories, places and parts
    "@UPGRADES", ".", "03_melhorias.png", "@MECH", ".", "03a_loja.png", "A", ".", "03b_motor.png", "A", "L", ".", "03c_admissao.png", "l", ".", "03d_nitro.png", "l", "l", "l", "l", "l", ".", "03d_cilindrada.png", "l", "l", ".", "03d_agua.png", "l", "l", ".", "03d_coletor.png", "l", ".", "03e_turbos.png",
    "B", "D", "D", "D", ".", "03e_motor_fim.png", "r", ".", "03f_plataforma.png", "R", "R", "A", "R", "R", ".", "03f_barras.png", "B",
    "r", ".", "03g_transmissao.png", "R", "R", "A", "R", "R", ".", "03g_comando.png", "B", "R", "A", "R", "R", "R", ".", "03g_carretos.png", "B", "L", "L", "A", "D", "D", ".", "03h_caixas.png", "B", "r", "A", "R", ".", "03i_pneus.png", "B", "r", ".", "03j_conversao.png", "R", "A", "R", ".", "03k_aspiracao.png", "r", "R", ".", "03l_tracao.png",
    // Engine swap: the parts of the old engine must not follow
    "r", ".", "03m_motores.png", "R", "R", "R", "R", "R", ".", "03n_motores_v8.png", "L", "L", "L", "L", "L", "Y", ".", "03n2_motores_diesel.png", "Y", "X", ".", "03o_motores_vtec.png", "A", ".", "03p_aviso_motor.png", "A", ".", "03q_motor_novo.png", "-", ".", "03r_orcamento.png", "B", "+", "B", "B", "B",
    // The build made by the game, seen and thrown away
    ".", "@AUTO_UPGRADE", ".", "03s_automatica.png", "R", "R", "A", ".", ".", "03t_a_escolher.png", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", "03u_escolhidas.png", "B", ".", "03v_loja_nova.png", "-", "L", "A", ".",
    "@AUTO_UPGRADE", "L", "L", "A", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", ".", "03w_descer.png", "-", "L", "A", ".", "B",
    // Paint, vinyls and wheels
    "@PAINT", ".", "04c_pintura.png", "3", ".", "04c2_zoom.png", "3", "3", "l", ".", "L", ".", "R", ".", ".", "04b0_kit.png", "D", "D", "D", "D", "D", "A", ".", "R", "R", "D", "R", ".", "04b_ailerons.png", "X", "X", "Y", ".", "04b2_peca_comando.png", "r", ".", "X", ".", "X", "l", ".", "04b3_mascara_comando.png", "Y", "Y", "A", ".", "Y", "X", "X", "X", "X", "X", "X", "B", "r", ".", "D", "A", ".", "04d_cores.png", "r", ".", "04e_rgb.png", "l", "R", "D", ".", "A",
    "r", ".", "04f_camadas.png", "+", ".", "04n_pinturas.png", "l", ".", "04q_minhas.png", "l", ".", "04p3_pack_neon.png", "l", ".", "04p2_pack_rua.png", "r", "r", "A", ".", "04r_guardada.png", "r", ".", "R", ".", "04o_pinturas.png", "r", "r", "D", "D", "D", ".", "04p_pinturas.png", "B", ".", "D", ".", "04g_camada.png", "U", "A", ".", "04h_catalogo.png", "r", "r", "D", "R", ".", "04i_catalogo.png", "A", ".", "R", "R", ".", "04j_colocar.png", "3", ".", "04j5_zoom.png", "3", "3", ".", "-", ".", "04j2_cantos.png", "X", ".", "04j3_triangulo.png", "l", "D", "D", "D", "/", "/", "/", "/", "/", "/", "/", "/", ".", "04j4_inclinado.png", "-", ".",
    "Y", ".", "04k_cor_vinil.png", "R", "A", "X", "A", ".", "04l_camadas.png", "U", "U", "U", "U", "U", "U", "A", ".", "r", "r", "r", "r", "r", ".", "04s_autocolantes.png", "X", ".", "04t_borracha.png", "A", ".", "04u_camadas.png",
    // Painted by hand, with the stick and the triggers
    "U", "U", "U", "U", "U", "U", "U", "U", "R", "A", ".", ".", "s", "w24", "s", ".", "D", "D", "X", "R", "A", "s", "w9", "s", ".", "04u2_a_mao.png", "3", ".", "/", "/", "/", "/", "/", "/", "/", "/", ".", "04u5_zoom.png", "3", "3", ".", "Y", ".", "04u3_desfeito.png", "A", ".", "04u4_camada.png", "Y", ".", "U", "L", "D",
    "D", "R", ".", "D", "A", ".", "04v_escolher.png", "X", ".", "U", "U", "A", ".", "+", ".", "-", "X", "X", "X", ".", "A", ".", "04w_borracha_grupo.png", "A", ".", "04x_camadas.png", "D", "R", ".", "04y_grupo.png", "A", ".", "X", ".", "04z_mexer_grupo.png", "A", ".", "r", ".", "04m_rodas.png", "r", ".", "R", "R", "R", "R", "R", "R", "R", "R", "R", "R", ".", "04n2_rebaixar.png", "B", ".",
    // Keep the setup of this car and look at its price again
    "@SETUPS", ".", "A", "D", ".", "20_setups.png", "A", ".", "20b_aplicar_setup.png", "B", "B",
    // Tuning: every tab, then the automatic one
    "@UPGRADES", "@TUNING", "r", ".", "D", "D", ".", ".", ".", "06c_motor.png", "r", "D", "D", "D", "D", "D", ".", "06d_chassis.png", "r", ".", "06b_luzes.png", "r", "Y", ".", ".", ".", ".", ".", "06e_automatica.png", "B", "B",
    // Challenges: the class, other cars, a run given up, and the one of the day
    "@CHALLENGE", ".", "24_desafio.png", "R", "R", "R", "D", "Y", ".", "24b_desafio.png", "A", ".", ".", ".", ".", "24c_desafio_pista.png", "P", ".", "D", "D", "D", "A", ".", "B", "@DAILY", ".", "24d_desafio_dia.png", "A", "~", ".", ".", ".", ".", "24e_desafio_resultado.png", "A", ".", "B",
    // Handicap race
    "@FREE_RUN", ".", "07b_treino.png",
    // The guided race, then a ghost to run against
    "+", "w12", "28a_guiada_pneus.png", "^", "%", "28b_guiada_verde.png", "^", "%", "28c_guiada_mudar.png", "~", ".", "A", ".", "@FREE_RUN", "A", "~", ".", "26a_fantasma_novo.png", "X", "w110", "26b_fantasma.png", "~", ".", "26c_fantasma_fim.png",
    "Y", "%", "26d_repeticao.png", "B", ".", "A", ".", "@UPGRADES", "@TUNING", "R", "R", "D", "R", "B", "B", "@FREE_RUN", ".", "26e_treino_fantasma.png", "-", ".", "26f_carro_do_fantasma.png", "R", "A", ".", "26g_montado.png", "B", ".",
    // The strip without an end, and a build that costs nothing
    "@FREE_RUN", "U", ".", "26h_sem_fim.png", "A", "w190", "26i_sem_fim_pista.png", "w150", "-", "~", ".", "26j_velocidades.png", "A", ".",
    "w2", "@DEALER", "w70", "41a_concessionario.png", "+", "w70", "41b_simulador.png", "A", ".", "A", "R", "R", "A", "R", "R", "R", ".", "41c_simulador_loja.png", "A", ".", "41d_simulador_peca.png", "B", "B", "B", "w70", "41e_simulador.png", "D", "D", "A", "w70", "41f_simulador_afinar.png", "B", ".",
    "U", "U", "D", "D", "D", "D", "A", "w70", "41g_simulador_pista.png", "B", ".", "B", "w70", "41h_volta.png", "B", ".",
    "@HANDICAP", "R", "R", ".", "07c_handicap.png", "A", ".", ".", ".", ".", "07d_handicap_pista.png", "P", ".", "D", "D", "D", "A", ".", "B",
    // Help
    "@ADVICE", ".", "07e_ajuda_carro.png", "r", ".", "07f_ajuda.png", "r", "r", ".", "07g_ajuda.png", "l", "l", "r", "r", "r", "r", ".", "07h_ajuda.png", "B",
    // A round of a tournament, with the graph of the run
    "@CUP", "w6", "30a_torneio.png", "R", "L", "A", "~", ".", "30b_torneio_folha.png", "r", ".", "30c_torneio_grafico.png", "l", "Y", "%", "30e_repeticao_roda.png", "^", "%", "w9", "30f_repeticao_meta.png", "B", ".", "A", ".", ".", "30d_torneio_quadro.png", "B", ".", ".",
    // The night races, for money
    "@STREET", "w6", "31a_clandestinas.png", "D", "D", "D", "R", "R", "R", "R", ".", "31b_carro_contra_carro.png", "L", "L", "L", "U", "U", "U", "A", "~", ".", "31c_clandestinas_folha.png", "A", ".", "B", ".", ".",
    // From a rolling start
    "@ROLL", "w6", "32f_bosses.png", "l", ".", "32g_bosses.png", "l", "l", "D", "D", "D", ".", "32h_bosses.png", "r", "r", "r", "A", "w22", "32i_boss_pista.png", "~", ".", "32j_boss_folha.png", "A", ".", "X", "w6", "32a_lancado.png", "R", ".", "A", "w22", "32b_buzinas.png", "w36", "32c_lancado.png", "&", "w9", "32d_paraquedas.png", "~", ".", "32e_lancado_folha.png", "A", ".", "B", ".", ".",
    "@USED_CARS", "w6", "33a_usados.png", "D", ".", "A", ".", "33b_comprado.png", "U", "U", ".", "33c_estragado.png", "A", ".", ".", "33d_na_oficina.png", "B", ".", ".", "@MY_CARS", "D", "D", "D", ".", "33e_garagem_oficina.png", "B", ".", ".", "@CHALLENGE", "w5", "A", "~", ".", "33f_folha_oficina.png", "B", ".", "B", ".", ".",
    "@RECORDS", "w6", "34a_trofeus.png", "r", ".", "34b_recordes.png", "r", ".", "A", "R", "A", "D", "A", ".", "34c_codigos.png", "B", "B", "B", "B", ".", ".",
    "@PHOTO", "w9", "35a_foto_parado.png", "D", "D", "D", "R", "w9", "35b_foto_burnout.png", "R", "w9", "35c_foto_arranque.png", "R", "R", "w9", "35d_foto_nitro.png", "Y", ".", "35e_foto_sem_menus.png", "Y", ".", "A", ".", ".", "35f_foto_guardada.png", "B", ".", ".",
    // The options, the buttons of the touch screen, and into the beams by hand
    "@HUD", "w6", "37a_velocimetro.png", "l", "l", "l", ".", "R", "R", "D", "R", "R", "R", "D", "R", "R", ".", "37b_cores.png", "X", ".", "37c_posicao.png", "r", ".", "37d_luzes.png", "R", "R", "U", "U", "U", "U", "U", "U", "Z", "z", ".", "37e_luzes.png", "r", ".", "37f_vtec.png", "-", "l", "-", "A", ".", "D", "L", "L", "U", "L", "L", "L", "U", "L", "L", "r", "r", "r", "A", ".",
    "@SETTINGS", "w6", "36a_definicoes.png", "A", ".", "36v_video.png", "B", ".", "D", "A", ".", "36a2_audio.png", "D", "D", "R", "R", "X", "w60", "36a3_audio.png", "B", ".", "D", "D", "D", "D", "A", "D", "D", "L", "L", "A", ".", "36b_botoes.png", "-", ".", "36b_botoes_polegares.png", "-", ".", "36b_botoes_cima.png", "-", "A", ".", "B", ".", ".", "@FREE_RUN", "X", "A", "w5", "36c_alinhar.png", "~", ".", "36d_folha.png", "A", ".", ".",
    // Leaving before the green: back to the line three times and out at the fourth, practice where it may go on, and two players
    "w4", "@CHALLENGE", ".", "A", "f", "#", "w14", "43a_falsa_partida.png", "A", "w12", "43b_outra_vez.png", "#", "w14", "A", "#", "w14", "43c_ultima.png", "A", "~", ".", "43d_desqualificado.png", "f", "B", ".", "B", ".", ".",
    "@FREE_RUN", "A", "f", "#", "w14", "43e_treino.png", "D", "A", "f", "~", ".", "43f_treino_folha.png", "A", ".", ".",
    "@VERSUS", "w9", "+", "f", "#", "w14", "43g_dois.png", "A", "w12", "43h_dois_linha.png", "#", "w14", "D", "A", "f", "~", "w30", "43i_dois_resultado.png", "D", "A", ".", "B", ".",
    // Saved games, and out through the menu
    // Two players: another car for each one, a child in the second lane, and a race to the end
    "@VERSUS", "w9", "39a_dois.png", "A", "D", "R", "A", "U", "U", "A", ".", "39b_dois_kid.png", "+", "w20", "39c_dois_aquecer.png", "w46", "39d_dois_luzes.png", "w30", "39e_dois_corrida.png", "P", ".", "39f_dois_pausa.png", "A", "~", "w30",
    "39g_dois_resultado.png", "D", "A", ".", "39h_dois_mudar.png", "B", ".",
    // Online: a name, a code, the lobby with a friend, the race and what happens when the friend goes away
    "w7", "@ONLINE", ".", "40a_nome.png", "D", "R", "R", "A", "A", ".", "+", ".", "40b_online.png", "D", "D", "A", ".", "40c_escrever.png", "B", ".", "L", "U", "U", "U", "L", "A", "w20", "40d_codigo.png", "j", "?", "w15", "40e_lobby.png", "Y", ".", "40l_garagem.png", "R", "A", "w30", "40e2_lobby.png", "X", ".", "40m_mecanica.png", "B", ".", "-", ".", "40n_afinacao.png", "B", "w20", "40o_lobby.png", "+", "w9", "40e3_portao.png", "w8", "40e4_luz.png", "w14", "40e5_carros.png", "!", "w10", "40f_aquecer.png", "w40", "40g_pista.png",
    "P", ".", "40h_menu.png", "A", "~", "w30", "40i_resultado.png", "A", ".", "40j_lobby.png", "+", "!", "f", "#", "w14", "43j_online.png", "A", "f", "J", "w12", "43k_online_linha.png", "#", "w14", "43l_online_espera.png", "J", "~", "w30", "43m_online_resultado.png", "A", ".",
    "+", "!", "J", "#", "w14", "J", "~", "w30", "43n_online_ele_desistiu.png", "A", ".", "+", "!", "f", "#", "w14", "D", "A", "f", "w30", "43o_online_desisti.png", "A", ".", "q", "w20", "40k_saiu.png", "A", ".", "B", ".",
    "@SYNC", ".", "38a_passar.png", "A", ".", ".", "38b_codigo.png", "B", ".", "R", "A", ".", "A", "R", "A", "D", "A", ".", "38c_escrever.png", "B", ".", "B", ".", "@SAVES", ".", ".", "19_jogos.png", "D", "A", ".", "19b_jogo_novo.png", "A", ".", ".", "28d_oferta.png", "B", ".", "@SAVES", ".", "U", "A", ".", "@QUIT", "."};

MenuAction TileNamed(const std::string& name) {
    static const std::pair<const char*, MenuAction> names[] = {
        {"@MY_CARS", MenuAction::MY_CARS}, {"@DEALER", MenuAction::DEALER}, {"@UPGRADES", MenuAction::UPGRADES}, {"@MECH", MenuAction::MECH}, {"@AUTO_UPGRADE", MenuAction::AUTO_UPGRADE},
        {"@PAINT", MenuAction::PAINT}, {"@SETUPS", MenuAction::SETUPS}, {"@TUNING", MenuAction::TUNING}, {"@CHALLENGE", MenuAction::CHALLENGE}, {"@DAILY", MenuAction::DAILY},
        {"@FREE_RUN", MenuAction::FREE_RUN}, {"@HANDICAP", MenuAction::HANDICAP}, {"@ADVICE", MenuAction::ADVICE}, {"@SAVES", MenuAction::SAVES}, {"@SYNC", MenuAction::SYNC}, {"@VERSUS", MenuAction::VERSUS}, {"@ONLINE", MenuAction::ONLINE}, {"@CUP", MenuAction::CUP}, {"@STREET", MenuAction::STREET}, {"@ROLL", MenuAction::ROLL}, {"@USED_CARS", MenuAction::USED_CARS},
        {"@RECORDS", MenuAction::RECORDS}, {"@PHOTO", MenuAction::PHOTO}, {"@SETTINGS", MenuAction::SETTINGS}, {"@HUD", MenuAction::HUD}, {"@QUIT", MenuAction::QUIT}};
    for (const auto& [key, action] : names) {
        if (name == key) return action;
    }
    return MenuAction::NONE;
}

const char* PressScripted(InputState& in, const char* step) {
    if (step[1] != '\0') return step;
    switch (step[0]) {
        case 'A': in.confirm = true; break;
        case 'B': in.cancel = true; break;
        case 'X': in.x_pressed = in.special_action = true; break;
        case 'Y': in.y_pressed = in.special_action = true; break;
        case 'U': in.nav_up = true; break;
        case 'D': in.nav_down = true; break;
        case 'L': in.nav_left = true; break;
        case 'R': in.nav_right = true; break;
        case 'l': in.tab_prev = true; break;
        case 'r': in.tab_next = true; break;
        case 'z': in.subtab_prev = true; break;
        case 'Z': in.subtab_next = true; break;
        case 'P': in.pause_pressed = true; break;
        case '+': in.plus_pressed = true; break;
        case '-': in.minus_pressed = true; break;
        case '/': in.right_stick.x = 1.0f; break;
        case '3': in.zoom_pressed = true; break;
        default: break;
    }
    return nullptr;
}

// Somebody on the other end of an online race: gets ready when we do, and drives a car of their own
class FarFriend {
public:
    void Join(const std::string& code) { net_.Join(code, "", OtaUpdater::kAppVersion, {"RUI", "Switch"}); }
    void Leave() { net_.Stop(); }
    void Jump(bool on) { jumps_ = on; }

    void Update(const GameDatabase& db, const OwnedCar& car, bool they_are_ready) {
        net_.Update();
        if (net_.Now() != NetRace::Phase::LOBBY) return;
        net_.ShowCar(SaveManager::CarText(car));
        if (net_.RaceNumber() == race_) {
            if (net_.Ready() != they_are_ready) net_.SetReady(they_are_ready);
        } else if (net_.OtherCarNumber() > 0) {
            race_ = net_.RaceNumber();
            OwnedCar theirs;
            if (!SaveManager::ReadCarText(db, net_.OtherCar(), theirs)) return;
            RaceRules rules;
            rules.versus = rules.remote_rival = true;
            rules.conditions = db.RollConditions(net_.Chosen().day);
            session_.Initialize(db, car, &theirs, 0.9f, kDistances[net_.Chosen().distance].meters, rules);
            session_.ForceStagePlayer();
        }
        if (race_ == 0) return;
        if (net_.HearRetry()) session_.Restage();
        // After a false start of his own he thinks for a while and tries again, but only the first time
        thinks_ = session_.FalseStartStands() && session_.JumpedStart(0) ? thinks_ + 1 : 0;
        if (thinks_ > 200 && !tried_) {
            tried_ = true;
            net_.Retry();
            session_.Restage();
        } else if (thinks_ > 200) {
            net_.SayOut();
            session_.Disqualify(true, false);
        }
        std::string news;
        VehicleSimState st;
        float clock = 0.0f;
        if (net_.HearWhere(news) && ReadCar(news, st, clock)) session_.HearRival(st, clock);
        if (session_.Player().staged && !session_.Restaging()) net_.SayStaged();
        float seconds = 0.0f;
        if (session_.Phase() < RacePhase::TREE_COUNTDOWN && net_.TreeIn(seconds)) session_.CallTree(seconds);
        net_.SayWhere(PackCar(session_.Player(), session_.SinceGreen()));
    }
    void Drive(const GameDatabase& db) {
        if (race_ == 0) return;
        VehicleControlInput foot;
        foot.throttle = 1.0f;
        foot.clutch = session_.Phase() == RacePhase::TREE_COUNTDOWN && !(jumps_ && session_.SharedLights() >= 3) ? 1.0f : 0.0f;
        foot.shift_up = session_.Player().rpm > session_.Player().best_shift_rpm;
        session_.StepVersus(db, foot, VehicleControlInput{});
    }

private:
    NetRace net_;
    DragRaceSession session_;
    int race_ = 0;
    bool jumps_ = false;
    int thinks_ = 0;
    bool tried_ = false;
};

bool CheckEngineSwap(const OwnedCar& car) {
    const auto old_kit = car.engine_kits.find("eng_rb26dett");
    const bool ok = car.engine_id != "eng_rb26dett" && car.intake_id == "intake_stock" && car.fi_id == "fi_stock" && old_kit != car.engine_kits.end() &&
                    old_kit->second.intake_id == "intake_s3" && car.vinyls.size() >= 3;
    if (!ok) {
        TraceLog(LOG_ERROR, "FAILED: motor %s, admissao %s, %d vinis", car.engine_id.c_str(), car.intake_id.c_str(), static_cast<int>(car.vinyls.size()));
    }
    return ok;
}

bool ExportFrame(const std::string& dir, const char* name) {
    Image img = LoadImageFromScreen();
    std::string path = dir + "/" + name;
    bool ok = ExportImage(img, path.c_str());
    UnloadImage(img);
    std::printf("[TOUR] %s %s\n", ok ? "Saved" : "FAILED", path.c_str());
    return ok;
}

}  // namespace

int DragRacingApp::RunSceneryShots(const std::string& out_dir) {
    MakeDirectory(out_dir.c_str());
    const OwnedCar mine = BuildShowcaseCar(db_, "car_001_r34", 1, 1, RGBAColor{24, 92, 235, 255}, PaintFinish::PEARL, false);
    const CarDef* other = db_.FindCar("car_021_charger_69");
    const OwnedCar theirs = db_.CreateStockOwnedCar(other != nullptr ? *other : db_.Cars().front(), 2);

    std::vector<RaceConditions> days;
    auto add = [&](const TrackPlace& p, Weather weather, Hour hour) {
        RaceConditions c;
        c.place = p.name;
        c.where = p.where;
        c.scene = p.id;
        c.weather = weather;
        c.hour = hour;
        days.push_back(c);
    };
    for (size_t i = 0; i < db_.Places().size(); ++i) add(db_.Places()[i], Weather::CLEAR, static_cast<Hour>(i % 3));
    for (size_t i = 0; i < db_.Places().size(); ++i) {
        const TrackPlace& p = db_.Places()[i];
        for (size_t w = 1; w < p.weather.size(); ++w) {
            if (p.weather[w] > 0) add(p, static_cast<Weather>(w), static_cast<Hour>((i + w) % 3));
        }
    }

    constexpr float kFrame = 1.0f / 60.0f;
    for (const RaceConditions& day : days) {
        RaceRules rules;
        rules.conditions = day;
        rules.traction_help = true;
        race_session_.Initialize(db_, mine, &theirs, 0.8f, kQuarterMileM, rules);
        race_session_.ForceStagePlayer();
        particles_.Clear();
        for (int frame = 0; frame < 60 * 12; ++frame) {
            VehicleControlInput in;
            in.throttle = 1.0f;
            in.clutch = race_session_.Phase() == RacePhase::TREE_COUNTDOWN ? 1.0f : 0.0f;
            in.shift_up = race_session_.Player().rpm > race_session_.Player().best_shift_rpm && frame % 3 == 0;
            race_session_.StepFixed(db_, in);
            in.shift_up = false;
            race_session_.StepFixed(db_, in);
            const bool last = race_session_.Phase() == RacePhase::RACING && race_session_.RaceClockSec() > 4.0f;
            particles_.Update(kFrame);
            // Smoke and spray live for about a second: only what shows in the picture has to be drawn
            if (race_session_.Phase() != RacePhase::RACING || race_session_.RaceClockSec() < 3.0f) continue;
            car_renderer_.BeginFrame();
            BeginDrawing();
            track_renderer_.DrawDragStripScene(db_, race_session_, mine, &theirs, car_renderer_, particles_, kFrame, GetScreenWidth(), GetScreenHeight());
            race_session_.ClearEvents();
            EndDrawing();
            if (last) break;
        }
        ExportFrame(out_dir, TextFormat("%s_%d_%d.png", day.scene.c_str(), static_cast<int>(day.weather), static_cast<int>(day.hour)));
    }
    return 0;
}

int DragRacingApp::RunScreenshotTour(const std::string& out_dir, const std::string& from) {
    if (!initialized_) return 1;
    audio_.SetMasterVolume(0.0f);

    // Showcase garage: tuned & customized cars so the layered renderer is visible in the captures
    {
        PlayerSaveData fresh;
        save_mgr_.ResetToNewGame(fresh);
        UiScreens intro;
        intro.Initialize(db_, fresh);
        Video::Instance().Fit(false);
        bool quit = false;
        for (int f = 0; f < 6; ++f) {
            InputState idle;
            idle.using_gamepad = true;
            BeginDrawing();
            intro.UpdateAndDraw(db_, fresh, save_mgr_, idle, audio_, car_renderer_, track_renderer_, particles_, hud_renderer_,
                                race_session_, dyno_sim_, 1.0f / 60.0f, kScreenWidth, kScreenHeight, quit);
            EndDrawing();
        }
        ExportFrame(out_dir, "00_jogo_novo.png");

        TitleScreen title;
        title.Open();
        for (int f = 0; f < 170; ++f) {
            InputState idle;
            idle.using_gamepad = true;
            Video::Instance().Fit(true);
            BeginDrawing();
            title.Draw(idle, 1.0f / 60.0f);
            EndDrawing();
            if (f == 100) ExportFrame(out_dir, "00a_entrada.png");
        }
        ExportFrame(out_dir, "00b_entrada_verde.png");
    }

    save_.choosing_starter = false;
    save_.garage.clear();
    save_.garage.push_back(BuildShowcaseCar(db_, "car_001_r34", 1, 0, RGBAColor{28, 70, 190, 255}, PaintFinish::PEARL, true));
    save_.garage.push_back(BuildShowcaseCar(db_, "car_004_supra_mk4", 2, 3, RGBAColor{230, 120, 20, 255}, PaintFinish::METALLIC, false));
    save_.garage.push_back(BuildShowcaseCar(db_, "car_021_charger_69", 3, 5, RGBAColor{20, 20, 22, 255}, PaintFinish::MATTE, false));
    save_.next_uid = 4;
    save_.active_car_uid = 1;
    save_.last_career = "quarter";
    save_.money = 250000;
    save_.liveries = {"d01", "d02", "d05", "b10", "s201"};
    save_.defeated_rivals = {"roll_d01", "roll_d02", "roll_s201"};
    ui_.Initialize(db_, save_);

    float frame_dt = 1.0f / 60.0f;
    FarFriend far_friend;
    TourStage stage = TourStage::GARAGE;
    int stage_frames = 0;
    int frame = 0;
    int hud_shots = 0;
    int pause_frames = 0;
    bool quit_requested = false;
    bool launch_shot = false;
    bool line_shot = false;
    bool skipped = false;
    bool tree_shot = false;
    bool burnout_shot = false;

    auto next_stage = [&](TourStage s) {
        stage = s;
        stage_frames = 0;
    };

    // Goes through the real menus to a tile, on the main menu or in the workshop, and opens it
    auto goto_tile = [&](InputState& in, MenuAction tile, AppScreen hub, TourStage arrive_stage, AppScreen expected) {
        if (ui_.CurrentScreen() == expected && stage_frames > 2) {
            next_stage(arrive_stage);
            return;
        }
        if (frame % 2 != 0) return;
        if (ui_.CurrentScreen() == hub) ui_.SteerTo(tile, in);
        else if (ui_.CurrentScreen() == AppScreen::GARAGE_HUB) ui_.SteerTo(MenuAction::UPGRADES, in);
        else in.cancel = true;
    };
    size_t script_step = 0;
    int script_wait = 0;
    bool leaves_early = false, friend_jumps = false, by_hand = false;
    int tile_presses = 0;
    if (!from.empty()) {
        // Straight to a page of the script, to look at it again
        while (script_step < std::size(kScript) && from != kScript[script_step]) ++script_step;
        next_stage(TourStage::SCRIPT);
    }
    const bool only_sheets = from == "folhas";  // the sheets with every car, without the pages
    if (only_sheets) next_stage(TourStage::DONE);

    while (!WindowShouldClose() && !quit_requested && stage != TourStage::DONE && frame < 60 * 600) {
        InputState in;
        in.using_gamepad = true;
        const char* shot_name = nullptr;
        // Two clocks have to agree in an online race: that one runs at its real speed
        frame_dt = race_session_.Rules().remote_rival ? std::clamp(GetFrameTime(), 0.0001f, 0.10f) : 1.0f / 60.0f;
        if (!save_.garage.empty()) far_friend.Update(db_, save_.garage.back(), ui_.Online().Ready());

        switch (stage) {
            case TourStage::GARAGE:
                in.throttle = (stage_frames > 20) ? 0.65f : 0.0f;
                if (stage_frames == 70) shot_name = "01_garagem.png";
                if (stage_frames > 72) next_stage(TourStage::GOTO_DEALER);
                break;
            case TourStage::GOTO_DEALER:
                goto_tile(in, MenuAction::DEALER, AppScreen::GARAGE_HUB, TourStage::DEALER, AppScreen::DEALERSHIP);
                break;
            case TourStage::DEALER:
                if (stage_frames == 6 || stage_frames == 10 || stage_frames == 14) in.nav_down = true;
                if (stage_frames == 50) shot_name = "02_concessionario.png";
                if (stage_frames > 52) next_stage(TourStage::GOTO_MECH);
                break;
            case TourStage::GOTO_MECH:
                goto_tile(in, MenuAction::MECH, AppScreen::UPGRADES_HUB, TourStage::MECH, AppScreen::MECH_UPGRADES);
                break;
            case TourStage::MECH:
                if (stage_frames > 10) next_stage(TourStage::GOTO_VISUAL);
                break;
            case TourStage::GOTO_VISUAL:
                goto_tile(in, MenuAction::BODYKITS, AppScreen::UPGRADES_HUB, TourStage::VISUAL, AppScreen::VISUAL_SHOP);
                break;
            case TourStage::VISUAL:
                if (stage_frames == 40) shot_name = "04_oficina_visual.png";
                if (stage_frames >= 42 && stage_frames < 58 && stage_frames % 2 == 0) in.nav_down = true;
                if (stage_frames == 60 || stage_frames == 160) in.confirm = true;
                if (stage_frames == 64 || stage_frames == 66 || stage_frames == 68) in.tab_next = true;
                if (stage_frames == 72 || stage_frames == 74 || stage_frames == 76) in.nav_right = true;
                if (stage_frames == 100) shot_name = "04b_jantes.png";
                if (stage_frames == 166) in.tab_next = true;
                if (stage_frames == 210) shot_name = "05_oficina_visual_pecas.png";
                if (stage_frames == 214) in.cancel = true;
                if (stage_frames == 226) shot_name = "05b_carrinho.png";
                if (stage_frames == 228) in.confirm = true;
                if (stage_frames == 240 && ui_.CurrentScreen() != AppScreen::UPGRADES_HUB) {
                    TraceLog(LOG_ERROR, "FAILED: o carrinho nao respondeu ao comando");
                    return 1;
                }
                if (stage_frames > 240) next_stage(TourStage::GOTO_TUNING);
                break;
            case TourStage::GOTO_TUNING:
                goto_tile(in, MenuAction::TUNING, AppScreen::UPGRADES_HUB, TourStage::TUNING, AppScreen::TUNING_MENU);
                break;
            case TourStage::TUNING:
                if (stage_frames == 40) shot_name = "06_tuning.png";
                if (stage_frames == 44) in.nav_up = true;
                if (stage_frames == 48) in.confirm = true;
                if (stage_frames == 70) shot_name = "06b_luzes.png";
                if (stage_frames == 74) in.confirm = true;
                if (stage_frames > 78) next_stage(TourStage::GOTO_DYNO);
                break;
            case TourStage::GOTO_DYNO:
                goto_tile(in, MenuAction::DYNO, AppScreen::GARAGE_HUB, TourStage::DYNO, AppScreen::DYNO_ROOM);
                break;
            case TourStage::DYNO:
                if (stage_frames == 10) in.confirm = true;
                if (stage_frames == 60 * 7) shot_name = "07_dyno.png";
                if (stage_frames > 60 * 7 + 2) next_stage(TourStage::GOTO_CAREER);
                break;
            case TourStage::GOTO_CAREER:
                goto_tile(in, MenuAction::CAREER, AppScreen::GARAGE_HUB, TourStage::CAREER, AppScreen::CAREER_SELECT);
                break;
            case TourStage::CAREER:
                if (stage_frames == 40) shot_name = "08_carreira.png";
                if (stage_frames == 44 || stage_frames == 74) in.nav_down = true;
                if (stage_frames == 72) shot_name = "08c_carreira_rival2.png";
                if (stage_frames == 102) shot_name = "08d_carreira_rival3.png";
                if (stage_frames == 106 || stage_frames == 110) in.nav_up = true;
                if (stage_frames == 114) in.confirm = true;
                if (stage_frames > 116 && ui_.CurrentScreen() == AppScreen::RACE_ACTIVE) {
                    next_stage(TourStage::RACE);
                }
                break;
            case TourStage::RACE: {
                const VehicleSimState& p = race_session_.Player();
                switch (race_session_.Phase()) {
                    case RacePhase::BURNOUT:
                        if (stage_frames < 60 * 4) {
                            in.brake = 1.0f;
                            in.throttle = 0.92f;
                            if (!burnout_shot && stage_frames == 60 * 3) {
                                shot_name = "09_burnout.png";
                                burnout_shot = true;
                            }
                        } else {
                            in.throttle = (p.position_m < -0.25f) ? 0.30f : 0.0f;
                            in.brake = (p.position_m >= -0.25f) ? 0.8f : 0.0f;
                        }
                        break;
                    case RacePhase::STAGING:
                        if (p.position_m < -0.1f) in.throttle = 0.25f;
                        else in.brake = 1.0f;
                        break;
                    case RacePhase::TREE_COUNTDOWN:
                        in.clutch = 1.0f;
                        in.throttle = 0.80f;
                        if (pause_frames < 24) {
                            if (pause_frames == 0) in.pause_pressed = true;
                            if (pause_frames == 8) in.nav_down = true;
                            if (pause_frames == 14) shot_name = "10b_pausa.png";
                            if (pause_frames == 16) in.nav_up = true;
                            if (pause_frames == 20) in.confirm = true;
                            if (++pause_frames == 24 && ui_.IsRacePaused()) {
                                TraceLog(LOG_ERROR, "FAILED: a pausa nao respondeu ao comando");
                                return 1;
                            }
                        }
                        if (!tree_shot && race_session_.TreeLightStep() >= 2) {
                            shot_name = "10_semaforo.png";
                            tree_shot = true;
                        }
                        break;
                    case RacePhase::RACING: {
                        in.throttle = 1.0f;
                        in.clutch = 0.0f;
                        in.nitro_held = p.gear >= 3;
                        if (p.rpm > p.best_shift_rpm && p.shift_timer <= 0.0f && (frame % 3) == 0) in.shift_up_pressed = true;
                        float t = race_session_.RaceClockSec();
                        if (!launch_shot && t > 0.55f) {
                            shot_name = "11_arranque.png";
                            launch_shot = true;
                        } else if (hud_shots < 4 && t > 2.0f + hud_shots * 1.6f) {
                            static const char* kHudShots[4] = {
                                "12_hud_estilo_1.png", "13_hud_estilo_2.png",
                                "14_hud_estilo_3.png", "15_hud_estilo_4.png"};
                            shot_name = kHudShots[hud_shots];
                            ++hud_shots;
                        } else if (hud_shots > 0 && hud_shots < 4 && t > 1.2f + hud_shots * 1.6f &&
                                   t < 1.2f + hud_shots * 1.6f + frame_dt * 1.05f) {
                            in.hud_cycle_pressed = true;
                        } else if (!line_shot && p.finished && t > p.telemetry.finish_time_sec + 0.85f) {
                            shot_name = "15b_meta.png";
                            line_shot = true;
                        } else if (line_shot && p.finished && t > p.telemetry.finish_time_sec + 1.0f && !skipped) {
                            // The time slip comes at once, without waiting for the other car
                            in.confirm = skipped = true;
                        }
                        break;
                    }
                    case RacePhase::FINISHED:
                        next_stage(TourStage::RESULTS);
                        break;
                }
                break;
            }
            case TourStage::RESULTS:
                if (stage_frames == 60 * 3) shot_name = "16_resultado.png";
                if (stage_frames > 60 * 3 + 2) next_stage(TourStage::SCRIPT);
                break;
            case TourStage::SCRIPT:
                if (stage_frames % 4 == 0) {
                    if (script_step >= std::size(kScript)) {
                        TraceLog(LOG_ERROR, "FAILED: o menu nao deixou sair do jogo");
                        return 1;
                    }
                    const char* const step = kScript[script_step];
                    if (step[0] == '@') {
                        // One press at a time until the tile is reached
                        const AppScreen at = ui_.CurrentScreen();
                        if ((at != AppScreen::GARAGE_HUB && at != AppScreen::UPGRADES_HUB) || ++tile_presses > 24) {
                            TraceLog(LOG_ERROR, "FAILED: nao cheguei a %s (ecra %d, passo %d)", step, static_cast<int>(at), static_cast<int>(script_step));
                            return 1;
                        }
                        ui_.SteerTo(TileNamed(step), in);
                        if (in.confirm) {
                            tile_presses = 0;
                            ++script_step;
                        }
                    } else {
                        // "~" waits for the end of the race
                        const bool racing = step[0] == '~' && (ui_.CurrentScreen() != AppScreen::RACE_ACTIVE || race_session_.Phase() != RacePhase::FINISHED);
                        const bool too_fast = (step[0] == '%' && ui_.RaceSpeed() > 0.6f) || (step[0] == '^' && ui_.RaceSpeed() < 0.9f);
                        const bool short_of_line = step[0] == '&' && ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !race_session_.Player().finished;
                        const bool unstopped = step[0] == '#' && !ui_.IsRacePaused();   // until a false start stops the race
                        const bool alone = step[0] == '?' && ui_.Online().Now() != NetRace::Phase::LOBBY;     // until the friend arrives
                        const bool in_lobby = step[0] == '!' && ui_.CurrentScreen() != AppScreen::RACE_ACTIVE;  // until the race starts
                        const bool counting = step[0] == 'w' && ++script_wait < std::atoi(step + 1);
                        if (step[0] == 'w') {
                            if (!counting) script_wait = 0;
                        } else {
                            if (step[0] == 'j') far_friend.Join(ui_.Online().Code());
                            else if (step[0] == 'q') far_friend.Leave();
                            else if (step[0] == 'f') leaves_early = !leaves_early;
                            else if (step[0] == 's') by_hand = !by_hand;
                            else if (step[0] == 'J') far_friend.Jump(friend_jumps = !friend_jumps);
                            else shot_name = PressScripted(in, step);
                        }
                        if (!racing && !too_fast && !counting && !short_of_line && !alone && !in_lobby && !unstopped) ++script_step;
                    }
                }
                if (by_hand) {
                    in.zr_held = true;
                    in.left_stick = Vector2{std::cos(static_cast<float>(frame) * 0.045f), 0.55f * std::sin(static_cast<float>(frame) * 0.09f)};
                }
                if (ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !ui_.IsRacePaused()) {
                    const VehicleSimState& p = race_session_.Player();
                    in.throttle = in.driver[0].throttle = in.driver[1].throttle = 1.0f;
                    if (race_session_.Phase() == RacePhase::BURNOUT) {
                        // The lesson is followed to the letter: warm tyres first
                        const bool cold = race_session_.Rules().coached && p.tire_temp_c < race_session_.PlayerStats().optimal_tire_temp_c * 0.90f;
                        in.brake = cold ? 1.0f : 0.0f;
                        in.stage_pressed = !cold;
                    }
                    if (race_session_.Phase() == RacePhase::STAGING) in.throttle = p.position_m < -0.1f ? 0.25f : 0.0f;
                    if (race_session_.Phase() == RacePhase::TREE_COUNTDOWN) in.clutch = leaves_early && race_session_.SharedLights() >= 3 ? 0.0f : 1.0f;
                    if (race_session_.Phase() == RacePhase::RACING && p.rpm > p.best_shift_rpm + (race_session_.Rules().coached ? 120.0f : 0.0f) && p.shift_timer <= 0.0f && frame % 3 == 0) in.shift_up_pressed = true;
                }
                break;
            case TourStage::CATALOG:
            case TourStage::DONE:
                break;
        }

        if (stage == TourStage::CATALOG) break;

        if (in.shift_up_pressed) pending_shift_up_ = true;

        physics_accumulator_ += static_cast<double>(frame_dt * ui_.RaceSpeed());
        while (physics_accumulator_ >= static_cast<double>(DragRaceSession::kFixedDt)) {
            if (ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !ui_.IsRacePaused()) {
                VehicleControlInput v_in;
                v_in.throttle = in.throttle;
                v_in.brake = in.brake;
                v_in.clutch = in.clutch;
                v_in.shift_up = pending_shift_up_;
                v_in.shift_down = false;
                v_in.nitro = in.nitro_held;
                // In a race for two the other one is a child, who only presses
                VehicleControlInput child;
                child.throttle = 1.0f;
                if (race_session_.Rules().remote_rival) far_friend.Drive(db_);
                if (race_session_.Rules().versus) race_session_.StepVersus(db_, v_in, child);
                else race_session_.StepFixed(db_, v_in);
            } else if (ui_.CurrentScreen() == AppScreen::DYNO_ROOM) {
                dyno_sim_.StepFixed(db_, DragRaceSession::kFixedDt);
            }
            pending_shift_up_ = false;
            physics_accumulator_ -= static_cast<double>(DragRaceSession::kFixedDt);
        }

        audio_.UpdateStream();

        const int width = Video::Instance().Fit(ui_.SideToSide());
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{10, 13, 20, 255});
        ui_.UpdateAndDraw(db_, save_, save_mgr_, in, audio_,
                          car_renderer_, track_renderer_, particles_, hud_renderer_,
                          race_session_, dyno_sim_, frame_dt,
                          width, kScreenHeight, quit_requested);
        EndDrawing();

        if (shot_name != nullptr) ExportFrame(out_dir, shot_name);

        ++frame;
        ++stage_frames;
    }

    if (!from.empty() && !only_sheets) return 0;
    Video::Instance().Fit(false);
    if (!only_sheets && save_.garage.size() != 3) {
        TraceLog(LOG_ERROR, "FAILED: a venda na garagem nao funcionou");
        return 1;
    }
    if (!only_sheets && (save_.garage.empty() || !CheckEngineSwap(save_.garage.front()))) return 1;

    // Catalog sheets: every car in cars.json drawn by the procedural layered renderer (stock spec)
    const auto& cars = db_.Cars();
    const int cols = 5;
    const int rows = 5;
    const int per_sheet = cols * rows;
    const int sheets = static_cast<int>((cars.size() + per_sheet - 1) / per_sheet);
    for (int s = 0; s < sheets; ++s) {
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{228, 230, 234, 255});
        DrawText(TextFormat("CATÁLOGO DE CARROS - FOLHA %d / %d (%zu modelos em data/cars.json)", s + 1, sheets, cars.size()),
                 20, 10, 20, Color{30, 34, 44, 255});
        const float cell_w = kScreenWidth / static_cast<float>(cols);
        const float cell_h = (kScreenHeight - 40.0f) / static_cast<float>(rows);
        for (int i = 0; i < per_sheet; ++i) {
            size_t idx = static_cast<size_t>(s * per_sheet + i);
            if (idx >= cars.size()) break;
            const CarDef& def = cars[idx];
            OwnedCar car = db_.CreateStockOwnedCar(def, 1000 + static_cast<int>(idx));
            int cx = i % cols;
            int cy = i / cols;
            float x0 = cx * cell_w;
            float y0 = 40.0f + cy * cell_h;
            DrawRectangleLinesEx(Rectangle{x0 + 3.0f, y0 + 3.0f, cell_w - 6.0f, cell_h - 6.0f}, 1.0f, Color{170, 175, 185, 255});

            CarRenderPose pose;
            pose.px_per_meter = std::min((cell_w - 30.0f) / std::max(def.visual.length_m, 3.0f), 50.0f);
            pose.rear_bumper_screen_x = x0 + (cell_w - def.visual.length_m * pose.px_per_meter) * 0.5f;
            pose.ground_screen_y = y0 + cell_h - 26.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);

            DrawText(TextFormat("%d. %s", def.number, def.name.c_str()), static_cast<int>(x0 + 8.0f),
                     static_cast<int>(y0 + cell_h - 20.0f), 10, Color{25, 28, 36, 255});
            DrawText(TextFormat("%s | %.0f kg", def.drivetrain.c_str(), def.weight_kg), static_cast<int>(x0 + 8.0f),
                     static_cast<int>(y0 + 8.0f), 10, Color{90, 96, 110, 255});
        }
        EndDrawing();
        ExportFrame(out_dir, TextFormat("%02d_catalogo_%d.png", 17 + s, s + 1));
    }

    // 24. Rubbers with their corners out of place, that must leave no trace of their edges on the layers they cut
    {
        BeginDrawing();
        ClearBackground(Color{52, 57, 70, 255});
        car_renderer_.BeginFrame();
        const CarDef* def = db_.FindCar("car_073_ibiza_6k_cupra");
        for (int i = 0; def != nullptr && i < 4; ++i) {
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2100 + i);
            car.paint_color = RGBAColor{240, 236, 220, 255};
            VinylLayer under;
            under.shape = "rounded";
            under.scale_x = 1.1f;
            under.scale_y = 1.4f;
            under.color = RGBAColor{20, 40, 110, 255};
            under.group = 1;
            VinylLayer rub = under;
            rub.group = 0;
            rub.erase = true;
            rub.erase_group = 1;
            rub.scale_x = 0.28f;
            rub.scale_y = 1.05f;
            rub.pos_x = 0.34f;
            rub.rotation_deg = 30.0f - 25.0f * static_cast<float>(i);
            rub.corners.dx = {0.10f * static_cast<float>(i), -0.30f, 0.0f, 0.12f};
            rub.corners.dy = {-0.10f, 0.22f * static_cast<float>(i % 3), -0.18f, 0.0f};
            VinylLayer other = rub;
            other.pos_x = 0.72f;
            other.corners.dx = {0.0f, 0.0f, 0.0f, 0.0f};
            other.corners.dy = {0.0f, 0.5f, -0.5f, 0.0f};  // a triangle
            car.vinyls = {under, rub, other};
            CarRenderPose pose;
            pose.px_per_meter = 148.0f;
            pose.rear_bumper_screen_x = static_cast<float>(i % 2) * 640.0f + 320.0f - def->visual.length_m * 74.0f;
            pose.ground_screen_y = static_cast<float>(i / 2) * 340.0f + 300.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
        }
        EndDrawing();
        ExportFrame(out_dir, "24_borracha.png");
    }

    // 24. The darkest paints: black has to be black in every finish, and the bodywork still has to be read
    {
        struct Dark { RGBAColor paint; PaintFinish finish; };
        const Dark darks[8] = {{{0, 0, 0, 255}, PaintFinish::SOLID}, {{0, 0, 0, 255}, PaintFinish::METALLIC}, {{0, 0, 0, 255}, PaintFinish::MATTE},
                               {{16, 17, 20, 255}, PaintFinish::METALLIC}, {{16, 17, 20, 255}, PaintFinish::MATTE}, {{44, 48, 54, 255}, PaintFinish::MATTE},
                               {{12, 20, 52, 255}, PaintFinish::METALLIC}, {{70, 6, 10, 255}, PaintFinish::METALLIC}};
        BeginDrawing();
        ClearBackground(Color{52, 57, 70, 255});
        car_renderer_.BeginFrame();
        const CarDef* def = db_.FindCar("car_073_ibiza_6k_cupra");
        for (int i = 0; def != nullptr && i < 8; ++i) {
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2200 + i);
            car.paint_color = car.pearl_color = darks[i].paint;
            car.paint_finish = darks[i].finish;
            CarRenderPose pose;
            pose.px_per_meter = 98.0f;
            pose.rear_bumper_screen_x = static_cast<float>(i % 3) * 420.0f + 220.0f - def->visual.length_m * 49.0f;
            pose.ground_screen_y = static_cast<float>(i / 3) * 230.0f + 200.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
        }
        EndDrawing();
        ExportFrame(out_dir, "24_pretos.png");
    }

    // 24. Corners taken past each other, painted and as rubbers of a group
    {
        const CarDef* def = db_.FindCar("car_073_ibiza_6k_cupra");
        const VinylCorners bent[6] = {{{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.3f, 0.0f, 0.0f}}, {{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, -1.0f, 0.0f}}, {{0.0f, -1.4f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}},
                                      {{1.0f, -1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}, {{0.0f, -0.6f, 0.0f, 0.0f}, {0.0f, 0.6f, 0.0f, 0.0f}}, {{1.3f, 0.0f, -0.2f, 0.0f}, {0.9f, 0.0f, 0.3f, 0.0f}}};
        for (int page = 0; page < 2 && def != nullptr; ++page) {
            BeginDrawing();
            ClearBackground(Color{92, 98, 112, 255});
            car_renderer_.BeginFrame();
            for (int i = 0; i < 6; ++i) {
                OwnedCar car = db_.CreateStockOwnedCar(*def, 2500 + i);
                car.paint_color = RGBAColor{160, 230, 40, 255};
                car.vinyls.clear();
                VinylLayer vl;
                vl.shape = i % 2 == 0 ? "bar" : db_.Vinyls().shapes[40].id;
                vl.color = RGBAColor{20, 22, 26, 255};
                vl.pos_x = 0.5f;
                vl.pos_y = 0.45f;
                vl.scale_x = 0.36f;
                vl.scale_y = 0.36f;
                vl.corners = bent[i];
                if (page == 1) {
                    VinylLayer all;
                    all.shape = "bar";
                    all.color = RGBAColor{30, 60, 200, 255};
                    all.pos_x = 0.5f;
                    all.scale_x = 0.9f;
                    all.scale_y = 0.7f;
                    all.group = 1;
                    car.vinyls.push_back(all);
                    vl.erase = true;
                    vl.erase_group = 1;
                }
                car.vinyls.push_back(vl);
                CarRenderPose pose;
                pose.px_per_meter = 100.0f;
                pose.rear_bumper_screen_x = static_cast<float>(i % 3) * 420.0f + 25.0f;
                pose.ground_screen_y = static_cast<float>(i / 3) * 320.0f + 260.0f;
                pose.headlights_on = false;
                car_renderer_.DrawCar(db_, car, pose);
            }
            EndDrawing();
            ExportFrame(out_dir, TextFormat("24_cruzados_%d.png", page + 1));
        }
    }

    // 24. Painted by hand: with every brush, bent, and as the rubber of a group
    {
        const CarDef* def = db_.FindCar("car_073_ibiza_6k_cupra");
        const auto stroke = [](HandPainting& p, int brush, int size, bool rub, float x0, float y0, float x1, float y1, float swing) {
            BrushStroke s;
            s.brush = brush;
            s.size = size;
            s.rub = rub;
            for (int i = 0; i <= 40; ++i) {
                const float k = static_cast<float>(i) / 40.0f;
                s.path.push_back({static_cast<int16_t>(x0 + (x1 - x0) * k), static_cast<int16_t>(y0 + (y1 - y0) * k + std::sin(k * 9.0f) * swing)});
            }
            p.strokes.push_back(std::move(s));
        };
        std::array<OwnedCar, 4> cars;
        for (size_t i = 0; i < cars.size() && def != nullptr; ++i) {
            OwnedCar& car = cars[i];
            car = db_.CreateStockOwnedCar(*def, 2600 + static_cast<int>(i));
            car.paint_color = RGBAColor{160, 230, 40, 255};
            car.vinyls.clear();
            auto painting = std::make_shared<HandPainting>();
            painting->id = HandPainting::NewId();
            if (i == 0) {
                for (int b = 0; b < 12; ++b) stroke(*painting, b, b == 5 ? 110 : 80, false, 260.0f + static_cast<float>(b % 3) * 500.0f, 470.0f + static_cast<float>(b / 3) * 90.0f, 660.0f + static_cast<float>(b % 3) * 500.0f, 470.0f + static_cast<float>(b / 3) * 90.0f, 14.0f);
            } else {
                stroke(*painting, 0, 170, false, 200.0f, 600.0f, 1850.0f, 600.0f, 130.0f);
                stroke(*painting, 5, 160, true, 700.0f, 620.0f, 1300.0f, 560.0f, 20.0f);
                stroke(*painting, 2, 120, false, 500.0f, 480.0f, 1500.0f, 760.0f, 60.0f);
            }
            VinylLayer vl;
            vl.shape = VinylLayer::kByHand;
            vl.color = RGBAColor{20, 22, 26, 255};
            vl.pos_x = vl.pos_y = 0.5f;
            vl.scale_x = 1.10f;
            vl.scale_y = 0.55f * def->visual.length_m / def->visual.height_m;
            vl.painting = painting;
            if (i == 2) vl.corners = VinylCorners{{0.2f, 0.0f, -0.1f, 0.0f}, {0.1f, 0.3f, 0.0f, 0.0f}};
            if (i == 3) {
                VinylLayer all;
                all.shape = "bar";
                all.color = RGBAColor{30, 60, 200, 255};
                all.pos_x = 0.5f;
                all.scale_x = 0.96f;
                all.scale_y = 0.8f;
                all.group = 1;
                car.vinyls.push_back(all);
                vl.erase = true;
                vl.erase_group = 1;
            }
            car.vinyls.push_back(vl);
            // Through the saved game and back
            const std::string text = SaveManager::CarText(car);
            if (!SaveManager::ReadCarText(db_, text, car)) TraceLog(LOG_ERROR, "FAILED: a pintura manual nao voltou da gravacao");
            else TraceLog(LOG_INFO, "PINTURA: %d letras, %d camadas", static_cast<int>(text.size()), static_cast<int>(car.vinyls.size()));
        }
        for (int round = 0; round < 2 && def != nullptr; ++round) {
            car_renderer_.BeginFrame();
            BeginDrawing();
            ClearBackground(Color{92, 98, 112, 255});
            for (size_t i = 0; i < cars.size(); ++i) {
                CarRenderPose pose;
                pose.px_per_meter = 150.0f;
                pose.rear_bumper_screen_x = static_cast<float>(i % 2) * 640.0f + 25.0f;
                pose.ground_screen_y = static_cast<float>(i / 2) * 340.0f + 300.0f;
                pose.headlights_on = false;
                car_renderer_.DrawCar(db_, cars[i], pose);
            }
            EndDrawing();
        }
        ExportFrame(out_dir, "24_a_mao.png");
    }

    // 24. Lowered to the ground, next to cars at their factory height
    {
        const char* const ids[9] = {"car_073_ibiza_6k_cupra", "car_001_r34", "car_004_supra_mk4", "car_037_m3_e46", "car_087_beetle_67", "car_066_golf_gti_mk2", "car_019_350z_z33", "car_021_charger_69", "car_052_f40"};
        BeginDrawing();
        ClearBackground(Color{92, 98, 112, 255});
        car_renderer_.BeginFrame();
        for (int i = 0; i < 9; ++i) {
            const CarDef* def = db_.FindCar(ids[i]);
            if (def == nullptr) continue;
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2300 + i);
            car.rim_size_inch = std::min(def->chassis.MaxRim(), car.rim_size_inch + 2);
            car.tire_profile = def->chassis.MinProfile(car.rim_size_inch);
            car.drop_mm = i % 3 == 0 ? 0.0f : 250.0f;
            car.exhaust_visual_style = 40 + i;
            CarRenderPose pose;
            pose.px_per_meter = 88.0f;
            pose.rear_bumper_screen_x = static_cast<float>(i % 3) * 420.0f + 220.0f - def->visual.length_m * 44.0f;
            pose.ground_screen_y = static_cast<float>(i / 3) * 230.0f + 200.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
        }
        EndDrawing();
        ExportFrame(out_dir, "24_postura.png");
    }

    // 24. The 80 spoilers, each on a car of its kind
    for (int page = 0; page < 4; ++page) {
        static constexpr const char* const kKind[4] = {"hatch", "coupe", "muscle", "supercar"};
        std::vector<const CarDef*> kind;
        for (const CarDef& car : db_.Cars()) {
            if (SpoilerGroupFor(car.visual.archetype) == kKind[page] && car.ArtId() == car.id) kind.push_back(&car);
        }
        BeginDrawing();
        ClearBackground(Color{122, 130, 146, 255});
        car_renderer_.BeginFrame();
        for (int i = 0; i < 20 && !kind.empty(); ++i) {
            const CarDef& def = *kind[static_cast<size_t>(i) * kind.size() / 20];
            OwnedCar car = db_.CreateStockOwnedCar(def, 2400 + i);
            car.spoiler_style = 2 + i;
            CarRenderPose pose;
            pose.px_per_meter = 60.0f;
            pose.rear_bumper_screen_x = static_cast<float>(i % 4) * 318.0f + 165.0f - def.visual.length_m * 30.0f;
            pose.ground_screen_y = static_cast<float>(i / 4) * 142.0f + 132.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
        }
        EndDrawing();
        ExportFrame(out_dir, TextFormat("24_ailerons_%d.png", page + 1));
    }

    // 25. Every gauge, four to a sheet, then all of them in other colours
    for (int first = 0; first < kHudStyles; first += 4) {
        BeginDrawing();
        ClearBackground(Color{70, 76, 90, 255});
        const ComputedCarStats stats = db_.ComputeCarStats(save_.garage.back());
        for (int i = first; i < std::min(kHudStyles, first + 4); ++i) {
            const int k = i - first;
            hud_renderer_.DrawStylePreview(static_cast<HudStyle>(i), stats, HudSettings{}, k % 2 == 0 ? 5.2f : 7.05f, Vector2{static_cast<float>(k % 2) * 640.0f + 320.0f, static_cast<float>(k / 2) * 360.0f + 186.0f}, 1.24f);
            DrawText(GaugeName(static_cast<HudStyle>(i)), (k % 2) * 640 + 8, (k / 2) * 360 + 6, 16, RAYWHITE);
        }
        EndDrawing();
        ExportFrame(out_dir, TextFormat("25_velocimetros_%d.png", first / 4 + 1));
    }

    // 23. Body kits: a spread of cars and kits on wheels, the bolted widebody first
    {
        struct KitDemo { const char* id; int kit; };
        const KitDemo demos[16] = {{"car_001_r34", 6}, {"car_004_supra_mk4", 6}, {"car_055_huracan_perf", 6}, {"car_049_renault5_turbo", 6},
                                   {"car_009_civic_eg6", 5}, {"car_017_silvia_s15", 6}, {"car_021_charger_69", 6}, {"car_037_m3_e46", 6},
                                   {"car_048_205_gti", 2}, {"car_042_quattro_s1", 4}, {"car_061_saxo_cup", 5}, {"car_107_impala_ss96", 2},
                                   {"car_088_nova_ss70", 6}, {"car_087_beetle_67", 3}, {"car_124_thunderbolt_svt", 5}, {"car_134_espace_v10", 6}};
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{52, 57, 70, 255});
        for (int i = 0; i < 16; ++i) {
            const CarDef* def = db_.FindCar(demos[i].id);
            if (def == nullptr) continue;
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2000 + i);
            car.bodykit_preset = demos[i].kit;
            CarRenderPose pose;
            pose.px_per_meter = 52.0f;
            pose.rear_bumper_screen_x = (i % 4) * 320.0f + 160.0f - def->visual.length_m * 26.0f;
            pose.ground_screen_y = (i / 4) * 180.0f + 135.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
            const BodyKitDef* kit = db_.FindBodyKit(demos[i].kit);
            DrawText(TextFormat("%s - %s", def->name.c_str(), kit != nullptr ? kit->name.c_str() : ""), (i % 4) * 320 + 12, (i / 4) * 180 + 156, 14, RAYWHITE);
        }
        EndDrawing();
        ExportFrame(out_dir, "23_kits.png");
    }

    // 26. Soot on the tail of a remapped Diesel, and the cloud it leaves behind
    {
        ParticleSystem clouds;
        const CarDef* def = db_.FindCar("car_120_iberia_6l");
        constexpr float kMps = 18.0f;
        for (int i = 0; i < 150; ++i) {
            const float at = kMps * static_cast<float>(i) / 60.0f;
            clouds.EmitSoot(at, 470.0f, Vector2{-1.0f, 0.0f}, 1.0f, kMps, 1.0f);
            clouds.Update(1.0f / 60.0f);
        }
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{140, 156, 180, 255});
        DrawRectangle(0, 480, 1280, 240, Color{72, 74, 80, 255});
        for (int i = 0; i < 4 && def != nullptr; ++i) {
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2400 + i);
            car.paint_color = RGBAColor{236, 238, 242, 255};
            car.bodykit_preset = i == 3 ? 6 : 0;
            CarRenderPose pose;
            pose.px_per_meter = i < 3 ? 78.0f : 95.0f;
            pose.rear_bumper_screen_x = i < 3 ? 60.0f + static_cast<float>(i) * 420.0f : 760.0f;
            pose.ground_screen_y = i < 3 ? 160.0f : 500.0f;
            pose.soot_film = i == 0 ? 0.25f : (i == 1 ? 0.6f : 1.0f);
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
        }
        clouds.Draw(kMps * 150.0f / 60.0f, 95.0f, 770.0f, kMps, -1.0e6f, 1.0e6f);
        EndDrawing();
        ExportFrame(out_dir, "26_diesel.png");
    }

    // 24. The front pieces and the diffusers, each one on a different car
    for (int rear = 0; rear < 2; ++rear) {
        const char* cars[5] = {"car_001_r34", "car_037_m3_e46", "car_061_saxo_cup", "car_026_camaro_ss69", "car_055_huracan_perf"};
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{120, 128, 146, 255});
        for (int i = 0; i < 20; ++i) {
            const CarDef* def = db_.FindCar(cars[i % 5]);
            if (def == nullptr) continue;
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2300 + i);
            (rear == 1 ? car.rear_bumper_style : car.front_bumper_style) = 10 + i;
            const Rectangle cell{static_cast<float>(i % 5) * 256.0f, static_cast<float>(i / 5) * 180.0f, 254.0f, 178.0f};
            CarRenderPose pose;
            pose.px_per_meter = 175.0f;
            pose.rear_bumper_screen_x = rear == 1 ? cell.x + 70.0f : cell.x + 180.0f - def->visual.length_m * pose.px_per_meter;
            pose.ground_screen_y = cell.y + 165.0f;
            pose.headlights_on = false;
            BeginScissorMode(static_cast<int>(cell.x), static_cast<int>(cell.y), static_cast<int>(cell.width), static_cast<int>(cell.height));
            car_renderer_.DrawCar(db_, car, pose);
            EndScissorMode();
        }
        EndDrawing();
        ExportFrame(out_dir, rear == 1 ? "24_difusores.png" : "24_frentes.png");
    }

    // 22. Stock vs Full Aesthetic Custom + 10 Rim Styles Comparison Sheet!
    {
        BeginDrawing();
        ClearBackground(Color{16, 20, 28, 255});
        DrawText("PERSONALIZAÇÃO ESTÉTICA HD: ORIGEM (STOCK) vs MODIFICADO (PINTURA, JANTES, BODYKIT, ROLL CAGE & NÉON)",
                 24, 14, 19, Color{245, 205, 45, 255});

        struct PairDemo {
            const char* id;
            RGBAColor mod_paint;
            PaintFinish finish;
            int rim_style;
            RGBAColor rim_col;
            int hood;
            int f_bump;
            int r_bump;
            int wing;
            const char* mod_desc;
        };
        const PairDemo demos[4] = {
            {"car_001_r34", RGBAColor{24, 92, 235, 255}, PaintFinish::PEARL, 1, RGBAColor{212, 162, 68, 255}, 1, 5, 3, 4,
             "Pintura Azul Perolada + Jantes TE37 Bronze 19\" + Capô Carbono + Intercooler FMIC + Asa GT + Roll Cage + Néon"},
            {"car_021_charger_69", RGBAColor{235, 98, 20, 255}, PaintFinish::METALLIC, 6, RGBAColor{220, 224, 232, 255}, 5, 1, 5, 0,
             "Laranja Hemi Metálico + Jantes Drag Weld Beadlock + Supercharger Blower Cromado + Paraquedas Drag + Slicks"},
            {"car_061_saxo_cup", RGBAColor{238, 202, 28, 255}, PaintFinish::SOLID, 7, RGBAColor{240, 242, 246, 255}, 2, 3, 2, 8,
             "Amarelo Racing + Jantes Rally Turbofan Brancas + Splitter Time Attack + Capô Ventilado + Asa Teto + Vinil"},
            {"car_060_jesko", RGBAColor{42, 225, 95, 255}, PaintFinish::PEARL, 9, RGBAColor{30, 32, 38, 255}, 0, 6, 3, 9,
             "Verde Ácido Perolado + Jantes Forged Y-Spoke 20\" + Canards Carbono + Difusor + Pinças Cerâmicas + Néon"}
        };

        for (int row = 0; row < 4; ++row) {
            const CarDef* def = db_.FindCar(demos[row].id);
            if (def == nullptr) continue;
            float y_top = 44.0f + row * 136.0f;
            DrawRectangleRounded(Rectangle{20.0f, y_top, 1240.0f, 128.0f}, 0.08f, 6, Color{24, 29, 40, 255});
            DrawRectangleRoundedLinesEx(Rectangle{20.0f, y_top, 1240.0f, 128.0f}, 0.08f, 6, 1.2f, Color{58, 70, 94, 255});

            // Left: Stock Gray Reference Spec
            OwnedCar stock = db_.CreateStockOwnedCar(*def, 2000 + row);
            stock.paint_color = RGBAColor{170, 176, 184, 255};
            stock.paint_finish = PaintFinish::METALLIC;
            stock.rim_color = RGBAColor{198, 204, 212, 255};
            stock.window_tint = 0.22f;

            CarRenderPose p_stock;
            p_stock.px_per_meter = std::min(255.0f / std::max(def->visual.length_m, 3.6f), 58.0f);
            p_stock.rear_bumper_screen_x = 55.0f;
            p_stock.ground_screen_y = y_top + 114.0f;
            p_stock.headlights_on = false;
            car_renderer_.DrawCar(db_, stock, p_stock);
            DrawText(TextFormat("STOCK: %s", def->name.c_str()), 36, static_cast<int>(y_top + 6), 13, Color{190, 198, 212, 255});

            // Right: Fully Customized Build
            OwnedCar mod = stock;
            mod.paint_color = demos[row].mod_paint;
            mod.pearl_color = RGBAColor{180, 240, 255, 255};
            mod.paint_finish = demos[row].finish;
            mod.rims_style = demos[row].rim_style;
            mod.rim_color = demos[row].rim_col;
            mod.rim_size_inch = std::min(19, def->chassis.MaxRim());
            mod.tire_profile = def->chassis.MinProfile(mod.rim_size_inch);
            mod.brakes_id = "brakes_s3";
            mod.tires_id = "tires_s4";
            mod.hood_style = demos[row].hood;
            mod.front_bumper_style = demos[row].f_bump;
            mod.rear_bumper_style = demos[row].r_bump;
            mod.side_skirt_style = 3;
            mod.spoiler_style = demos[row].wing;
            mod.interior_style = 5;
            mod.window_tint = 0.48f;
            mod.neon_enabled = (row == 0 || row == 3);
            mod.neon_color = (row == 0) ? RGBAColor{0, 225, 255, 235} : RGBAColor{80, 255, 120, 235};
            mod.tuning.ride_height_offset_mm = -18.0f;

            VinylLayer st;
            st.shape = (row % 2 == 0) ? "twin" : "bolt";
            st.pos_x = 0.48f;
            st.pos_y = 0.40f;
            st.scale_x = 0.56f;
            st.scale_y = 0.12f;
            st.color = RGBAColor{245, 248, 255, 215};
            mod.vinyls.push_back(st);

            CarRenderPose p_mod = p_stock;
            p_mod.rear_bumper_screen_x = 645.0f;
            p_mod.headlights_on = true;
            car_renderer_.DrawCar(db_, mod, p_mod);
            DrawText("MODIFICADO:", 485, static_cast<int>(y_top + 6), 13, Color{95, 235, 145, 255});
            DrawText(demos[row].mod_desc, 582, static_cast<int>(y_top + 7), 11, Color{225, 232, 245, 255});
        }

        // Bottom strip: All 10 Custom Rim Styles side-by-side
        DrawText("10 ESTILOS DE JANTES PERSONALIZÁVEIS (COR, POLEGADAS 14\"-21\", PERFIL DE PNEU, SLICKS & PINÇAS):",
                 24, 598, 14, Color{185, 210, 245, 255});
        const char* rim_names[10] = {
            "0: OEM 5-Raios", "1: Volk TE37", "2: Advan Sport", "3: BBS Mesh", "4: Twin-5 Split",
            "5: Deep Dish", "6: Weld Beadlock", "7: Rally Turbofan", "8: Muscle Cragar", "9: Forged Y-GT3"
        };
        const Color rim_cols[10] = {
            Color{205,210,218,255}, Color{212,160,65,255}, Color{230,235,242,255}, Color{235,195,55,255}, Color{85,92,104,255},
            Color{215,65,55,255}, Color{45,48,55,255}, Color{240,242,246,255}, Color{195,202,212,255}, Color{70,185,245,255}
        };
        for (int r = 0; r < 10; ++r) {
            float cx = 74.0f + r * 124.0f;
            float cy = 656.0f;
            CarRenderer::DrawWheelShowcase(Vector2{cx, cy}, 34.0f, 0.36f, r, rim_cols[r],
                                           Color{225, 42, 42, 255}, 0.28f, (r == 6));
            DrawText(rim_names[r], static_cast<int>(cx - 50), 698, 10, Color{215, 222, 235, 255});
        }
        EndDrawing();
        ExportFrame(out_dir, "22_comparacao_stock_vs_modificado.png");
    }

    return 0;
}

}  // namespace drag
