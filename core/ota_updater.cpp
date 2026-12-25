#include "ota_updater.h"

#include <nlohmann/json.hpp>
#include <raylib.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

#ifdef __SWITCH__
#include <curl/curl.h>
#endif

#ifdef __ANDROID__
#include <android_native_app_glue.h>
#include <jni.h>
extern "C" struct android_app* GetAndroidApp(void);
#endif

namespace drag {

namespace {

std::string TrimWhitespace(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

std::array<int, 3> ParseVersion(const std::string& tag) {
    std::array<int, 3> v{0, 0, 0};
    std::sscanf(tag.c_str(), "v%d.%d.%d", &v[0], &v[1], &v[2]);
    return v;
}

std::string GetUpdaterConfigPath() {
#ifdef __SWITCH__
    return "sdmc:/switch/drag_racing/updater.json";
#else
    return "updater.json";
#endif
}

#ifdef __SWITCH__
size_t CurlWriteToString(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    auto* out = static_cast<std::string*>(userp);
    out->append(static_cast<const char*>(contents), total);
    return total;
}
#endif

}  // namespace

OtaUpdater& OtaUpdater::Instance() {
    static OtaUpdater inst;
    if (!inst.config_loaded_) inst.LoadConfig();
    return inst;
}

void OtaUpdater::SetExecutablePath(const char* argv0) {
    if (argv0 != nullptr && argv0[0] != '\0') {
        exec_path_ = argv0;
    }
}

void OtaUpdater::LoadConfig() {
    config_loaded_ = true;
    repo_ = kDefaultRepo;
    branch_ = kDefaultBranch;
    github_token_.clear();

    nlohmann::json j;
    bool parsed = false;
#ifdef __ANDROID__
    char* txt = LoadFileText("updater.json");
    if (txt != nullptr) {
        try {
            j = nlohmann::json::parse(txt);
            parsed = true;
        } catch (...) {}
        UnloadFileText(txt);
    }
#else
    for (const auto& p : {GetUpdaterConfigPath(), std::string("data/updater.json")}) {
        std::ifstream f(p);
        if (f.is_open()) {
            try {
                f >> j;
                parsed = true;
                break;
            } catch (...) {}
        }
    }
#endif
    if (parsed && j.is_object()) {
        std::string r = TrimWhitespace(j.value("repo", std::string(kDefaultRepo)));
        std::string br = TrimWhitespace(j.value("branch", std::string(kDefaultBranch)));
        if (!r.empty()) repo_ = r;
        if (!br.empty()) branch_ = br;
        github_token_ = TrimWhitespace(j.value("github_token", std::string("")));
    }
}

bool OtaUpdater::SaveConfig() const {
    nlohmann::json j;
    j["repo"] = repo_;
    j["branch"] = branch_;
    j["github_token"] = github_token_;
    std::string dumped = j.dump(2);

#ifdef __ANDROID__
    return SaveFileText("updater.json", dumped.data());
#else
    std::string path = GetUpdaterConfigPath();
    std::filesystem::path fp(path);
    if (fp.has_parent_path() && !fp.parent_path().empty()) {
        std::error_code ec;
        std::filesystem::create_directories(fp.parent_path(), ec);
    }
    std::ofstream f(path, std::ios::trunc);
    if (!f.is_open()) return false;
    f << dumped;
    return true;
#endif
}

std::string OtaUpdater::MaskedToken() const {
    if (github_token_.empty()) return "Nenhum (Repositório Público)";
    if (github_token_.size() <= 8) return "Configurado (****)";
    return github_token_.substr(0, 4) + "..." + github_token_.substr(github_token_.size() - 4);
}

void OtaUpdater::ClearToken() {
    github_token_.clear();
    SaveConfig();
}

bool OtaUpdater::PasteTokenFromClipboard(std::string& out_msg) {
    std::string clip;
#ifdef __ANDROID__
    struct android_app* app = GetAndroidApp();
    if (app != nullptr && app->activity != nullptr && app->activity->vm != nullptr) {
        JNIEnv* env = nullptr;
        JavaVM* vm = app->activity->vm;
        bool attached = false;
        if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
            if (vm->AttachCurrentThread(&env, nullptr) == JNI_OK) attached = true;
        }
        if (env != nullptr) {
            jclass act_cls = env->GetObjectClass(app->activity->clazz);
            jmethodID get_svc = env->GetMethodID(act_cls, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
            jstring svc_name = env->NewStringUTF("clipboard");
            jobject cm = env->CallObjectMethod(app->activity->clazz, get_svc, svc_name);
            if (cm != nullptr && !env->ExceptionCheck()) {
                jclass cm_cls = env->GetObjectClass(cm);
                jmethodID get_clip = env->GetMethodID(cm_cls, "getPrimaryClip", "()Landroid/content/ClipData;");
                jobject cd = env->CallObjectMethod(cm, get_clip);
                if (cd != nullptr && !env->ExceptionCheck()) {
                    jclass cd_cls = env->GetObjectClass(cd);
                    jmethodID get_cnt = env->GetMethodID(cd_cls, "getItemCount", "()I");
                    if (env->CallIntMethod(cd, get_cnt) > 0) {
                        jmethodID get_item = env->GetMethodID(cd_cls, "getItemAt", "(I)Landroid/content/ClipData$Item;");
                        jobject item = env->CallObjectMethod(cd, get_item, 0);
                        if (item != nullptr) {
                            jclass it_cls = env->GetObjectClass(item);
                            jmethodID coerce = env->GetMethodID(it_cls, "coerceToText", "(Landroid/content/Context;)Ljava/lang/CharSequence;");
                            jobject cs = env->CallObjectMethod(item, coerce, app->activity->clazz);
                            if (cs != nullptr) {
                                jclass cs_cls = env->GetObjectClass(cs);
                                jmethodID to_str = env->GetMethodID(cs_cls, "toString", "()Ljava/lang/String;");
                                auto jtxt = static_cast<jstring>(env->CallObjectMethod(cs, to_str));
                                if (jtxt != nullptr) {
                                    const char* utf = env->GetStringUTFChars(jtxt, nullptr);
                                    if (utf != nullptr) {
                                        clip = utf;
                                        env->ReleaseStringUTFChars(jtxt, utf);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            if (env->ExceptionCheck()) env->ExceptionClear();
            env->DeleteLocalRef(svc_name);
            if (attached) vm->DetachCurrentThread();
        }
    }
#else
    const char* raw = GetClipboardText();
    if (raw != nullptr) clip = raw;
#endif

    clip = TrimWhitespace(clip);
    if (clip.size() < 12 || clip.find(' ') != std::string::npos) {
        out_msg = "Área de transferência sem Token GitHub válido! Copia um Fine-Grained Token (ghp_/github_pat_).";
        return false;
    }
    github_token_ = clip;
    SaveConfig();
    out_msg = "Token GitHub guardado com sucesso (" + MaskedToken() + ")!";
    return true;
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
    if (!curl) {
        out_err = "Falha ao inicializar libcurl na Switch.";
        return false;
    }
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "User-Agent: ApexDragRacing-Switch/1.0");
    if (!accept_header.empty()) {
        headers = curl_slist_append(headers, ("Accept: " + accept_header).c_str());
    }
    if (!github_token_.empty()) {
        headers = curl_slist_append(headers, ("Authorization: Bearer " + github_token_).c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 12L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 90L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteToString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out_body);

    CURLcode res = curl_easy_perform(curl);
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    out_http_code = static_cast<int>(code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        out_err = std::string("Erro de rede Switch: ") + curl_easy_strerror(res);
        return false;
    }
    if (out_http_code < 200 || out_http_code >= 300) {
        out_err = "GitHub respondeu HTTP " + std::to_string(out_http_code) +
                  (out_http_code == 404 && github_token_.empty() ? " (Se o repo for privado, cola um Token GitHub!)" : "");
        return false;
    }
    return true;

#elif defined(__ANDROID__)
    struct android_app* app = GetAndroidApp();
    if (app == nullptr || app->activity == nullptr || app->activity->vm == nullptr) {
        out_err = "Contexto Android indisponível.";
        return false;
    }
    JNIEnv* env = nullptr;
    JavaVM* vm = app->activity->vm;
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
                  (out_http_code == 404 && github_token_.empty() ? " (Repo privado: cola um Token GitHub!)" : "");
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
    out_err = "No PC usa 'git pull' no repositório GitHub para atualizar.";
    return false;
#endif
}

bool OtaUpdater::SyncJsonDatabase(GameDatabase& db, std::string& out_msg) {
    const char* files[4] = {"cars.json", "engines.json", "parts.json", "career.json"};
    std::vector<std::string> payloads(4);

    for (int i = 0; i < 4; ++i) {
        std::string url = "https://api.github.com/repos/" + repo_ + "/contents/data/" + files[i] + "?ref=" + branch_;
        int code = 0;
        std::string err;
        if (!HttpGet(url, "application/vnd.github.raw+json", payloads[i], code, err)) {
            out_msg = std::string("Falha ao transferir ") + files[i] + ": " + err;
            return false;
        }
        try {
            auto parsed = nlohmann::json::parse(payloads[i]);
            if (!parsed.is_object()) {
                out_msg = std::string("JSON inválido recebido em ") + files[i];
                return false;
            }
            if (!GameDatabase::IsCompatibleData(parsed)) {
                out_msg = "Os dados no GitHub são de outra versão do jogo. Nada foi alterado.";
                return false;
            }
        } catch (...) {
            out_msg = std::string("Erro ao validar JSON de ") + files[i];
            return false;
        }
    }

    for (int i = 0; i < 4; ++i) {
#ifdef __ANDROID__
        std::string ota_name = std::string("ota_") + files[i];
        SaveFileText(ota_name.c_str(), payloads[i].data());
#elif defined(__SWITCH__)
        std::error_code ec;
        std::filesystem::create_directories("sdmc:/switch/drag_racing/data", ec);
        std::ofstream f(std::string("sdmc:/switch/drag_racing/data/") + files[i], std::ios::trunc | std::ios::binary);
        if (f.is_open()) f.write(payloads[i].data(), static_cast<std::streamsize>(payloads[i].size()));
#else
        std::ofstream f(std::string("data/") + files[i], std::ios::trunc | std::ios::binary);
        if (f.is_open()) f.write(payloads[i].data(), static_cast<std::streamsize>(payloads[i].size()));
#endif
    }

    std::string db_err;
    if (!db.LoadAll(db_err)) {
        out_msg = "Transferido, mas erro ao recarregar BD: " + db_err;
        return false;
    }
    out_msg = TextFormat("Base de dados atualizada via GitHub! (%zu carros, %zu motores ativos)",
                         db.Cars().size(), db.Engines().size());
    return true;
}

bool OtaUpdater::CheckAndUpdateAppBinary(std::string& out_msg) {
    std::string rel_url = "https://api.github.com/repos/" + repo_ + "/releases/latest";
    std::string body;
    int code = 0;
    std::string err;
    if (!HttpGet(rel_url, "application/vnd.github+json", body, code, err)) {
        out_msg = "Não foi possível obter Release do GitHub: " + err;
        return false;
    }

    nlohmann::json rel;
    try {
        rel = nlohmann::json::parse(body);
    } catch (...) {
        out_msg = "Resposta inválida da API GitHub Releases.";
        return false;
    }

    std::string tag = rel.value("tag_name", "");
    std::string html_url = rel.value("html_url", "https://github.com/" + repo_ + "/releases");
    if (ParseVersion(tag) < ParseVersion(kAppVersion)) {
        out_msg = "Já tens uma versão mais recente (" + std::string(kAppVersion) + ") do que a do GitHub (" + tag + ").";
        return true;
    }

#ifdef __SWITCH__
    std::string asset_api_url;
    std::string asset_browser_url;
    if (rel.contains("assets") && rel["assets"].is_array()) {
        for (const auto& a : rel["assets"]) {
            std::string aname = a.value("name", "");
            if (aname.find(".nro") != std::string::npos) {
                asset_api_url = a.value("url", "");
                asset_browser_url = a.value("browser_download_url", "");
                break;
            }
        }
    }
    std::string dl_url = (!github_token_.empty() && !asset_api_url.empty()) ? asset_api_url : asset_browser_url;
    if (dl_url.empty()) {
        out_msg = "Release " + tag + " encontrada, mas ainda sem ficheiro .nro anexado.";
        return false;
    }

    std::string nro_bytes;
    if (!HttpGet(dl_url, "application/octet-stream", nro_bytes, code, err)) {
        out_msg = "Erro ao descarregar .nro (" + tag + "): " + err;
        return false;
    }
    if (nro_bytes.size() < 512 * 1024 || nro_bytes.substr(0x10, 4) != "NRO0") {
        out_msg = "Ficheiro .nro recebido é inválido ou incompleto.";
        return false;
    }

    std::string target_nro = "sdmc:/switch/drag_racing/drag_racing.nro";
    if (!exec_path_.empty() && exec_path_.find("sdmc:/") == 0 && exec_path_.find(".nro") != std::string::npos) {
        target_nro = exec_path_;
    } else {
        std::error_code ec;
        std::filesystem::create_directories("sdmc:/switch/drag_racing", ec);
    }

    std::string tmp_nro = target_nro + ".tmp";
    {
        std::ofstream out(tmp_nro, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            out_msg = "Sem permissão de escrita no cartão SD: " + tmp_nro;
            return false;
        }
        out.write(nro_bytes.data(), static_cast<std::streamsize>(nro_bytes.size()));
    }
    std::remove(target_nro.c_str());
    std::rename(tmp_nro.c_str(), target_nro.c_str());
    // The new build brings its own data: older synced files must not hide it
    for (const char* name : {"cars.json", "engines.json", "parts.json", "career.json"}) {
        std::remove((std::string("sdmc:/switch/drag_racing/data/") + name).c_str());
    }
    out_msg = "Switch atualizada p/ " + tag + " (" + target_nro + ")! Reinicia o jogo no Homebrew Menu.";
    return true;

#elif defined(__ANDROID__)
    std::string apk_url = html_url;
    if (github_token_.empty() && rel.contains("assets") && rel["assets"].is_array()) {
        for (const auto& a : rel["assets"]) {
            std::string aname = a.value("name", "");
            if (aname.find(".apk") != std::string::npos) {
                apk_url = a.value("browser_download_url", html_url);
                break;
            }
        }
    }
    OpenURL(apk_url.c_str());
    if (tag == kAppVersion) {
        out_msg = "Já tens a versão " + tag + " (a abrir página da Release no browser caso queiras reinstalar).";
    } else {
        out_msg = "Nova versão " + tag + " encontrada! A abrir transferência da APK no browser Android...";
    }
    return true;

#else
    out_msg = "Última Release no GitHub: " + tag + " (atual: " + kAppVersion + ").";
    return true;
#endif
}

}  // namespace drag
