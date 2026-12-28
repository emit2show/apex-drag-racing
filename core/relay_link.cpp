// Kept away from raylib on purpose: the network headers of Windows use some of its names
#include "relay_link.h"
#include "background.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0602
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0602
#endif
#include <windows.h>
#include <winhttp.h>
#elif defined(__ANDROID__)
#include "jni_scope.h"
#elif defined(__SWITCH__) || defined(APEX_CURL)
#define APEX_RELAY_CURL
#include <curl/curl.h>
#include <poll.h>
#endif

namespace drag {

namespace {

constexpr auto kQuiet = std::chrono::seconds(20);    // a connection that says nothing for long is cut by the routers on the way
constexpr size_t kLargest = 1024u * 1024u;
constexpr int kConnectMs = 10000;

std::atomic<int> g_talking{0};

#if !defined(_WIN32)
// The WebSocket itself, over any stream of bytes: a greeting in HTTP and then small frames, masked on the way out
class FramedPipe : public RelayLink::Pipe {
public:
    int Open(const std::string& server, const std::string& path) override {
        const bool plain = server.rfind("ws://", 0) == 0;
        std::string name = plain ? server.substr(5) : server;
        int port = plain ? 80 : 443;
        if (const size_t colon = name.find(':'); colon != std::string::npos) {
            port = std::atoi(name.c_str() + colon + 1);
            name.resize(colon);
        }
        if (!Dial(name, port, !plain)) return 0;
        std::string key;
        constexpr char kLetters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 21; ++i) key += kLetters[dice_() % 64];
        key += "A==";  // sixteen bytes of anything, in base 64
        const std::string hello = "GET " + path + " HTTP/1.1\r\nHost: " + name + (plain ? ":" + std::to_string(port) : "") +
                                  "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " + key + "\r\nUser-Agent: ApexDragRacing\r\n\r\n";
        if (!Put(hello.data(), hello.size())) return 0;
        size_t end = std::string::npos;
        while ((end = in_.find("\r\n\r\n")) == std::string::npos) {
            if (in_.size() > 16384 || !More()) return 0;
        }
        int answer = 0;
        if (std::sscanf(in_.c_str(), "HTTP/1.%*d %d", &answer) != 1) return 0;
        in_.erase(0, end + 4);
        return answer;
    }

    bool Send(const std::string& message) override { return Frame(0x2, message); }
    bool KeepAlive() override { return Frame(0x9, std::string()); }

    bool Receive(std::string& message) override {
        message.clear();
        for (;;) {
            if (!Have(2)) return false;
            const auto byte = [this](size_t i) { return static_cast<uint8_t>(in_[i]); };
            const bool last = (byte(0) & 0x80) != 0;
            const int kind = byte(0) & 0x0F;
            const bool masked = (byte(1) & 0x80) != 0;
            uint64_t size = byte(1) & 0x7F;
            size_t head = 2;
            if (size >= 126) {
                const size_t wide = size == 126 ? 2 : 8;
                if (!Have(head + wide)) return false;
                size = 0;
                for (size_t i = 0; i < wide; ++i) size = size << 8 | byte(head + i);
                head += wide;
            }
            if (masked) head += 4;
            if (size > kLargest || message.size() + size > kLargest || !Have(head + static_cast<size_t>(size))) return false;
            std::string body = in_.substr(head, static_cast<size_t>(size));
            if (masked) {
                for (size_t i = 0; i < body.size(); ++i) body[i] = static_cast<char>(body[i] ^ in_[head - 4 + i % 4]);
            }
            in_.erase(0, head + static_cast<size_t>(size));
            if (kind == 0x8) return false;
            if (kind == 0x9 && !Frame(0xA, body)) return false;
            if (kind >= 0x8) continue;
            message += body;
            if (last) return true;
        }
    }

protected:
    virtual bool Dial(const std::string& name, int port, bool secure) = 0;
    virtual bool Put(const char* data, size_t size) = 0;       // all of it, or false
    virtual int Get(char* data, size_t size) = 0;              // waits for something. 0 or less when it is over

private:
    bool More() {
        std::array<char, 8192> piece;
        const int n = Get(piece.data(), piece.size());
        if (n <= 0) return false;
        in_.append(piece.data(), static_cast<size_t>(n));
        return true;
    }
    bool Have(size_t size) {
        while (in_.size() < size) {
            if (!More()) return false;
        }
        return true;
    }
    bool Frame(int kind, const std::string& body) {
        std::string f(1, static_cast<char>(0x80 | kind));
        const size_t size = body.size();
        if (size < 126) {
            f += static_cast<char>(0x80 | size);
        } else {
            const int wide = size < 65536 ? 2 : 8;
            f += static_cast<char>(0x80 | (wide == 2 ? 126 : 127));
            for (int i = wide - 1; i >= 0; --i) f += static_cast<char>((static_cast<uint64_t>(size) >> (8 * i)) & 0xFF);
        }
        // Both threads may have something to say: the answer to a ping and the news of the race
        const std::lock_guard<std::mutex> lock(sending_);
        const uint32_t mask = dice_();
        for (int i = 0; i < 4; ++i) f += static_cast<char>((mask >> (8 * i)) & 0xFF);
        const size_t head = f.size();
        f += body;
        for (size_t i = 0; i < size; ++i) f[head + i] = static_cast<char>(f[head + i] ^ static_cast<char>((mask >> (8 * (i % 4))) & 0xFF));
        return Put(f.data(), f.size());
    }

    std::mt19937 dice_{AnyNumber()};
    std::mutex sending_;
    std::string in_;
};
#endif

#ifdef APEX_RELAY_CURL
class CurlPipe final : public FramedPipe {
public:
    ~CurlPipe() override {
        if (curl_ != nullptr) curl_easy_cleanup(curl_);
    }
    void Shut() override { stop_ = true; }

protected:
    bool Dial(const std::string& name, int port, bool secure) override {
        curl_ = curl_easy_init();
        if (curl_ == nullptr) return false;
        curl_easy_setopt(curl_, CURLOPT_URL, ((secure ? "https://" : "http://") + name + ":" + std::to_string(port) + "/").c_str());
        curl_easy_setopt(curl_, CURLOPT_CONNECT_ONLY, 1L);
        curl_easy_setopt(curl_, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1));
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYHOST, 2L);
#ifdef __SWITCH__
        curl_easy_setopt(curl_, CURLOPT_CAINFO, "romfs:/cacert.pem");
        curl_easy_setopt(curl_, CURLOPT_IPRESOLVE, static_cast<long>(CURL_IPRESOLVE_V4));
#endif
        if (!secure) curl_easy_setopt(curl_, CURLOPT_PROXY, "");
        curl_easy_setopt(curl_, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl_, CURLOPT_TCP_NODELAY, 1L);
        curl_easy_setopt(curl_, CURLOPT_CONNECTTIMEOUT_MS, static_cast<long>(kConnectMs));
        curl_easy_setopt(curl_, CURLOPT_XFERINFOFUNCTION, &CurlPipe::GiveUp);
        curl_easy_setopt(curl_, CURLOPT_XFERINFODATA, this);
        curl_easy_setopt(curl_, CURLOPT_NOPROGRESS, 0L);
        return curl_easy_perform(curl_) == CURLE_OK && curl_easy_getinfo(curl_, CURLINFO_ACTIVESOCKET, &socket_) == CURLE_OK && socket_ != CURL_SOCKET_BAD;
    }
    bool Put(const char* data, size_t size) override {
        size_t done = 0;
        while (done < size && !stop_) {
            size_t n = 0;
            CURLcode r;
            {
                const std::lock_guard<std::mutex> lock(using_);
                r = curl_easy_send(curl_, data + done, size - done, &n);
            }
            if (r == CURLE_AGAIN) Wait(POLLOUT, 20);
            else if (r != CURLE_OK) return false;
            done += n;
        }
        return done == size;
    }
    int Get(char* data, size_t size) override {
        while (!stop_) {
            size_t n = 0;
            CURLcode r;
            {
                const std::lock_guard<std::mutex> lock(using_);
                r = curl_easy_recv(curl_, data, size, &n);
            }
            if (r == CURLE_OK) return static_cast<int>(n);
            if (r != CURLE_AGAIN) return -1;
            Wait(POLLIN, 100);
        }
        return -1;
    }

private:
    static int GiveUp(void* self, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return static_cast<CurlPipe*>(self)->stop_ ? 1 : 0; }
    void Wait(short what, int ms) const {
        pollfd p{};
        p.fd = static_cast<int>(socket_);
        p.events = what;
        poll(&p, 1, ms);
    }

    CURL* curl_ = nullptr;
    curl_socket_t socket_ = CURL_SOCKET_BAD;
    std::mutex using_;      // one connection of curl does one thing at a time
    std::atomic<bool> stop_{false};
};
#endif

#ifdef __ANDROID__
// Through Java, that knows the certificates of the phone
class JavaPipe final : public FramedPipe {
public:
    ~JavaPipe() override {
        JniScope j;
        if (!j.Ok()) return;
        for (jobject o : {socket_, in_, out_}) {
            if (o != nullptr) j->DeleteGlobalRef(o);
        }
    }
    void Shut() override {
        JniScope j;
        const std::lock_guard<std::mutex> lock(socket_mutex_);
        stop_ = true;
        if (!j.Ok() || socket_ == nullptr) return;
        j->CallVoidMethod(socket_, j.Method("java/net/Socket", "close", "()V"));
        j.Failed();
    }

protected:
    bool Dial(const std::string& name, int port, bool secure) override {
        JniScope j;
        if (!j.Ok()) return false;
        const jclass plain_class = j->FindClass("java/net/Socket");
        jobject plain = j->NewObject(plain_class, j->GetMethodID(plain_class, "<init>", "()V"));
        if (j.Failed() || plain == nullptr || !Hold(j, plain)) return false;
        const jclass place_class = j->FindClass("java/net/InetSocketAddress");
        jobject place = j->NewObject(place_class, j->GetMethodID(place_class, "<init>", "(Ljava/lang/String;I)V"), j.Text(name), static_cast<jint>(port));
        if (j.Failed()) return false;
        j->CallVoidMethod(plain, j->GetMethodID(plain_class, "connect", "(Ljava/net/SocketAddress;I)V"), place, static_cast<jint>(kConnectMs));
        if (j.Failed()) return false;
        j->CallVoidMethod(plain, j->GetMethodID(plain_class, "setTcpNoDelay", "(Z)V"), JNI_TRUE);
        if (j.Failed()) return false;
        jobject used = plain;
        if (secure) {
            const jclass factory_class = j->FindClass("javax/net/ssl/SSLSocketFactory");
            jobject factory = j->CallStaticObjectMethod(factory_class, j->GetStaticMethodID(factory_class, "getDefault", "()Ljavax/net/SocketFactory;"));
            if (j.Failed() || factory == nullptr) return false;
            used = j->CallObjectMethod(factory, j->GetMethodID(factory_class, "createSocket", "(Ljava/net/Socket;Ljava/lang/String;IZ)Ljava/net/Socket;"), plain, j.Text(name), static_cast<jint>(port), JNI_TRUE);
            if (j.Failed() || used == nullptr || !Hold(j, used)) return false;
            j->CallVoidMethod(used, j.Method("javax/net/ssl/SSLSocket", "startHandshake", "()V"));
            if (j.Failed()) return false;
            // The certificate is good, but it also has to be of this server
            const jclass https = j->FindClass("javax/net/ssl/HttpsURLConnection");
            jobject verifier = j->CallStaticObjectMethod(https, j->GetStaticMethodID(https, "getDefaultHostnameVerifier", "()Ljavax/net/ssl/HostnameVerifier;"));
            jobject session = j->CallObjectMethod(used, j.Method("javax/net/ssl/SSLSocket", "getSession", "()Ljavax/net/ssl/SSLSession;"));
            if (j.Failed() || verifier == nullptr) return false;
            const jboolean right = j->CallBooleanMethod(verifier, j.Method("javax/net/ssl/HostnameVerifier", "verify", "(Ljava/lang/String;Ljavax/net/ssl/SSLSession;)Z"), j.Text(name), session);
            if (j.Failed() || right != JNI_TRUE) return false;
        }
        jobject in = j->CallObjectMethod(used, j->GetMethodID(plain_class, "getInputStream", "()Ljava/io/InputStream;"));
        if (j.Failed() || in == nullptr) return false;
        jobject out = j->CallObjectMethod(used, j->GetMethodID(plain_class, "getOutputStream", "()Ljava/io/OutputStream;"));
        if (j.Failed() || out == nullptr) return false;
        in_ = j->NewGlobalRef(in);
        out_ = j->NewGlobalRef(out);
        read_ = j.Method("java/io/InputStream", "read", "([B)I");
        write_ = j.Method("java/io/OutputStream", "write", "([B)V");
        flush_ = j.Method("java/io/OutputStream", "flush", "()V");
        return true;
    }
    bool Put(const char* data, size_t size) override {
        JniScope j;
        if (!j.Ok()) return false;
        const jbyteArray bytes = j->NewByteArray(static_cast<jsize>(size));
        if (bytes == nullptr) return false;
        j->SetByteArrayRegion(bytes, 0, static_cast<jsize>(size), reinterpret_cast<const jbyte*>(data));
        j->CallVoidMethod(out_, write_, bytes);
        if (j.Failed()) return false;
        j->CallVoidMethod(out_, flush_);
        return !j.Failed();
    }
    int Get(char* data, size_t size) override {
        JniScope j;
        if (!j.Ok()) return -1;
        const jbyteArray bytes = j->NewByteArray(static_cast<jsize>(size));
        if (bytes == nullptr) return -1;
        const jint n = j->CallIntMethod(in_, read_, bytes);
        if (j.Failed() || n <= 0) return -1;
        j->GetByteArrayRegion(bytes, 0, n, reinterpret_cast<jbyte*>(data));
        return n;
    }

private:
    // What Shut() closes. False when somebody has already given up
    bool Hold(JniScope& j, jobject socket) {
        const std::lock_guard<std::mutex> lock(socket_mutex_);
        if (socket_ != nullptr) j->DeleteGlobalRef(socket_);
        socket_ = j->NewGlobalRef(socket);
        return !stop_;
    }

    std::mutex socket_mutex_;
    bool stop_ = false;
    jobject socket_ = nullptr, in_ = nullptr, out_ = nullptr;
    jmethodID read_ = nullptr, write_ = nullptr, flush_ = nullptr;
};
#endif

#ifdef _WIN32
// Windows has all of it made
class WinPipe final : public RelayLink::Pipe {
public:
    ~WinPipe() override { CloseAll(); }

    int Open(const std::string& server, const std::string& path) override {
        const bool plain = server.rfind("ws://", 0) == 0;
        std::string name = plain ? server.substr(5) : server;
        INTERNET_PORT port = plain ? INTERNET_DEFAULT_HTTP_PORT : INTERNET_DEFAULT_HTTPS_PORT;
        if (const size_t colon = name.find(':'); colon != std::string::npos) {
            port = static_cast<INTERNET_PORT>(std::atoi(name.c_str() + colon + 1));
            name.resize(colon);
        }
        const auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
        if (!Keep(session_, WinHttpOpen(L"ApexDragRacing", plain ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0))) return 0;
        WinHttpSetTimeouts(session_, kConnectMs, kConnectMs, kConnectMs, kConnectMs);
        if (!Keep(connection_, WinHttpConnect(session_, wide(name).c_str(), port, 0))) return 0;
        if (!Keep(request_, WinHttpOpenRequest(connection_, L"GET", wide(path).c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, plain ? 0 : WINHTTP_FLAG_SECURE))) return 0;
        if (!WinHttpSetOption(request_, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0)) return 0;
        if (!WinHttpSendRequest(request_, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request_, nullptr)) return 0;
        DWORD answer = 0, size = sizeof(answer);
        if (!WinHttpQueryHeaders(request_, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &answer, &size, WINHTTP_NO_HEADER_INDEX)) return 0;
        if (answer != 101) return static_cast<int>(answer);
        // From here on it may be quiet for as long as it takes a friend to arrive
        DWORD forever = 0;
        WinHttpSetOption(request_, WINHTTP_OPTION_RECEIVE_TIMEOUT, &forever, sizeof(forever));
        return Keep(socket_, WinHttpWebSocketCompleteUpgrade(request_, 0)) ? 101 : 0;
    }
    bool Send(const std::string& message) override {
        return WinHttpWebSocketSend(socket_, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, const_cast<char*>(message.data()), static_cast<DWORD>(message.size())) == NO_ERROR;
    }
    bool KeepAlive() override { return true; }     // it does this by itself
    bool Receive(std::string& message) override {
        message.clear();
        std::array<char, 8192> piece;
        for (;;) {
            DWORD n = 0;
            WINHTTP_WEB_SOCKET_BUFFER_TYPE kind = WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE;
            if (WinHttpWebSocketReceive(socket_, piece.data(), static_cast<DWORD>(piece.size()), &n, &kind) != NO_ERROR || kind == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) return false;
            message.append(piece.data(), n);
            if (message.size() > kLargest) return false;
            if (kind == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE || kind == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) return true;
        }
    }
    void Shut() override { CloseAll(); }

private:
    bool Keep(HINTERNET& place, HINTERNET handle) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_ && handle != nullptr) {
            WinHttpCloseHandle(handle);
            return false;
        }
        place = handle;
        return handle != nullptr;
    }
    void CloseAll() {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) return;
        closed_ = true;
        for (HINTERNET h : {socket_, request_, connection_, session_}) {
            if (h != nullptr) WinHttpCloseHandle(h);
        }
    }

    std::mutex mutex_;
    bool closed_ = false;
    HINTERNET session_ = nullptr, connection_ = nullptr, request_ = nullptr, socket_ = nullptr;
};
#endif

}  // namespace

std::unique_ptr<RelayLink::Pipe> RelayLink::MakePipe() {
#if defined(_WIN32)
    return std::make_unique<WinPipe>();
#elif defined(__ANDROID__)
    return std::make_unique<JavaPipe>();
#elif defined(APEX_RELAY_CURL)
    return std::make_unique<CurlPipe>();
#else
    return nullptr;
#endif
}

bool RelayLink::Possible() {
#if defined(_WIN32) || defined(__ANDROID__) || defined(APEX_RELAY_CURL)
    return true;
#else
    return false;
#endif
}

void RelayLink::Write(Shared& s) {
    for (;;) {
        std::string message;
        bool something = false;
        {
            std::unique_lock<std::mutex> lock(s.mutex);
            s.wake.wait_for(lock, kQuiet, [&s] { return s.stop.load() || !s.out.empty(); });
            if (!s.out.empty()) {
                message = std::move(s.out.front());
                s.out.pop_front();
                something = true;
            } else if (s.stop) {
                // The last words were said: now it can close
                s.pipe->Shut();
                return;
            }
        }
        if (!(something ? s.pipe->Send(message) : s.pipe->KeepAlive())) {
            s.stop = true;
            s.pipe->Shut();
            return;
        }
    }
}

void RelayLink::Talk(const std::shared_ptr<Shared>& s, const std::string& server, const std::string& path) {
#ifdef __ANDROID__
    const JniScope attached;    // once for the whole life of the thread
#endif
    s->answer = s->pipe->Open(server, path);
    if (s->answer == 101 && !s->stop) {
        s->state = State::OPEN;
        const bool writing = InBackground([s] {
            {
#ifdef __ANDROID__
                const JniScope attached_too;
#endif
                Write(*s);
            }
            const std::lock_guard<std::mutex> lock(s->mutex);
            s->written = true;
            s->wake.notify_all();
        });
        if (!writing) s->pipe->Shut();
        std::string message;
        while (s->pipe->Receive(message)) {
            const std::lock_guard<std::mutex> lock(s->mutex);
            s->in.push_back(std::move(message));
        }
        {
            const std::lock_guard<std::mutex> lock(s->mutex);
            s->stop = true;
            s->out.clear();
        }
        s->pipe->Shut();
        s->wake.notify_all();
        std::unique_lock<std::mutex> lock(s->mutex);
        s->wake.wait(lock, [&] { return s->written || !writing; });
    }
    s->state = State::CLOSED;
}

RelayLink::RelayLink(const std::string& server, const std::string& path) : shared_(std::make_shared<Shared>()) {
    shared_->pipe = MakePipe();
    if (shared_->pipe == nullptr) {
        shared_->state = State::CLOSED;
        return;
    }
    ++g_talking;
    const bool started = InBackground([s = shared_, server, path] {
        Talk(s, server, path);
        --g_talking;
    });
    if (!started) {
        --g_talking;
        shared_->state = State::CLOSED;
    }
}

RelayLink::~RelayLink() {
    if (shared_->pipe == nullptr) return;
    // With a conversation going, what is still to be said goes first
    const bool talking = shared_->state == State::OPEN;
    {
        const std::lock_guard<std::mutex> lock(shared_->mutex);
        shared_->stop = true;
    }
    if (!talking) shared_->pipe->Shut();
    shared_->wake.notify_all();
}

void RelayLink::WaitForAll() {
    for (int i = 0; i < 300 && g_talking > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    TidyBackground();
}

void RelayLink::Send(const std::string& message) {
    {
        const std::lock_guard<std::mutex> lock(shared_->mutex);
        shared_->out.push_back(message);
    }
    shared_->wake.notify_all();
}

bool RelayLink::Next(std::string& message) {
    const std::lock_guard<std::mutex> lock(shared_->mutex);
    if (shared_->in.empty()) return false;
    message = std::move(shared_->in.front());
    shared_->in.pop_front();
    return true;
}

}  // namespace drag
