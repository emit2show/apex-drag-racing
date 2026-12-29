#include "net_race.h"
#include "background.h"
#include "net_socket.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>

namespace drag {

namespace {

constexpr uint16_t kPort = 40403;
constexpr uint32_t kSecrets = 1525;          // 65536 addresses times this many secrets fit in eight digits
constexpr size_t kLargest = 512u * 1024u;
constexpr double kSilence = 12.0;            // seconds without a word: gone
constexpr double kPatience = 14.0;           // to find the race of a code
constexpr double kTreeAfter = 0.9;           // from both at the line to the first light: more than any message takes
constexpr const char* kGone = "O teu amigo saiu, ou a ligação caiu.";

std::string Packed(std::initializer_list<double> numbers) {
    std::string out;
    for (const double n : numbers) {
        char bytes[sizeof(n)];
        std::memcpy(bytes, &n, sizeof(n));
        out.append(bytes, sizeof(n));
    }
    return out;
}

double Number(const std::string& body, size_t i) {
    double n = 0.0;
    if (body.size() >= (i + 1) * sizeof(n)) std::memcpy(&n, body.data() + i * sizeof(n), sizeof(n));
    return n;
}

// As a piece of an address
std::string Escaped(const std::string& text) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        const unsigned char b = static_cast<unsigned char>(c);
        if (b < 128 && std::isalnum(b) != 0) {
            out += c;
        } else {
            out += '%';
            out += kHex[b >> 4];
            out += kHex[b & 15];
        }
    }
    return out;
}

}  // namespace

double NetRace::Clock() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// ---- One way to the other side ---------------------------------------------------------------------------------------

NetRace::Line::~Line() { net::Close(socket); }

void NetRace::Line::Send(const std::string& message) {
    if (relay != nullptr) {
        relay->Send(message);
        return;
    }
    const uint32_t size = static_cast<uint32_t>(message.size());
    for (int shift = 24; shift >= 0; shift -= 8) out += static_cast<char>((size >> shift) & 0xFFu);
    out += message;
}

void NetRace::Line::Move(double now, std::vector<std::string>& arrived) {
    if (dead) return;
    if (relay != nullptr) {
        std::string message;
        while (relay->Next(message)) arrived.push_back(std::move(message));
        open = relay->Now() == RelayLink::State::OPEN;
        dead = relay->Now() == RelayLink::State::CLOSED;
        return;
    }
    if (!open) {
        const int state = net::Connected(socket);
        if (state == 0 && now - since < 6.0) return;
        open = state > 0;
        dead = !open;
        if (dead) return;
    }
    const bool there = net::SendSome(socket, out) && net::ReadSome(socket, in);
    while (in.size() >= 4) {
        uint32_t size = 0;
        for (size_t i = 0; i < 4; ++i) size = size << 8 | static_cast<unsigned char>(in[i]);
        if (size > kLargest) {
            dead = true;  // some other program
            return;
        }
        if (in.size() < 4 + size) break;
        arrived.push_back(in.substr(4, size));
        in.erase(0, 4 + size);
    }
    dead = !there;
}

// ---- Finding each other ----------------------------------------------------------------------------------------------

void NetRace::Forget() {
    lines_.clear();
    net::Close(listener_);
    phase_ = Phase::IDLE;
    through_server_ = server_ready_ = false;
    refusal_.clear();
    ready_ = other_ready_ = other_left_race_ = false;
    BackToLine(0);
    my_car_.clear();
    other_car_.clear();
    other_ = Person{};
    best_round_ = 0.1f;
    round_age_ = ahead_ = 0.0;
}

void NetRace::Stop() {
    if (phase_ == Phase::LOBBY && !lines_.empty()) {
        Say(BYE, "");
        std::vector<std::string> ignored;
        lines_.front()->Move(Clock(), ignored);
    }
    Forget();
}

void NetRace::Fail(const std::string& why) {
    Forget();
    problem_ = why;
    phase_ = Phase::FAILED;
}

std::string NetRace::Greeting() const { return nlohmann::json{{"code", code_}, {"version", version_}, {"name", me_.name}, {"device", me_.device}}.dump(); }

void NetRace::OpenRoom() {
    auto line = std::make_unique<Line>();
    line->relay = std::make_unique<RelayLink>(server_, "/sala/" + code_ + (hosting_ ? "?papel=host" + card_ : "?papel=guest"));
    line->since = Clock();
    lines_.push_back(std::move(line));
}

void NetRace::Host(const std::string& server, const std::string& version, const Person& me, const Card* card) {
    Stop();
    hosting_ = true;
    server_ = RelayLink::Possible() ? server : std::string();
    version_ = version;
    me_ = me;
    card_.clear();
    if (card != nullptr) {
        card_ = "&publica=1&nome=" + Escaped(me.name) + "&aparelho=" + Escaped(me.device) + "&carro=" + Escaped(card->car) + "&classe=" + Escaped(card->grade) + "&versao=" + Escaped(version);
    }
    OpenWithNewCode();
}

void NetRace::OpenWithNewCode() {
    wrong_codes_ = 0;
    address_ = net::Open() ? net::OwnAddress() : 0;
    if (address_ == 0 && server_.empty()) return Fail("Este aparelho não está ligado a nenhuma rede. Liga-o ao Wi-Fi e tenta outra vez.");
    const uint32_t place = address_ != 0 ? address_ & 0xFFFFu : AnyNumber() & 0xFFFFu;
    code_ = std::to_string(place * kSecrets + AnyNumber() % kSecrets);
    code_.insert(0, static_cast<size_t>(kCodeDigits) - code_.size(), '0');
    if (address_ != 0) listener_ = net::Listen(kPort);
    if (!server_.empty()) OpenRoom();
    if (listener_ < 0 && server_.empty()) return Fail("Não consegui abrir a ligação neste aparelho. Fecha o jogo, abre-o outra vez e tenta de novo.");
    phase_ = Phase::WAITING;
}

void NetRace::Join(const std::string& code, const std::string& server, const std::string& version, const Person& me) {
    Stop();
    hosting_ = false;
    server_ = RelayLink::Possible() ? server : std::string();
    version_ = version;
    me_ = me;
    code_ = code;
    const bool digits = code.size() == static_cast<size_t>(kCodeDigits) && std::all_of(code.begin(), code.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    const uint32_t number = digits ? static_cast<uint32_t>(std::stoul(code)) : 0xFFFFFFFFu;
    if (number / kSecrets > 0xFFFFu) return Fail("Esse código não existe. Confirma os oito números.");
    address_ = net::Open() ? net::OwnAddress() : 0;
    if (address_ == 0 && server_.empty()) return Fail("Este aparelho não está ligado a nenhuma rede. Liga-o ao Wi-Fi e tenta outra vez.");
    if (!server_.empty()) OpenRoom();
    if (address_ != 0) {
        auto line = std::make_unique<Line>();
        line->socket = net::Connect((address_ & 0xFFFF0000u) | (number / kSecrets), kPort);
        line->since = Clock();
        line->dead = line->socket < 0;
        lines_.push_back(std::move(line));
    }
    heard_ = Clock();
    phase_ = Phase::CONNECTING;
}

// ---- Talking ---------------------------------------------------------------------------------------------------------

std::string NetRace::Message(Kind kind, const std::string& body) { return std::string(1, static_cast<char>(kind)) + body; }

void NetRace::Say(Kind kind, const std::string& body) {
    if (phase_ == Phase::LOBBY && !lines_.empty()) lines_.front()->Send(Message(kind, body));
}

void NetRace::Greet(size_t line, const std::string& body) {
    const nlohmann::json j = nlohmann::json::parse(body, nullptr, false);
    const auto said = [&j](const char* key) {
        const auto it = j.is_object() ? j.find(key) : j.end();
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    Line& from = *lines_[line];
    if (said("code") != code_) {
        // On the network of the house anybody may knock
        if (hosting_) from.Send(Message(REFUSED, "Esse código não está certo. Confirma os oito números."));
        std::vector<std::string> ignored;
        from.Move(Clock(), ignored);
        from.dead = true;
        if (hosting_ && ++wrong_codes_ >= 8) Fail("Escreveram muitos códigos errados. Cria a corrida outra vez, com um código novo.");
        return;
    }
    if (said("version") != version_) {
        const std::string why = "Os dois têm de ter a mesma versão do jogo: um tem a " + version_ + " e o outro a " + said("version") + ". Atualizem o mais antigo.";
        if (hosting_) {
            from.Send(Message(REFUSED, why));
            std::vector<std::string> ignored;
            from.Move(Clock(), ignored);
        }
        return Fail(why);
    }
    if (hosting_) from.Send(Message(HELLO, Greeting()));
    // Found: this is the way, the others are closed
    std::unique_ptr<Line> way = std::move(lines_[line]);
    lines_.clear();
    lines_.push_back(std::move(way));
    net::Close(listener_);
    through_server_ = lines_.front()->relay != nullptr;
    other_ = Person{said("name").substr(0, 48), said("device").substr(0, 32)};
    phase_ = Phase::LOBBY;
    heard_ = Clock();
    pinged_ = 0.0;
}

void NetRace::Hear(size_t line, const std::string& message) {
    if (message.empty()) return;
    const Kind kind = static_cast<Kind>(message[0]);
    const std::string body = message.substr(1);
    if (phase_ != Phase::LOBBY) {
        if (kind == HELLO) Greet(line, body);
        else if (kind == REFUSED && !hosting_) refusal_ = body;
        return;
    }
    heard_ = Clock();
    switch (kind) {
        case HELLO:
        case REFUSED: break;
        case BYE: Fail("O teu amigo saiu."); break;
        case PING: Say(PONG, Packed({Number(body, 0), Clock()})); break;
        case PONG: {
            // The quickest answer is the one that tells the time best
            const double now = Clock();
            const float round = static_cast<float>(now - Number(body, 0));
            if (round <= best_round_ || round_age_ == 0.0 || now - round_age_ > 12.0) {
                best_round_ = std::clamp(round, 0.0f, 5.0f);
                round_age_ = now;
                ahead_ = Number(body, 1) - (Number(body, 0) + now) * 0.5;
            }
            break;
        }
        case CAR:
            other_car_ = body;
            ++other_car_number_;
            break;
        case RULES:
            if (!hosting_) {
                rules_ = Rules{std::clamp(static_cast<int>(Number(body, 0)), 0, 2), static_cast<uint32_t>(Number(body, 1))};
                ready_ = false;  // it was for another race
            }
            break;
        case READY: other_ready_ = body == "1"; break;
        case GO:
            if (hosting_) break;
            ++race_;
            other_left_race_ = ready_ = other_ready_ = false;
            BackToLine(0);
            break;
        case STAGED:
            other_staged_ = true;
            break;
        case TREE:
            if (!hosting_) tree_at_ = Number(body, 0) - ahead_;
            break;
        case WHERE:
            // What was still on its way when the race started again is of no use
            if (body.empty() || body[0] != static_cast<char>(attempt_)) break;
            where_ = body.substr(1);
            where_new_ = true;
            break;
        case LEFT: other_left_race_ = true; break;
        case REACT: other_react_ = std::clamp(static_cast<int>(Number(body, 0)), 0, 5); break;
        case RESPECT: other_respect_ = true; break;
        case RETRY:
            // Both may ask for it at the same time, and it is the same one
            if (static_cast<int>(Number(body, 0)) != attempt_ + 1) break;
            BackToLine(attempt_ + 1);
            retry_new_ = true;
            break;
        case OUT: other_out_ = true; break;
    }
}

void NetRace::Update() {
    if (phase_ == Phase::IDLE || phase_ == Phase::FAILED) return;
    const double now = Clock();
    if (phase_ == Phase::WAITING && listener_ >= 0) {
        const intptr_t s = net::Accept(listener_);
        if (s >= 0) {
            auto line = std::make_unique<Line>();
            line->socket = s;
            line->open = true;
            line->since = now;
            lines_.push_back(std::move(line));
        }
    }
    for (size_t i = 0; i < lines_.size(); ++i) {
        const bool was_open = lines_[i]->open;
        std::vector<std::string> arrived;
        lines_[i]->Move(now, arrived);
        if (phase_ == Phase::CONNECTING && lines_[i]->open && !was_open) lines_[i]->Send(Message(HELLO, Greeting()));
        const Phase before = phase_;
        for (const std::string& message : arrived) {
            Hear(phase_ == Phase::LOBBY ? 0 : i, message);
            if (phase_ == Phase::FAILED) return;
        }
        if (phase_ != before) break;
    }

    if (phase_ == Phase::LOBBY) {
        if (lines_.front()->dead || now - heard_ > kSilence) return Fail(kGone);
        if (now - pinged_ > (round_age_ == 0.0 ? 0.25 : 1.0)) {
            pinged_ = now;
            Say(PING, Packed({now}));
        }
        // Only the host says when the tree starts, once both are at the line
        if (hosting_ && staged_ && other_staged_ && tree_at_ < 0.0) {
            tree_at_ = now + kTreeAfter;
            Say(TREE, Packed({tree_at_}));
        }
        return;
    }

    int answer = 0;
    bool room = false;
    for (const auto& line : lines_) {
        if (line->relay == nullptr) continue;
        answer = line->relay->Answer();
        room = line->open;
    }
    if (phase_ == Phase::WAITING) {
        server_ready_ = room;
        const auto over = [](const std::unique_ptr<Line>& l) { return l->dead; };
        const bool lost = !server_.empty() && std::any_of(lines_.begin(), lines_.end(), [](const std::unique_ptr<Line>& l) { return l->dead && l->relay != nullptr; });
        lines_.erase(std::remove_if(lines_.begin(), lines_.end(), over), lines_.end());
        if (lost) {
            if (answer == 409) {
                // Somebody else has this code: another one
                Forget();
                return OpenWithNewCode();
            }
            room_again_ = now + (answer == 101 ? 0.2 : 4.0);
        }
        if (room_again_ > 0.0 && now > room_again_) {
            room_again_ = 0.0;
            OpenRoom();
        }
        return;
    }
    const bool hope = std::any_of(lines_.begin(), lines_.end(), [](const std::unique_ptr<Line>& l) { return !l->dead; });
    if (hope && now - heard_ < kPatience) return;
    if (!refusal_.empty()) return Fail(std::string(refusal_));
    if (answer == 404 || answer == 101) return Fail("Não há nenhuma corrida com esse código. Confirma os números, e que o teu amigo ainda está à espera.");
    if (answer == 409) return Fail("Essa corrida já tem dois jogadores.");
    Fail(server_.empty() ? "Não encontrei o teu amigo. Confirma o código e que estão os dois no mesmo Wi-Fi." : "Não consegui ligar-me ao servidor nem encontrar o teu amigo neste Wi-Fi. Confirma o código e a ligação à internet.");
}

// ---- The lobby and the race ------------------------------------------------------------------------------------------

void NetRace::ShowCar(const std::string& car) {
    if (phase_ != Phase::LOBBY || car == my_car_) return;
    my_car_ = car;
    Say(CAR, car);
}

void NetRace::ShowRules(const Rules& rules) {
    if (!hosting_) return;
    rules_ = rules;
    other_ready_ = false;
    Say(RULES, Packed({static_cast<double>(rules.distance), static_cast<double>(rules.day)}));
}

void NetRace::SetReady(bool ready) {
    ready_ = ready;
    Say(READY, ready ? "1" : "0");
}

void NetRace::Start() {
    if (!hosting_ || !ready_ || !other_ready_) return;
    ++race_;
    other_left_race_ = ready_ = other_ready_ = false;
    BackToLine(0);
    Say(GO, "");
}

void NetRace::SayStaged() {
    if (staged_) return;
    staged_ = true;
    Say(STAGED, "");
}

bool NetRace::TreeIn(float& seconds) const {
    if (tree_at_ < 0.0) return false;
    seconds = static_cast<float>(tree_at_ - Clock());
    return true;
}

void NetRace::SayWhere(const std::string& news) { Say(WHERE, std::string(1, static_cast<char>(attempt_)) + news); }

void NetRace::BackToLine(int attempt) {
    attempt_ = attempt;
    staged_ = other_staged_ = where_new_ = retry_new_ = other_out_ = false;
    tree_at_ = -1.0;
}

void NetRace::Retry() {
    BackToLine(attempt_ + 1);
    Say(RETRY, Packed({static_cast<double>(attempt_)}));
}

bool NetRace::HearRetry() {
    const bool heard = retry_new_;
    retry_new_ = false;
    return heard;
}

void NetRace::SayOut() { Say(OUT, ""); }

bool NetRace::HearWhere(std::string& news) {
    if (!where_new_) return false;
    where_new_ = false;
    news = where_;
    return true;
}

void NetRace::LeaveRace() { Say(LEFT, ""); }

void NetRace::SendReaction(int id) {
    if (phase_ == Phase::LOBBY) Say(REACT, std::to_string(std::clamp(id, 0, 5)));
}

bool NetRace::HearReaction(int& out_id) {
    if (other_react_ < 0) return false;
    out_id = other_react_;
    other_react_ = -1;
    return true;
}

void NetRace::SendRespect() {
    if (phase_ == Phase::LOBBY) Say(RESPECT, "1");
}

bool NetRace::HearRespect() {
    if (!other_respect_) return false;
    other_respect_ = false;
    return true;
}

}  // namespace drag
