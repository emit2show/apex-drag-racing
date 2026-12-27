#include "ota_updater.h"

#include <nlohmann/json.hpp>
#include <raylib.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

#ifdef __SWITCH__
#include <curl/curl.h>
#include <switch.h>
#endif

#ifdef __ANDROID__
#include <android_native_app_glue.h>
#include <jni.h>
#include <thread>
extern "C" struct android_app* GetAndroidApp(void);
#endif

namespace drag {

namespace {

std::array<int, 3> ParseVersion(const std::string& tag) {
    std::array<int, 3> v{0, 0, 0};
    const size_t start = tag.find_first_of("0123456789");
    if (start != std::string::npos) std::sscanf(tag.c_str() + start, "%d.%d.%d", &v[0], &v[1], &v[2]);
    return v;
}

// What is new in the first version of the release description, without Markdown marks: as much as fits in the window
std::string SummarizeNotes(const std::string& body) {
    std::string out;
    constexpr size_t kMaxLength = 420;
    size_t pos = 0;
    while (pos < body.size()) {
        size_t end = body.find('\n', pos);
        if (end == std::string::npos) end = body.size();
        std::string line = body.substr(pos, end - pos);
        pos = end + 1;
        line.erase(std::remove_if(line.begin(), line.end(), [](char c) { return c == '\r' || c == '*' || c == '`' || c == '#'; }), line.end());
        const size_t first = line.find_first_not_of(' ');
        if (first == std::string::npos) continue;
        line.erase(0, first);
        if (line[0] != '-') {
            if (out.empty()) continue;
            break;  // the title of an older version
        }
        if (!out.empty() && out.size() + line.size() > kMaxLength) break;
        if (!out.empty()) out += '\n';
        out += line;
    }
    return out;
}

#ifdef __SWITCH__
constexpr const char* kCaBundle = "romfs:/cacert.pem";
constexpr const char* kDefaultNro = "sdmc:/switch/drag_racing/drag_racing.nro";
constexpr const char* kUserAgent = "User-Agent: ApexDragRacing-Switch";
constexpr size_t kWriteBufferBytes = 1024 * 1024;

Thread g_thread;
bool g_thread_open = false;

class Sha256 {
public:
    void Update(const unsigned char* p, size_t len) {
        total_ += len;
        while (len > 0) {
            const size_t take = std::min(len, block_.size() - used_);
            std::memcpy(block_.data() + used_, p, take);
            used_ += take;
            p += take;
            len -= take;
            if (used_ == block_.size()) {
                Transform();
                used_ = 0;
            }
        }
    }

    std::string Hex() {
        const uint64_t bits = total_ * 8;
        const unsigned char one = 0x80;
        const unsigned char zero = 0;
        Update(&one, 1);
        while (used_ != 56) Update(&zero, 1);
        std::array<unsigned char, 8> len{};
        for (size_t i = 0; i < 8; ++i) len[i] = static_cast<unsigned char>(bits >> (56 - 8 * i));
        Update(len.data(), len.size());
        std::string out;
        char word[9];
        for (uint32_t h : h_) {
            std::snprintf(word, sizeof(word), "%08x", static_cast<unsigned>(h));
            out += word;
        }
        return out;
    }

private:
    static uint32_t Ror(uint32_t x, int r) { return (x >> r) | (x << (32 - r)); }

    void Transform() {
        static constexpr std::array<uint32_t, 64> K = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        std::array<uint32_t, 64> w{};
        for (size_t i = 0; i < 16; ++i) {
            w[i] = static_cast<uint32_t>(block_[i * 4]) << 24 | static_cast<uint32_t>(block_[i * 4 + 1]) << 16 |
                   static_cast<uint32_t>(block_[i * 4 + 2]) << 8 | static_cast<uint32_t>(block_[i * 4 + 3]);
        }
        for (size_t i = 16; i < 64; ++i) {
            const uint32_t s0 = Ror(w[i - 15], 7) ^ Ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = Ror(w[i - 2], 17) ^ Ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::array<uint32_t, 8> v = h_;
        for (size_t i = 0; i < 64; ++i) {
            const uint32_t t1 = v[7] + (Ror(v[4], 6) ^ Ror(v[4], 11) ^ Ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            const uint32_t t2 = (Ror(v[0], 2) ^ Ror(v[0], 13) ^ Ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            v = {t1 + t2, v[0], v[1], v[2], v[3] + t1, v[4], v[5], v[6]};
        }
        for (size_t i = 0; i < 8; ++i) h_[i] += v[i];
    }

    std::array<uint32_t, 8> h_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<unsigned char, 64> block_{};
    size_t used_ = 0;
    uint64_t total_ = 0;
};

// Collects 1 MB before touching the SD card: many small writes are what makes downloads slow
struct FileSink {
    std::FILE* file = nullptr;
    std::vector<unsigned char> buffer;
    Sha256 sha;
    int64_t written = 0;
    bool failed = false;

    bool Flush() {
        if (buffer.empty()) return !failed;
        sha.Update(buffer.data(), buffer.size());
        if (std::fwrite(buffer.data(), 1, buffer.size(), file) != buffer.size()) failed = true;
        written += static_cast<int64_t>(buffer.size());
        buffer.clear();
        return !failed;
    }
};

size_t CurlWriteToString(void* contents, size_t size, size_t nmemb, void* userp) {
    const size_t total = size * nmemb;
    static_cast<std::string*>(userp)->append(static_cast<const char*>(contents), total);
    return total;
}

size_t CurlWriteToFile(void* contents, size_t size, size_t nmemb, void* userp) {
    const size_t total = size * nmemb;
    auto* sink = static_cast<FileSink*>(userp);
    const auto* src = static_cast<const unsigned char*>(contents);
    sink->buffer.insert(sink->buffer.end(), src, src + total);
    if (sink->buffer.size() >= kWriteBufferBytes && !sink->Flush()) return 0;
    return total;
}

struct ProgressSink {
    std::mutex* mutex;
    UpdateStatus* status;
    const std::atomic<bool>* cancel;
};

int CurlProgress(void* userp, curl_off_t total, curl_off_t now, curl_off_t, curl_off_t) {
    auto* p = static_cast<ProgressSink*>(userp);
    std::lock_guard<std::mutex> lock(*p->mutex);
    p->status->bytes_done = static_cast<int64_t>(now);
    if (total > 0) p->status->bytes_total = static_cast<int64_t>(total);
    return p->cancel->load() ? 1 : 0;
}

int CurlCancel(void* userp, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return static_cast<const std::atomic<bool>*>(userp)->load() ? 1 : 0;
}

void SetCommonCurlOptions(CURL* curl, const std::string& url, const curl_slist* headers) {
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, kCaBundle);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_TCP_NODELAY, 1L);
    curl_easy_setopt(curl, CURLOPT_IPRESOLVE, static_cast<long>(CURL_IPRESOLVE_V4));
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
}

std::string DescribeCurlError(CURLcode res) {
    if (res == CURLE_PEER_FAILED_VERIFICATION || res == CURLE_SSL_CACERT_BADFILE) {
        return "Ligação segura recusada. Confirma a data e a hora da consola.";
    }
    return std::string("Sem ligação ao GitHub (") + curl_easy_strerror(res) + ").";
}
#endif

#ifdef __ANDROID__
constexpr const char* kApkMime = "application/vnd.android.package-archive";
constexpr const char* kApkName = "apex_update.apk";

// Kept from the main thread, because the checking thread can outlive the android_app of a closed game
JavaVM* g_vm = nullptr;

// Java calls of one block: attaches the thread, frees every local reference at the end and never leaves an exception behind
class JniScope {
public:
    JniScope() {
        if (g_vm == nullptr) return;
        if (g_vm->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) != JNI_OK) attached_ = g_vm->AttachCurrentThread(&env_, nullptr) == JNI_OK;
        if (env_ != nullptr) env_->PushLocalFrame(48);
    }
    ~JniScope() {
        if (env_ == nullptr) return;
        Failed();
        env_->PopLocalFrame(nullptr);
        if (attached_) g_vm->DetachCurrentThread();
    }
    JniScope(const JniScope&) = delete;
    JniScope& operator=(const JniScope&) = delete;

    bool Ok() const { return env_ != nullptr; }
    JNIEnv* operator->() const { return env_; }

    // True when the last call threw
    bool Failed() const {
        if (!env_->ExceptionCheck()) return false;
        env_->ExceptionClear();
        return true;
    }
    jmethodID Method(const char* cls, const char* name, const char* signature) const { return env_->GetMethodID(env_->FindClass(cls), name, signature); }
    jstring Text(const std::string& s) const { return env_->NewStringUTF(s.c_str()); }

    jobject DownloadManager(jobject activity) const {
        jobject dm = env_->CallObjectMethod(activity, Method("android/content/Context", "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;"), Text("download"));
        return Failed() ? nullptr : dm;
    }

private:
    JNIEnv* env_ = nullptr;
    bool attached_ = false;
};
#endif

}  // namespace

OtaUpdater& OtaUpdater::Instance() {
    static OtaUpdater inst;
    return inst;
}

void OtaUpdater::SetExecutablePath(const char* argv0) {
    if (argv0 == nullptr || argv0[0] == '\0') return;
    exec_path_ = argv0;
#ifdef __SWITCH__
    if (exec_path_[0] == '/') exec_path_ = "sdmc:" + exec_path_;
#endif
}

// Optional updater.json: {"repo": "owner/name", "github_token": "..."} for forks and private repositories
void OtaUpdater::LoadConfig() {
    std::string text;
#ifdef __ANDROID__
    const ANativeActivity* activity = GetAndroidApp()->activity;
    g_vm = activity->vm;
    // The build that was installed last time is of no more use
    if (activity->externalDataPath != nullptr && Status().phase == UpdatePhase::IDLE) std::remove((std::string(activity->externalDataPath) + "/" + kApkName).c_str());
    char* txt = LoadFileText("updater.json");
    if (txt != nullptr) {
        text = txt;
        UnloadFileText(txt);
    }
#else
#ifdef __SWITCH__
    std::ifstream f("sdmc:/switch/drag_racing/updater.json");
#else
    std::ifstream f("updater.json");
#endif
    if (f.is_open()) text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
#endif
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return;
    const auto read = [&](const char* key, std::string& out) {
        const auto it = j.find(key);
        if (it != j.end() && it->is_string() && !it->get<std::string>().empty()) out = it->get<std::string>();
    };
    read("repo", repo_);
    read("github_token", github_token_);
}

UpdateStatus OtaUpdater::Status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

bool OtaUpdater::Busy() const {
    const UpdatePhase phase = Status().phase;
    return phase == UpdatePhase::CHECKING || phase == UpdatePhase::DOWNLOADING || phase == UpdatePhase::READY;
}

void OtaUpdater::Fail(const std::string& message, bool silent) {
    std::lock_guard<std::mutex> lock(mutex_);
    status_.phase = silent ? UpdatePhase::IDLE : UpdatePhase::FAILED;
    status_.message = message;
}

bool OtaUpdater::HttpGet(const std::string& url,
                         const std::string& accept_header,
                         std::string& out_body,
                         int& out_http_code,
                         std::string& out_err) const {
    out_body.clear();
    out_http_code = 0;

#ifdef __SWITCH__
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        out_err = "Falha ao iniciar a rede.";
        return false;
    }
    curl_slist* headers = curl_slist_append(nullptr, kUserAgent);
    headers = curl_slist_append(headers, ("Accept: " + accept_header).c_str());
    if (!github_token_.empty()) headers = curl_slist_append(headers, ("Authorization: Bearer " + github_token_).c_str());
    SetCommonCurlOptions(curl, url, headers);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteToString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out_body);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CurlCancel);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &cancel_);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    const CURLcode res = curl_easy_perform(curl);
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    out_http_code = static_cast<int>(code);
    if (res != CURLE_OK) {
        out_err = DescribeCurlError(res);
        return false;
    }
    if (out_http_code != 200) {
        out_err = "O GitHub respondeu HTTP " + std::to_string(out_http_code) + ".";
        return false;
    }
    return true;

#elif defined(__ANDROID__)
    JNIEnv* env = nullptr;
    JavaVM* vm = g_vm;
    bool attached = false;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        if (vm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
    }
    if (env == nullptr) {
        out_err = "Falha JNIEnv no Android.";
        return false;
    }

    auto cleanup_and_ret = [&](bool ok) {
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            if (out_err.empty()) out_err = "Erro de ligação HTTPS no Android (verifica internet).";
            ok = false;
        }
        if (attached) vm->DetachCurrentThread();
        return ok;
    };

    jclass url_cls = env->FindClass("java/net/URL");
    jmethodID url_ctor = env->GetMethodID(url_cls, "<init>", "(Ljava/lang/String;)V");
    jmethodID open_conn = env->GetMethodID(url_cls, "openConnection", "()Ljava/net/URLConnection;");
    jstring jurl = env->NewStringUTF(url.c_str());
    jobject url_obj = env->NewObject(url_cls, url_ctor, jurl);
    if (!url_obj || env->ExceptionCheck()) return cleanup_and_ret(false);

    jobject conn = env->CallObjectMethod(url_obj, open_conn);
    if (!conn || env->ExceptionCheck()) return cleanup_and_ret(false);

    jclass http_cls = env->FindClass("java/net/HttpURLConnection");
    jmethodID set_prop = env->GetMethodID(http_cls, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    jmethodID set_follow = env->GetMethodID(http_cls, "setInstanceFollowRedirects", "(Z)V");
    jmethodID set_cto = env->GetMethodID(http_cls, "setConnectTimeout", "(I)V");
    jmethodID set_rto = env->GetMethodID(http_cls, "setReadTimeout", "(I)V");
    jmethodID get_code = env->GetMethodID(http_cls, "getResponseCode", "()I");
    jmethodID get_is = env->GetMethodID(http_cls, "getInputStream", "()Ljava/io/InputStream;");
    jmethodID disconnect = env->GetMethodID(http_cls, "disconnect", "()V");

    env->CallVoidMethod(conn, set_follow, JNI_TRUE);
    env->CallVoidMethod(conn, set_cto, 12000);
    env->CallVoidMethod(conn, set_rto, 60000);

    auto add_hdr = [&](const char* k, const std::string& v) {
        jstring jk = env->NewStringUTF(k);
        jstring jv = env->NewStringUTF(v.c_str());
        env->CallVoidMethod(conn, set_prop, jk, jv);
        env->DeleteLocalRef(jk);
        env->DeleteLocalRef(jv);
    };
    add_hdr("User-Agent", "ApexDragRacing-Android/1.0");
    if (!accept_header.empty()) add_hdr("Accept", accept_header);
    if (!github_token_.empty()) add_hdr("Authorization", "Bearer " + github_token_);

    out_http_code = env->CallIntMethod(conn, get_code);
    if (env->ExceptionCheck()) return cleanup_and_ret(false);

    if (out_http_code < 200 || out_http_code >= 300) {
        env->CallVoidMethod(conn, disconnect);
        out_err = "GitHub HTTP " + std::to_string(out_http_code) +
                  (out_http_code == 404 && github_token_.empty() ? " (repositório privado?)" : "");
        return cleanup_and_ret(false);
    }

    jobject is = env->CallObjectMethod(conn, get_is);
    if (!is || env->ExceptionCheck()) return cleanup_and_ret(false);

    jclass is_cls = env->GetObjectClass(is);
    jmethodID read_m = env->GetMethodID(is_cls, "read", "([B)I");
    jmethodID close_m = env->GetMethodID(is_cls, "close", "()V");
    jbyteArray buf = env->NewByteArray(8192);

    while (true) {
        jint n = env->CallIntMethod(is, read_m, buf);
        if (env->ExceptionCheck() || n < 0) break;
        if (n > 0) {
            size_t old_sz = out_body.size();
            out_body.resize(old_sz + static_cast<size_t>(n));
            env->GetByteArrayRegion(buf, 0, n, reinterpret_cast<jbyte*>(&out_body[old_sz]));
        }
    }
    env->CallVoidMethod(is, close_m);
    env->CallVoidMethod(conn, disconnect);
    return cleanup_and_ret(true);

#else
    (void)url;
    (void)accept_header;
    out_err = "No PC, descarrega as versões novas em github.com/" + repo_ + "/releases";
    return false;
#endif
}

void OtaUpdater::RunCheck(bool silent) {
    std::string body;
    std::string err;
    int code = 0;
    if (!HttpGet("https://api.github.com/repos/" + repo_ + "/releases/latest", "application/vnd.github+json", body, code, err)) {
        Fail(code == 404 ? "Ainda não há versões publicadas no GitHub." : err, silent);
        return;
    }
    const nlohmann::json rel = nlohmann::json::parse(body, nullptr, false);
    if (!rel.is_object() || !rel.contains("tag_name") || !rel["tag_name"].is_string()) {
        Fail("Resposta inesperada do GitHub.", silent);
        return;
    }
    const std::string tag = rel["tag_name"].get<std::string>();
    const std::string notes = (rel.contains("body") && rel["body"].is_string()) ? rel["body"].get<std::string>() : std::string();

#ifdef __ANDROID__
    const std::string wanted = ".apk";
#else
    const std::string wanted = ".nro";
#endif
    std::string url;
    std::string digest;
    int64_t size = 0;
    if (rel.contains("assets") && rel["assets"].is_array()) {
        for (const auto& a : rel["assets"]) {
            const std::string name = a.value("name", "");
            if (name.size() < wanted.size() || name.compare(name.size() - wanted.size(), wanted.size(), wanted) != 0) continue;
            url = a.value(github_token_.empty() ? "browser_download_url" : "url", "");
            size = a.value("size", static_cast<int64_t>(0));
            if (a.contains("digest") && a["digest"].is_string()) digest = a["digest"].get<std::string>();
            break;
        }
    }
    const bool newer = ParseVersion(tag) > ParseVersion(kAppVersion);
    if (newer && url.empty()) {
        Fail("A versão " + tag + " ainda não tem o ficheiro " + wanted + ".", silent);
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    asset_url_ = url;
    asset_sha256_ = (digest.rfind("sha256:", 0) == 0) ? digest.substr(7) : std::string();
    status_.latest = tag;
    status_.notes = SummarizeNotes(notes);
    status_.bytes_done = 0;
    status_.bytes_total = size;
    status_.phase = newer ? UpdatePhase::AVAILABLE : UpdatePhase::UP_TO_DATE;
}

#ifdef __SWITCH__

void OtaUpdater::RunDownload() {
    std::string url;
    std::string expected_sha;
    int64_t expected_size = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        url = asset_url_;
        expected_sha = asset_sha256_;
        expected_size = status_.bytes_total;
    }

    if (exec_path_.rfind("sdmc:/", 0) != 0 || exec_path_.find(".nro") == std::string::npos) {
        std::error_code ec;
        std::filesystem::create_directories("sdmc:/switch/drag_racing", ec);
        exec_path_ = kDefaultNro;
    }
    const std::string tmp = exec_path_ + ".tmp";

    auto sink = std::make_unique<FileSink>();
    sink->buffer.reserve(kWriteBufferBytes + 256 * 1024);
    sink->file = std::fopen(tmp.c_str(), "wb");
    if (sink->file == nullptr) {
        Fail("Não consigo escrever no cartão SD.", false);
        return;
    }

    CURLcode res = CURLE_FAILED_INIT;
    long code = 0;
    CURL* curl = curl_easy_init();
    if (curl != nullptr) {
        ProgressSink progress{&mutex_, &status_, &cancel_};
        curl_slist* headers = curl_slist_append(nullptr, kUserAgent);
        headers = curl_slist_append(headers, "Accept: application/octet-stream");
        if (!github_token_.empty()) headers = curl_slist_append(headers, ("Authorization: Bearer " + github_token_).c_str());
        SetCommonCurlOptions(curl, url, headers);
        curl_easy_setopt(curl, CURLOPT_BUFFERSIZE, 256L * 1024L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1024L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteToFile);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, sink.get());
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CurlProgress);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &progress);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        res = curl_easy_perform(curl);
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
    }
    const bool saved = sink->Flush();
    const bool closed = std::fclose(sink->file) == 0;

    std::string problem;
    if (!saved || !closed) problem = "Sem espaço ou erro de escrita no cartão SD.";
    else if (res != CURLE_OK) problem = DescribeCurlError(res);
    else if (code != 200) problem = "O GitHub respondeu HTTP " + std::to_string(code) + ".";
    else if (expected_size > 0 && sink->written != expected_size) problem = "O ficheiro chegou incompleto. Tenta outra vez.";
    else if (!expected_sha.empty() && sink->sha.Hex() != expected_sha) problem = "O ficheiro chegou danificado. Tenta outra vez.";

    if (problem.empty()) {
        std::array<char, 4> magic{};
        std::ifstream check(tmp, std::ios::binary);
        check.seekg(0x10);
        check.read(magic.data(), static_cast<std::streamsize>(magic.size()));
        if (!check || std::memcmp(magic.data(), "NRO0", magic.size()) != 0) problem = "O ficheiro recebido não é um .nro válido.";
    }
    if (!problem.empty()) {
        std::remove(tmp.c_str());
        Fail(problem, false);
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    status_.phase = UpdatePhase::READY;
}

void OtaUpdater::CheckThread(void* silent) {
    Instance().RunCheck(silent != nullptr);
}

void OtaUpdater::DownloadThread(void*) {
    Instance().RunDownload();
}

void OtaUpdater::Launch(void (*entry)(void*), void* arg) {
    Finish();
    // Core 1, so a download never competes with the race running on core 0
    if (R_FAILED(threadCreate(&g_thread, entry, arg, nullptr, 256 * 1024, 0x2B, 1))) {
        Fail("Não consegui iniciar a atualização.", false);
        return;
    }
    g_thread_open = true;
    if (R_FAILED(threadStart(&g_thread))) {
        threadClose(&g_thread);
        g_thread_open = false;
        Fail("Não consegui iniciar a atualização.", false);
    }
}

void OtaUpdater::Finish() {
    if (!g_thread_open) return;
    cancel_ = true;
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
    cancel_ = false;
    g_thread_open = false;
}

void OtaUpdater::ApplyPendingUpdate() {
    if (Status().phase != UpdatePhase::READY) return;
    const std::string tmp = exec_path_ + ".tmp";
    const std::string backup = exec_path_ + ".old";
    std::remove(backup.c_str());
    if (std::rename(exec_path_.c_str(), backup.c_str()) != 0 && std::filesystem::exists(exec_path_)) return;
    if (std::rename(tmp.c_str(), exec_path_.c_str()) != 0) {
        std::rename(backup.c_str(), exec_path_.c_str());
        return;
    }
    std::remove(backup.c_str());
    if (relaunch_ && envHasNextLoad()) {
        envSetNextLoad(exec_path_.c_str(), ("\"" + exec_path_ + "\"").c_str());
    }
}

bool OtaUpdater::Install() {
    relaunch_ = true;
    return true;
}

#elif defined(__ANDROID__)

void OtaUpdater::RunDownload() {
    std::string url;
    std::string tag;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        url = asset_url_;
        tag = status_.latest;
        status_.message.clear();
    }
    const ANativeActivity* activity = GetAndroidApp()->activity;
    if (activity->externalDataPath != nullptr) std::remove((std::string(activity->externalDataPath) + "/" + kApkName).c_str());

    const JniScope jni;
    jobject dm = jni.Ok() ? jni.DownloadManager(activity->clazz) : nullptr;
    if (dm == nullptr) {
        Fail("O gestor de transferências do telemóvel não respondeu.", false);
        return;
    }
    const char* const request_class = "android/app/DownloadManager$Request";
    jclass uri_class = jni->FindClass("android/net/Uri");
    jobject uri = jni->CallStaticObjectMethod(uri_class, jni->GetStaticMethodID(uri_class, "parse", "(Ljava/lang/String;)Landroid/net/Uri;"), jni.Text(url));
    jobject request = jni->NewObject(jni->FindClass(request_class), jni.Method(request_class, "<init>", "(Landroid/net/Uri;)V"), uri);
    if (jni.Failed() || request == nullptr) {
        Fail("O endereço da versão nova não é válido.", false);
        return;
    }
    jni->CallObjectMethod(request, jni.Method(request_class, "setTitle", "(Ljava/lang/CharSequence;)Landroid/app/DownloadManager$Request;"), jni.Text("Apex Drag Racing " + tag));
    jni->CallObjectMethod(request, jni.Method(request_class, "setMimeType", "(Ljava/lang/String;)Landroid/app/DownloadManager$Request;"), jni.Text(kApkMime));
    if (!github_token_.empty()) {
        const jmethodID header = jni.Method(request_class, "addRequestHeader", "(Ljava/lang/String;Ljava/lang/String;)Landroid/app/DownloadManager$Request;");
        jni->CallObjectMethod(request, header, jni.Text("Accept"), jni.Text("application/octet-stream"));
        jni->CallObjectMethod(request, header, jni.Text("Authorization"), jni.Text("Bearer " + github_token_));
    }
    jni->CallObjectMethod(request, jni.Method(request_class, "setDestinationInExternalFilesDir", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)Landroid/app/DownloadManager$Request;"),
                          activity->clazz, static_cast<jstring>(nullptr), jni.Text(kApkName));
    if (jni.Failed()) {
        Fail("Não consigo escrever na memória do telemóvel.", false);
        return;
    }
    download_id_ = jni->CallLongMethod(dm, jni.Method("android/app/DownloadManager", "enqueue", "(Landroid/app/DownloadManager$Request;)J"), request);
    if (jni.Failed()) Fail("Não consegui iniciar a transferência.", false);
}

void OtaUpdater::PollDownload() {
    const UpdateStatus now = Status();
    if (now.phase != UpdatePhase::DOWNLOADING || GetTime() < next_poll_) return;
    next_poll_ = GetTime() + 0.25;

    const JniScope jni;
    jobject dm = jni.Ok() ? jni.DownloadManager(GetAndroidApp()->activity->clazz) : nullptr;
    if (dm == nullptr) return;
    const char* const query_class = "android/app/DownloadManager$Query";
    const char* const cursor_class = "android/database/Cursor";
    jobject query = jni->NewObject(jni->FindClass(query_class), jni.Method(query_class, "<init>", "()V"));
    jlongArray ids = jni->NewLongArray(1);
    const jlong id = download_id_;
    jni->SetLongArrayRegion(ids, 0, 1, &id);
    jni->CallObjectMethod(query, jni.Method(query_class, "setFilterById", "([J)Landroid/app/DownloadManager$Query;"), ids);
    jobject cursor = jni->CallObjectMethod(dm, jni.Method("android/app/DownloadManager", "query", "(Landroid/app/DownloadManager$Query;)Landroid/database/Cursor;"), query);
    if (jni.Failed() || cursor == nullptr) return;

    const bool found = jni->CallBooleanMethod(cursor, jni.Method(cursor_class, "moveToFirst", "()Z")) == JNI_TRUE;
    const auto column = [&](const char* name) -> int64_t {
        const jint index = jni->CallIntMethod(cursor, jni.Method(cursor_class, "getColumnIndex", "(Ljava/lang/String;)I"), jni.Text(name));
        return index < 0 ? 0 : jni->CallLongMethod(cursor, jni.Method(cursor_class, "getLong", "(I)J"), index);
    };
    const int64_t state = found ? column("status") : 0;
    const int64_t reason = found ? column("reason") : 0;
    const int64_t done = found ? column("bytes_so_far") : 0;
    jni->CallVoidMethod(cursor, jni.Method(cursor_class, "close", "()V"));
    if (jni.Failed()) return;

    // Values of DownloadManager.STATUS_* and ERROR_*
    constexpr int64_t kPaused = 4;
    constexpr int64_t kSuccessful = 8;
    constexpr int64_t kFailed = 16;
    constexpr int64_t kNoSpace = 1006;
    if (!found) {
        Fail("A transferência foi cancelada.", false);
    } else if (state == kFailed) {
        Fail(reason == kNoSpace ? "Não há espaço livre no telemóvel." : "A transferência falhou. Confirma a internet e tenta outra vez.", false);
    } else if (state == kSuccessful && now.bytes_total > 0 && done != now.bytes_total) {
        Fail("O ficheiro chegou incompleto. Tenta outra vez.", false);
    } else {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.bytes_done = done;
        status_.message = state == kPaused ? "À espera da internet..." : "";
        if (state == kSuccessful) status_.phase = UpdatePhase::READY;
    }
}

bool OtaUpdater::Install() {
    jobject activity = GetAndroidApp()->activity->clazz;
    const JniScope jni;
    jobject dm = jni.Ok() ? jni.DownloadManager(activity) : nullptr;
    jobject uri = dm != nullptr ? jni->CallObjectMethod(dm, jni.Method("android/app/DownloadManager", "getUriForDownloadedFile", "(J)Landroid/net/Uri;"), static_cast<jlong>(download_id_)) : nullptr;
    if (uri == nullptr) {
        Fail("O ficheiro já não está no telemóvel. Tenta outra vez.", false);
        return false;
    }
    constexpr jint kGrantRead = 0x00000001;
    constexpr jint kNewTask = 0x10000000;
    const char* const intent_class = "android/content/Intent";
    jobject intent = jni->NewObject(jni->FindClass(intent_class), jni.Method(intent_class, "<init>", "(Ljava/lang/String;)V"), jni.Text("android.intent.action.VIEW"));
    jni->CallObjectMethod(intent, jni.Method(intent_class, "setDataAndType", "(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;"), uri, jni.Text(kApkMime));
    jni->CallObjectMethod(intent, jni.Method(intent_class, "addFlags", "(I)Landroid/content/Intent;"), kGrantRead | kNewTask);
    jni->CallVoidMethod(activity, jni.Method("android/content/Context", "startActivity", "(Landroid/content/Intent;)V"), intent);
    if (jni.Failed()) Fail("O telemóvel não deixou abrir o instalador.", false);
    return false;
}

void OtaUpdater::Finish() {}

void OtaUpdater::ApplyPendingUpdate() {}

#else

void OtaUpdater::RunDownload() {
    std::string url;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        url = asset_url_;
        status_.phase = UpdatePhase::AVAILABLE;
    }
    OpenURL(url.c_str());
}

bool OtaUpdater::Install() { return false; }

void OtaUpdater::Finish() {}

void OtaUpdater::ApplyPendingUpdate() {}

#endif

void OtaUpdater::StartCheck(bool silent) {
    if (Busy()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.phase = UpdatePhase::CHECKING;
        status_.message.clear();
    }
#ifdef __SWITCH__
    Launch(CheckThread, silent ? this : nullptr);
#elif defined(__ANDROID__)
    // The updater lives as long as the process, so nobody has to wait for this thread
    std::thread([this, silent] { RunCheck(silent); }).detach();
#else
    RunCheck(silent);
#endif
}

void OtaUpdater::StartDownload() {
    if (Status().phase != UpdatePhase::AVAILABLE) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.phase = UpdatePhase::DOWNLOADING;
        status_.bytes_done = 0;
    }
#ifdef __SWITCH__
    Launch(DownloadThread, nullptr);
#else
    RunDownload();
#endif
}

}  // namespace drag
