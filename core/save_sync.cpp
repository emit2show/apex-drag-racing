#include "save_sync.h"
#include "net_socket.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <random>

namespace drag {

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint16_t kPort = 40402;
constexpr uint32_t kSecrets = 1525;             // 65536 addresses times this many secrets fit in eight digits
constexpr size_t kLargest = 32u * 1024u * 1024u;
constexpr std::array<char, 4> kMagic = {'A', 'P', 'X', '1'};
constexpr size_t kHeader = kMagic.size() + 1 + 4;
constexpr auto kSilence = std::chrono::seconds(15);
constexpr auto kHeartbeat = std::chrono::seconds(3);
constexpr auto kPatience = std::chrono::seconds(7);

constexpr const char* kNobody = "Não encontrei o outro aparelho. Confirma o código e que estão os dois na mesma rede.";
constexpr const char* kNoNetwork = "Este aparelho não está ligado a nenhuma rede. Liga-o ao Wi-Fi e tenta outra vez.";

}  // namespace

void SaveSync::Fail(const std::string& why) {
    Stop();
    problem_ = why;
    phase_ = Phase::FAILED;
}

void SaveSync::CloseLink() {
    net::Close(link_);
    out_.clear();
    in_.clear();
    greeted_ = connected_ = false;
}

void SaveSync::Stop() {
    CloseLink();
    net::Close(listener_);
    phase_ = Phase::IDLE;
}

std::string SaveSync::Greeting() const { return nlohmann::json{{"code", code_}, {"version", version_}, {"device", device_}}.dump(); }

void SaveSync::Host(const std::string& game, const std::string& version, const std::string& device) {
    Stop();
    hosting_ = true;
    game_ = game;
    version_ = version;
    device_ = device;
    other_game_.clear();
    wrong_codes_ = 0;
    const uint32_t address = net::Open() ? net::OwnAddress() : 0;
    if (address == 0) return Fail(kNoNetwork);

    listener_ = net::Listen(kPort);
    if (listener_ < 0) return Fail("Não consegui abrir a ligação neste aparelho. Fecha o jogo, abre-o outra vez e tenta de novo.");

    std::random_device dice;
    const uint32_t number = (address & 0xFFFFu) * kSecrets + dice() % kSecrets;
    code_ = std::to_string(number);
    code_.insert(0, static_cast<size_t>(kCodeDigits) - code_.size(), '0');
    phase_ = Phase::WAITING;
}

void SaveSync::Join(const std::string& code, const std::string& game, const std::string& version, const std::string& device) {
    Stop();
    hosting_ = false;
    game_ = game;
    version_ = version;
    device_ = device;
    code_ = code;
    other_game_.clear();
    const bool digits = code.size() == static_cast<size_t>(kCodeDigits) && std::all_of(code.begin(), code.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    const uint32_t number = digits ? static_cast<uint32_t>(std::stoul(code)) : 0xFFFFFFFFu;
    if (number / kSecrets > 0xFFFFu) return Fail("Esse código não existe. Confirma os oito números no outro aparelho.");
    const uint32_t mine = net::Open() ? net::OwnAddress() : 0;
    if (mine == 0) return Fail(kNoNetwork);

    link_ = net::Connect((mine & 0xFFFF0000u) | (number / kSecrets), kPort);
    if (link_ < 0) return Fail(kNobody);
    heard_ = Clock::now();
    phase_ = Phase::CONNECTING;
}

void SaveSync::Send(Kind kind, const std::string& body) {
    out_.append(kMagic.data(), kMagic.size());
    out_ += static_cast<char>(kind);
    const uint32_t size = static_cast<uint32_t>(body.size());
    for (int shift = 24; shift >= 0; shift -= 8) out_ += static_cast<char>((size >> shift) & 0xFFu);
    out_ += body;
}

void SaveSync::Accept() {
    link_ = net::Accept(listener_);
    if (link_ >= 0) heard_ = spoke_ = Clock::now();
}

bool SaveSync::Move() {
    if (!net::SendSome(link_, out_)) return false;
    const size_t before = in_.size();
    const bool there = net::ReadSome(link_, in_);
    if (in_.size() > before) heard_ = Clock::now();
    return there;
}

void SaveSync::Decide(bool host_stays) {
    kept_mine_ = host_stays == hosting_;
    phase_ = Phase::DONE;
}

void SaveSync::Choose(bool keep_mine) {
    if (phase_ != Phase::CHOOSING) return;
    // Only the one that showed the code decides, so that two answers at the same time cannot cross
    const bool host_stays = keep_mine == hosting_;
    if (!hosting_) return Send(CHOICE, host_stays ? "H" : "J");
    Send(DECISION, host_stays ? "H" : "J");
    Decide(host_stays);
}

void SaveSync::Handle(Kind kind, const std::string& body) {
    const bool trading = phase_ == Phase::TRADING;
    if (kind == HELLO && !greeted_) {
        const nlohmann::json j = nlohmann::json::parse(body, nullptr, false);
        const auto said = [&j](const char* key) {
            const auto it = j.is_object() ? j.find(key) : j.end();
            return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
        };
        const std::string code = said("code"), version = said("version");
        if (code != code_) {
            if (!hosting_) return Fail("Esse aparelho não é o do código.");
            Send(REFUSED, "Esse código não está certo. Confirma os oito números no outro aparelho.");
            Move();
            CloseLink();
            if (++wrong_codes_ >= 5) Fail("Escreveram cinco códigos errados. Pede um código novo.");
            return;
        }
        if (version != version_) {
            const std::string why = "Os dois aparelhos têm de ter a mesma versão do jogo: um tem a " + version_ + " e o outro a " + version + ". Atualiza o mais antigo.";
            if (hosting_) {
                Send(REFUSED, why);
                Move();
            }
            return Fail(why);
        }
        greeted_ = true;
        other_device_ = said("device");
        phase_ = Phase::TRADING;
        if (hosting_) Send(HELLO, Greeting());
        Send(GAME, game_);
    } else if (kind == REFUSED && !hosting_) {
        Fail(body);
    } else if (kind == GAME && trading) {
        other_game_ = body;
        phase_ = Phase::CHOOSING;
    } else if (kind == CHOICE && hosting_ && phase_ == Phase::CHOOSING) {
        Send(DECISION, body);
        Decide(body == "H");
    } else if (kind == DECISION && !hosting_ && phase_ == Phase::CHOOSING) {
        Decide(body == "H");
    }
}

void SaveSync::Update() {
    if (phase_ == Phase::IDLE || phase_ == Phase::FAILED) return;
    const auto now = Clock::now();
    if (phase_ == Phase::DONE) {
        // The decision may still be on its way: the one that took it only hangs up after the other side does
        if (link_ >= 0 && (!Move() || (!hosting_ && out_.empty()) || now - heard_ > kPatience)) CloseLink();
        net::Close(listener_);
        return;
    }
    if (phase_ == Phase::CONNECTING && !connected_) {
        const int state = net::Connected(link_);
        if (state < 0 || now - heard_ > kPatience) return Fail(kNobody);
        if (state == 0) return;
        connected_ = true;
        heard_ = spoke_ = now;
        Send(HELLO, Greeting());
    }
    if (hosting_ && link_ < 0) Accept();
    if (link_ < 0) return;

    if (now - spoke_ > kHeartbeat) {
        spoke_ = now;
        Send(ALIVE, "");
    }
    const bool there = Move();
    while (link_ >= 0 && in_.size() >= kHeader) {
        uint32_t size = 0;
        for (size_t i = 0; i < 4; ++i) size = size << 8 | static_cast<unsigned char>(in_[kMagic.size() + 1 + i]);
        const bool ours = std::equal(kMagic.begin(), kMagic.end(), in_.begin());
        if (!ours || size > kLargest || (!greeted_ && size > 4096)) {
            if (hosting_ && !greeted_) return CloseLink();  // some other program knocking on the door
            return Fail("O outro aparelho respondeu de uma forma que não percebi.");
        }
        if (in_.size() < kHeader + size) break;
        const Kind kind = static_cast<Kind>(in_[kMagic.size()]);
        const std::string body = in_.substr(kHeader, size);
        in_.erase(0, kHeader + size);
        Handle(kind, body);
        if (phase_ == Phase::DONE || phase_ == Phase::FAILED) return;
    }
    if (link_ >= 0 && (!there || now - heard_ > kSilence)) {
        if (hosting_ && !greeted_) return CloseLink();
        Fail("A ligação perdeu-se antes de a escolha chegar. Neste aparelho não mudou nada.");
    }
}

}  // namespace drag
