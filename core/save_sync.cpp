// Kept away from raylib on purpose: the network headers of Windows use some of its names
#include "save_sync.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <random>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <ifaddrs.h>
#include <net/if.h>
#endif
#endif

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

#ifdef _WIN32
using Socket = SOCKET;
bool WouldBlock() {
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
void CloseHandleOf(intptr_t s) { closesocket(static_cast<Socket>(s)); }
bool Unblock(Socket s) {
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}
bool Valid(Socket s) { return s != INVALID_SOCKET; }
bool OpenNetwork() {
    static const bool ready = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}
#else
using Socket = int;
bool WouldBlock() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
void CloseHandleOf(intptr_t s) { close(static_cast<Socket>(s)); }
bool Unblock(Socket s) {
    const int flags = fcntl(s, F_GETFL, 0);
    return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
}
bool Valid(Socket s) { return s >= 0; }
bool OpenNetwork() { return true; }
#endif

#if defined(MSG_NOSIGNAL) && !defined(__SWITCH__)
constexpr int kSendFlags = MSG_NOSIGNAL;  // the other side going away is not a reason to close the game
#else
constexpr int kSendFlags = 0;
#endif

// 0 = still trying, 1 = connected, -1 = nobody there
int Connected(Socket s) {
#ifdef _WIN32
    fd_set can_write, broken;
    FD_ZERO(&can_write);
    FD_ZERO(&broken);
    FD_SET(s, &can_write);
    FD_SET(s, &broken);
    timeval none{0, 0};
    if (select(0, nullptr, &can_write, &broken, &none) <= 0) return 0;
    if (FD_ISSET(s, &broken)) return -1;
#else
    pollfd p{};
    p.fd = s;
    p.events = POLLOUT;
    if (poll(&p, 1, 0) <= 0) return 0;
#endif
    int error = 0;
    socklen_t size = sizeof(error);
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size) != 0) return -1;
    return error == 0 ? 1 : -1;
}

// Address of this device in the house, as a number that reads from left to right. 0 = no network
uint32_t OwnAddress() {
#ifdef __SWITCH__
    u32 address = 0;
    if (R_FAILED(nifmInitialize(NifmServiceType_User))) return 0;
    const bool ok = R_SUCCEEDED(nifmGetCurrentIpAddress(&address));
    nifmExit();
    return ok ? ntohl(address) : 0;
#else
#ifndef _WIN32
    // The Wi-Fi first: a phone also has an address for the mobile network, where nobody can reach it
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        uint32_t best = 0;
        int best_score = 0;
        for (const ifaddrs* i = list; i != nullptr; i = i->ifa_next) {
            if (i->ifa_addr == nullptr || i->ifa_addr->sa_family != AF_INET || (i->ifa_flags & IFF_UP) == 0 || (i->ifa_flags & IFF_LOOPBACK) != 0) continue;
            const uint32_t a = ntohl(reinterpret_cast<const sockaddr_in*>(i->ifa_addr)->sin_addr.s_addr);
            const std::string name = i->ifa_name != nullptr ? i->ifa_name : "";
            const bool at_home = (a >> 16) == 0xC0A8u || (a >> 24) == 10u || (a >> 20) == 0xAC1u;
            const int score = name.rfind("wl", 0) == 0 || name.rfind("ap", 0) == 0 || name.rfind("swlan", 0) == 0 ? 3 : ((name[0] == 'e' && at_home) ? 2 : (at_home && name.rfind("rmnet", 0) != 0 && name.rfind("tun", 0) != 0 ? 1 : 0));
            if (score > best_score) {
                best_score = score;
                best = a;
            }
        }
        freeifaddrs(list);
        if (best != 0) return best;
    }
#endif
    // The address the system would use to go out. Nothing is sent
    const Socket s = socket(AF_INET, SOCK_DGRAM, 0);
    if (!Valid(s)) return 0;
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(53);
    to.sin_addr.s_addr = htonl(0x08080808u);
    uint32_t address = 0;
    if (connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) == 0) {
        sockaddr_in me{};
        socklen_t size = sizeof(me);
        if (getsockname(s, reinterpret_cast<sockaddr*>(&me), &size) == 0) address = ntohl(me.sin_addr.s_addr);
    }
    CloseHandleOf(static_cast<intptr_t>(s));
    return address;
#endif
}

constexpr const char* kNoNetwork = "Este aparelho não está ligado a nenhuma rede. Liga-o ao Wi-Fi e tenta outra vez.";

}  // namespace

void SaveSync::Fail(const std::string& why) {
    Stop();
    problem_ = why;
    phase_ = Phase::FAILED;
}

void SaveSync::CloseLink() {
    if (link_ >= 0) CloseHandleOf(link_);
    link_ = -1;
    out_.clear();
    in_.clear();
    greeted_ = connected_ = false;
}

void SaveSync::Stop() {
    CloseLink();
    if (listener_ >= 0) CloseHandleOf(listener_);
    listener_ = -1;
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
    const uint32_t address = OpenNetwork() ? OwnAddress() : 0;
    if (address == 0) return Fail(kNoNetwork);

    const Socket s = socket(AF_INET, SOCK_STREAM, 0);
    if (!Valid(s)) return Fail(kNoNetwork);
    listener_ = static_cast<intptr_t>(s);
    int on = 1;
#ifndef _WIN32
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof(on));
#else
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&on), sizeof(on));
#endif
    sockaddr_in here{};
    here.sin_family = AF_INET;
    here.sin_port = htons(kPort);
    here.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, reinterpret_cast<const sockaddr*>(&here), sizeof(here)) != 0 || listen(s, 1) != 0 || !Unblock(s)) return Fail("Não consegui abrir a ligação neste aparelho. Fecha o jogo, abre-o outra vez e tenta de novo.");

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
    const uint32_t mine = OpenNetwork() ? OwnAddress() : 0;
    if (mine == 0) return Fail(kNoNetwork);

    const Socket s = socket(AF_INET, SOCK_STREAM, 0);
    if (!Valid(s) || !Unblock(s)) return Fail(kNoNetwork);
    link_ = static_cast<intptr_t>(s);
    sockaddr_in there{};
    there.sin_family = AF_INET;
    there.sin_port = htons(kPort);
    there.sin_addr.s_addr = htonl((mine & 0xFFFF0000u) | (number / kSecrets));
    heard_ = Clock::now();
    phase_ = Phase::CONNECTING;
    if (connect(s, reinterpret_cast<const sockaddr*>(&there), sizeof(there)) != 0 && !WouldBlock()) Fail("Não encontrei o outro aparelho. Confirma o código e que estão os dois na mesma rede.");
}

void SaveSync::Send(Kind kind, const std::string& body) {
    out_.append(kMagic.data(), kMagic.size());
    out_ += static_cast<char>(kind);
    const uint32_t size = static_cast<uint32_t>(body.size());
    for (int shift = 24; shift >= 0; shift -= 8) out_ += static_cast<char>((size >> shift) & 0xFFu);
    out_ += body;
}

void SaveSync::Accept() {
    const Socket s = accept(static_cast<Socket>(listener_), nullptr, nullptr);
    if (!Valid(s)) return;
    if (!Unblock(s)) {
        CloseHandleOf(static_cast<intptr_t>(s));
        return;
    }
    link_ = static_cast<intptr_t>(s);
    heard_ = spoke_ = Clock::now();
}

bool SaveSync::Move() {
    const Socket s = static_cast<Socket>(link_);
    // As much as the network takes now, and the rest in the next frames
    size_t sent = 0;
    while (sent < out_.size() && sent < (1u << 20)) {
        const auto n = send(s, out_.data() + sent, static_cast<int>(std::min<size_t>(out_.size() - sent, 65536)), kSendFlags);
        if (n <= 0) {
            if (n < 0 && WouldBlock()) break;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    if (sent > 0) out_.erase(0, sent);

    std::array<char, 16384> piece;
    for (int i = 0; i < 128; ++i) {
        const auto n = recv(s, piece.data(), static_cast<int>(piece.size()), 0);
        if (n < 0 && WouldBlock()) return true;
        if (n <= 0) return false;
        in_.append(piece.data(), static_cast<size_t>(n));
        heard_ = Clock::now();
    }
    return true;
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
        if (listener_ >= 0) CloseHandleOf(listener_);
        listener_ = -1;
        return;
    }
    if (phase_ == Phase::CONNECTING && !connected_) {
        const int state = Connected(static_cast<Socket>(link_));
        if (state < 0 || now - heard_ > kPatience) return Fail("Não encontrei o outro aparelho. Confirma o código e que estão os dois na mesma rede.");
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
