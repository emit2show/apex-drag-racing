// Kept away from raylib on purpose: the network headers of Windows use some of its names
#include "net_socket.h"

#include <algorithm>
#include <array>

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

namespace drag::net {

namespace {

#ifdef _WIN32
using Socket = SOCKET;
bool WouldBlock() {
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
void CloseHandleOf(Socket s) { closesocket(s); }
bool Unblock(Socket s) {
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}
bool Valid(Socket s) { return s != INVALID_SOCKET; }
bool Start() {
    static const bool ready = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}
#else
using Socket = int;
bool WouldBlock() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR; }
void CloseHandleOf(Socket s) { close(s); }
bool Unblock(Socket s) {
    const int flags = fcntl(s, F_GETFL, 0);
    return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
}
bool Valid(Socket s) { return s >= 0; }
bool Start() { return true; }
#endif

#if defined(MSG_NOSIGNAL) && !defined(__SWITCH__)
constexpr int kSendFlags = MSG_NOSIGNAL;  // the other side going away is not a reason to close the game
#else
constexpr int kSendFlags = 0;
#endif

int Ready(Socket s) {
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

// Races send little and often: every piece goes out at once instead of waiting for company
void Hurry(Socket s) {
    int on = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof(on));
}

sockaddr_in Place(uint32_t address, uint16_t port) {
    sockaddr_in at{};
    at.sin_family = AF_INET;
    at.sin_port = htons(port);
    at.sin_addr.s_addr = htonl(address);
    return at;
}

}  // namespace

bool Open() { return Start(); }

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
    CloseHandleOf(s);
    return address;
#endif
}

intptr_t Listen(uint16_t port) {
    const Socket s = socket(AF_INET, SOCK_STREAM, 0);
    if (!Valid(s)) return -1;
    int on = 1;
#ifndef _WIN32
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof(on));
#else
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&on), sizeof(on));
#endif
    const sockaddr_in here = Place(INADDR_ANY, port);
    if (bind(s, reinterpret_cast<const sockaddr*>(&here), sizeof(here)) != 0 || listen(s, 1) != 0 || !Unblock(s)) {
        CloseHandleOf(s);
        return -1;
    }
    return static_cast<intptr_t>(s);
}

intptr_t Accept(intptr_t listener) {
    const Socket s = accept(static_cast<Socket>(listener), nullptr, nullptr);
    if (!Valid(s)) return -1;
    if (!Unblock(s)) {
        CloseHandleOf(s);
        return -1;
    }
    Hurry(s);
    return static_cast<intptr_t>(s);
}

intptr_t Connect(uint32_t address, uint16_t port) {
    const Socket s = socket(AF_INET, SOCK_STREAM, 0);
    if (!Valid(s)) return -1;
    const sockaddr_in there = Place(address, port);
    if (!Unblock(s) || (connect(s, reinterpret_cast<const sockaddr*>(&there), sizeof(there)) != 0 && !WouldBlock())) {
        CloseHandleOf(s);
        return -1;
    }
    Hurry(s);
    return static_cast<intptr_t>(s);
}

int Connected(intptr_t s) { return Ready(static_cast<Socket>(s)); }

void Close(intptr_t& s) {
    if (s >= 0) CloseHandleOf(static_cast<Socket>(s));
    s = -1;
}

bool SendSome(intptr_t s, std::string& out) {
    size_t sent = 0;
    while (sent < out.size() && sent < (1u << 20)) {
        const auto n = send(static_cast<Socket>(s), out.data() + sent, static_cast<int>(std::min<size_t>(out.size() - sent, 65536)), kSendFlags);
        if (n <= 0) {
            if (n < 0 && WouldBlock()) break;
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    if (sent > 0) out.erase(0, sent);
    return true;
}

bool ReadSome(intptr_t s, std::string& in) {
    std::array<char, 16384> piece;
    for (int i = 0; i < 128; ++i) {
        const auto n = recv(static_cast<Socket>(s), piece.data(), static_cast<int>(piece.size()), 0);
        if (n < 0 && WouldBlock()) return true;
        if (n <= 0) return false;
        in.append(piece.data(), static_cast<size_t>(n));
    }
    return true;
}

}  // namespace drag::net
