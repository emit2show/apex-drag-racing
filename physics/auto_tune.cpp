#include "auto_tune.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace drag {

namespace {

std::string Format(const char* fmt, double a, double b = 0.0) {
    char buf[320];
    std::snprintf(buf, sizeof(buf), fmt, a, b);
    return buf;
}

// trim: how well the driver holds the tyres at their limit, below 0 = as well as his skill allows
SimResult RunOnce(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, float trim, float skill, float roll_mps = 0.0f) {
    RaceRules rules;
    rules.conditions = conditions;
    rules.steady_rival = true;
    rules.rival_only = true;
    rules.rival_trim = trim;
    rules.roll_mps = roll_mps;
    DragRaceSession run;
    run.Initialize(db, car, &car, skill, distance_m, rules);
    const VehicleSimState& st = run.Opponent();
    for (int i = 0; i < 120 * 110 && !st.finished && !st.engine_blown; ++i) run.StepFixed(db, VehicleControlInput{});
    SimResult r;
    if (!st.finished) return r;
    r.et_sec = st.telemetry.finish_time_sec - st.telemetry.reaction_time_sec;
    r.speed_kmh = st.telemetry.finish_speed_kmh;
    r.engine_temp_c = st.engine_temp_c;
    return r;
}

// A good hand and an average one: a setting that only works with perfect changes is of no use
float TimeOf(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, bool traction_help) {
    const float good = RunOnce(db, car, conditions, distance_m, traction_help ? 0.45f : 0.0f, 0.97f).et_sec;
    const float fair = RunOnce(db, car, conditions, distance_m, traction_help ? 0.45f : 0.0f, 0.80f).et_sec;
    return good > 0.0f && fair > 0.0f ? 0.5f * (good + fair) : 999.0f;
}

// Tries some values of one setting and keeps the quickest
void Search(const GameDatabase& db, OwnedCar& car, float CarTuning::*setting, const std::vector<float>& values, const RaceConditions& conditions, float distance_m, bool traction_help) {
    float best_time = TimeOf(db, car, conditions, distance_m, traction_help);
    float best = car.tuning.*setting;
    for (float v : values) {
        car.tuning.*setting = v;
        const float t = TimeOf(db, car, conditions, distance_m, traction_help);
        if (t < best_time - 0.02f) {
            best_time = t;
            best = v;
        }
    }
    car.tuning.*setting = best;
}

}  // namespace

TuningLimits TuningLimits::Of(const GameDatabase& db, const OwnedCar& car) {
    TuningLimits l;
    const int ecu = db.PartStage(car.ecu_id);
    l.ignition_deg = ecu >= 2 ? 10.0f : (ecu == 1 ? 4.0f : 0.0f);
    l.mixture = ecu >= 2;
    l.vtec = ecu >= 2 && db.VtecPoint(car) > 0.0f;
    const ComputedCarStats st = db.ComputeCarStats(car);
    l.antilag = ecu >= 2 && st.has_turbo && !st.diesel;
    l.dampers = db.PartStage(car.suspension_id) > 0;
    const int diff = db.PartStage(car.diff_id);
    l.differential = diff > 0 && diff < 3;
    l.wheelie_bar = db.PartStage(car.wheelie_id) > 0;
    if (const GearboxDef* box = db.FindGearbox(car.gearbox_id)) l.stall_max = box->stall_max;
    return l;
}

SimResult SimulateRun(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, bool traction_help) {
    return RunOnce(db, car, conditions, distance_m, traction_help ? 0.45f : 0.0f, 0.95f);
}

float RivalTime(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, float skill) {
    return RunOnce(db, car, conditions, distance_m, -1.0f, skill).et_sec;
}

float RollTime(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, float skill, float roll_mps) {
    return RunOnce(db, car, conditions, distance_m, -1.0f, skill, roll_mps).et_sec;
}

std::string SafeFuel(const GameDatabase& db, const OwnedCar& car, float air_c) {
    OwnedCar c = car;
    const ComputedCarStats st = db.ComputeCarStats(c);
    const float boost = std::min(c.tuning.boost_target_bar, st.max_boost_bar);
    for (const FuelDef& f : db.Fuels()) {
        if (f.diesel != st.diesel) continue;
        if (db.PartStage(c.ecu_id) < f.min_ecu) continue;
        c.tuning.fuel_id = f.id;
        if (db.KnockExcess(c, boost, c.nos_id != "nos_none", air_c, 100.0f) <= 0.0f) return f.id;
    }
    return std::string();
}

void AutoTune(const GameDatabase& db, OwnedCar& car, const RaceConditions& conditions, float distance_m, bool traction_help) {
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return;
    CarTuning& t = car.tuning;
    const TuningLimits lim = TuningLimits::Of(db, car);
    const bool nitro = car.nos_id != "nos_none";
    ComputedCarStats st = db.ComputeCarStats(car);
    auto knocks = [&](float margin) { return db.KnockExcess(car, t.boost_target_bar, nitro, conditions.air_c, 104.0f) > -margin; };

    // Engine: as much pressure as the fuel takes, then the spark, always leaving a little octane to spare
    t.ignition_deg = 0.0f;
    t.lambda = 0.84f;
    if (st.max_boost_bar > 0.01f) {
        t.boost_target_bar = st.max_boost_bar;
        while (t.boost_target_bar > st.max_boost_bar * 0.25f && knocks(0.4f)) t.boost_target_bar -= 0.02f;
    }
    if (lim.mixture) {
        t.lambda = st.diesel ? 0.78f : (st.max_boost_bar > 0.01f ? 0.82f : 0.88f);
        while (t.lambda > 0.80f && knocks(0.4f)) t.lambda -= 0.01f;
    }
    if (lim.ignition_deg > 0.0f) {
        while (t.ignition_deg < std::min(5.0f, lim.ignition_deg) && !knocks(1.0f)) t.ignition_deg += 0.5f;
        while (t.ignition_deg > -lim.ignition_deg && knocks(0.2f)) t.ignition_deg -= 0.5f;
    }
    t.antilag = lim.antilag ? 1 : 0;

    // The best place for the hot cam is where both pull the same
    t.vtec_rpm = 0.0f;
    if (lim.vtec) {
        const float factory = db.VtecPoint(car);
        for (float rpm = std::round(factory * 0.62f / 50.0f) * 50.0f; rpm < factory; rpm += 50.0f) {
            if (db.SampleEngineTorqueNm(car, rpm, t.boost_target_bar, false, 1.0f, CamProfile::HOT) < db.SampleEngineTorqueNm(car, rpm, t.boost_target_bar, false, 1.0f, CamProfile::MILD)) continue;
            t.vtec_rpm = rpm;
            break;
        }
    }

    // Chassis: rear-wheel drive wants the weight at the back, front-wheel drive wants it to stay where it is
    const std::string& drive = car.Drive(*def);
    t.suspension_stiffness = drive == "FWD" ? 0.90f : (drive == "AWD" ? 0.55f : 0.35f);
    t.ride_height_offset_mm = drive == "FWD" ? -40.0f : 0.0f;
    t.damper_front = drive == "FWD" ? 0.90f : 0.20f;
    t.damper_rear = 0.55f;
    t.diff_lock = drive == "FWD" ? 0.5f / std::max(0.5f, db.FindMechPart(car.diff_id) != nullptr ? db.FindMechPart(car.diff_id)->diff_lock : 1.0f) : 1.0f;
    t.wheelie_bar = 0.45f;
    t.tire_pressure_psi = VehicleSetup::TirePressureRef(car.tires_id) - (distance_m > kHalfMileM + 50.0f ? 0.0f : 3.0f);

    // Heat: long races with a lot of pressure can still cook the engine
    for (int i = 0; i < 6 && st.max_boost_bar > 0.01f; ++i) {
        const SimResult r = SimulateRun(db, car, conditions, distance_m, traction_help);
        if (r.et_sec > 0.0f && r.engine_temp_c < st.max_safe_temp_c - 12.0f) break;
        if (st.diesel && lim.mixture && t.lambda < 0.86f) t.lambda += 0.02f;  // less smoke, less heat
        else t.boost_target_bar *= 0.90f;
    }

    // Launch and gearing are measured on the strip
    st = db.ComputeCarStats(car);
    std::vector<float> values;
    if (st.torque_converter && lim.stall_max > 0.0f) {
        for (float r = 2200.0f; r <= lim.stall_max; r += 450.0f) values.push_back(r);
        t.launch_control_rpm = st.redline_rpm - 200.0f;
        Search(db, car, &CarTuning::stall_rpm, values, conditions, distance_m, traction_help);
    } else if (!st.torque_converter) {
        for (int k = 1; k <= 7; ++k) values.push_back(std::round((st.idle_rpm + (st.redline_rpm - st.idle_rpm) * (0.20f + 0.09f * static_cast<float>(k))) / 100.0f) * 100.0f);
        Search(db, car, &CarTuning::launch_control_rpm, values, conditions, distance_m, traction_help);
    }
    const float drive_now = t.final_drive;
    values.clear();
    for (float k : {0.72f, 0.80f, 0.88f, 0.94f, 1.07f, 1.15f, 1.25f}) values.push_back(std::clamp(drive_now * k, kLongestFinal, 6.5f));
    Search(db, car, &CarTuning::final_drive, values, conditions, distance_m, traction_help);
}

std::vector<Advice> AdviseCar(const GameDatabase& db, const OwnedCar& car) {
    using Level = Advice::Level;
    std::vector<Advice> out;
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return out;
    const ComputedCarStats st = db.ComputeCarStats(car);
    const VehicleSetup setup = VehicleSetup::Build(db, car, st);
    const TuningLimits lim = TuningLimits::Of(db, car);
    const CarTuning& t = car.tuning;
    const std::string& drive = car.Drive(*def);

    // Engine map
    const float boost = std::min(t.boost_target_bar, st.max_boost_bar);
    const float knock = db.KnockExcess(car, boost, car.nos_id != "nos_none", 22.0f, 100.0f);
    if (knock > 0.3f) {
        out.push_back({knock > 3.0f ? Level::DANGER : Level::IMPROVE,
                       Format("Faltam %.0f octanas: o motor vai detonar. Muda de combustível, baixa a pressão do turbo ou atrasa a ignição.", std::ceil(knock))});
    } else if (lim.ignition_deg > 0.0f && knock < -4.0f && t.ignition_deg < std::min(4.0f, lim.ignition_deg)) {
        out.push_back({Level::IMPROVE, st.diesel ? "Avança a injeção 1 grau de cada vez, até aos +5, para ganhares cavalos." : "O combustível ainda tem folga: avança a ignição 1 grau de cada vez, até aos +5, para ganhares cavalos."});
    }
    if (st.diesel && st.smoke > 0.75f) out.push_back({Level::IMPROVE, "Deita muito fumo: há gasóleo a mais para o ar que entra. Um intercooler, mais pressão ou menos gasóleo aproveitam-no melhor e aquecem menos o motor."});
    if (st.diesel && st.smoke < 0.30f && lim.mixture) out.push_back({Level::IMPROVE, "Quase não deita fumo: aguenta mais gasóleo. Baixa o lambda aos poucos para ganhares binário."});
    if (!st.diesel && lim.mixture && t.lambda > 0.92f) out.push_back({Level::DANGER, "A mistura está demasiado pobre: aquece o motor e aproxima-o da detonação. Baixa o lambda para perto de 0.85."});
    if (st.max_boost_bar > 0.01f && boost < st.max_boost_bar * 0.55f && knock < -3.0f) out.push_back({Level::IMPROVE, "O turbo está com pouca pressão para o que aguenta. Podes subir."});

    // Can the tyres carry what first gear sends them?
    const float static_share = drive == "FWD" ? setup.front_share : (drive == "AWD" ? 1.0f : 1.0f - setup.front_share);
    const float hold_n = setup.mass * 9.81f * std::min(1.0f, static_share + (drive == "RWD" ? 0.12f : (drive == "FWD" ? -0.08f : 0.0f))) * st.base_tire_grip;
    const float push_n = st.peak_torque_nm * setup.ratio.front() * st.driveline_efficiency / setup.wheel_r;
    const float over = push_n / std::max(1.0f, hold_n);
    if (over > 1.55f) {
        out.push_back({Level::IMPROVE, Format("Em primeira tens %.1f vezes mais força do que os pneus agarram. Precisas de pneus melhores, autoblocante ou uma primeira mais comprida.", over)});
    } else if (over < 0.80f) {
        out.push_back({Level::IMPROVE, "O carro não chega a pedir tudo aos pneus no arranque: uma primeira mais curta ou mais rotação no launch control fazem-no sair mais depressa."});
    }
    if (st.peak_hp > 330.0f && db.PartStage(car.diff_id) == 0 && drive != "AWD") out.push_back({Level::IMPROVE, "Com esta potência, o diferencial de origem deixa patinar uma roda sozinha. Um autoblocante ajuda muito."});
    if (!st.torque_converter && st.peak_torque_nm > st.clutch_capacity_nm * 0.95f) {
        out.push_back({Level::DANGER, Format("A embraiagem aguenta %.0f Nm e o motor faz %.0f. Vai patinar e queimar: precisas de uma mais forte.", st.clutch_capacity_nm, st.peak_torque_nm)});
    }

    // Tyre pressure
    const float under = VehicleSetup::TirePressureRef(car.tires_id) - t.tire_pressure_psi;
    if (under > 9.0f) out.push_back({Level::DANGER, "Os pneus estão demasiado vazios e podem rebentar a alta velocidade."});
    else if (under < -6.0f) out.push_back({Level::IMPROVE, Format("Os pneus estão cheios demais: agarram pouco. Baixa para perto de %.0f PSI.", VehicleSetup::TirePressureRef(car.tires_id) - 3.0f)});

    // Heat
    if (boost > 1.2f && db.PartStage(car.intercooler_id) == 0) out.push_back({Level::IMPROVE, "Com esta pressão, um intercooler maior arrefece o ar: menos calor e menos risco de detonação."});
    if (boost > 1.5f && st.has_turbo && db.PartStage(car.wastegate_id) == 0) out.push_back({Level::IMPROVE, "Um turbo grande demora a acordar. Um coletor de turbo melhor fá-lo carregar mais cedo."});
    if (drive == "RWD" && t.suspension_stiffness > 0.75f) out.push_back({Level::IMPROVE, "A suspensão está dura: num carro de tração atrás, mais macia ajuda a carregar as rodas traseiras no arranque."});
    if (drive == "FWD" && t.suspension_stiffness < 0.60f) out.push_back({Level::IMPROVE, "Num carro de tração à frente, a suspensão mais dura e baixa evita que o peso fuja das rodas motrizes."});

    std::stable_sort(out.begin(), out.end(), [](const Advice& a, const Advice& b) { return static_cast<int>(a.level) > static_cast<int>(b.level); });
    if (out.empty()) out.push_back({Level::GOOD, "Está tudo no sítio. Para baixar mais o tempo, treina o arranque e as passagens na pista livre."});
    return out;
}

std::string AdviseRun(const DragRaceSession& session) {
    const VehicleSimState& st = session.Player();
    const TelemetryData& t = st.telemetry;
    if (t.false_start_red_light) return "Largaste a embraiagem antes do verde. Espera pela última luz amarela apagar.";
    if (st.engine_blown && st.over_revved) return "Reduziste com o motor alto e ele passou das rotações que aguenta. Só reduzas abaixo de meia rotação.";
    if (st.engine_blown && st.knock_seconds > 0.4f) return "O motor detonou até partir: faltavam octanas. Muda de combustível, baixa a pressão ou atrasa a ignição.";
    if (st.engine_blown && st.rev_warning > 0.95f) return "Ficaste demasiado tempo no corte. Sobe a mudança quando acender a luz verde.";
    if (st.engine_blown) return "O motor aqueceu demais. Melhora o arrefecimento ou baixa a pressão do turbo.";
    if (st.tire_blown) return "Os pneus aqueceram demais. Sobe a pressão, encurta o burnout ou patina menos.";
    if (st.knock_seconds > 0.5f) return Format("O motor detonou durante %.1f s: perdeste cavalos e podia ter partido. Precisas de mais octanas ou menos ignição.", st.knock_seconds);
    if (st.spin_seconds > 1.2f && session.Rules().conditions.weather == Weather::RAIN && session.PlayerStats().wet_grip < 0.75f) {
        return Format("Patinaste durante %.1f s: chovia e os teus pneus não são para água. Monta os Pneus de Chuva.", st.spin_seconds);
    }
    if (st.spin_seconds > 1.2f && !session.Rules().traction_help && session.PlayerStats().traction_control < 0.30f) {
        return Format("Patinaste durante %.1f s com o controlo de tração desligado. Liga-o nas Definições ou na pausa, ou alivia o acelerador.", st.spin_seconds);
    }
    if (st.spin_seconds > 1.2f) return Format("Patinaste durante %.1f s. Baixa a rotação do launch control ou a pressão dos pneus, ou alivia o acelerador.", st.spin_seconds);
    if (st.limiter_seconds > 0.35f) return Format("Bateste no corte durante %.1f s. Passa mais cedo, quando acende a luz verde.", st.limiter_seconds);
    if (t.reaction_time_sec > 0.35f) return Format("A reação foi de %.2f s: há tempo a ganhar aqui. Larga a embraiagem mal vejas a última amarela.", t.reaction_time_sec);
    if (st.clutch_health < 0.35f) return "Queimaste a embraiagem de tanto a deixar patinar. Larga-a de uma vez ou monta uma mais forte.";
    return "Boa corrida. Para baixar mais o tempo, experimenta a afinação automática ou mexe no diferencial final.";
}

}  // namespace drag
