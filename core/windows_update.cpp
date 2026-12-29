#include "windows_update.h"

#ifdef _WIN32

#include "sha256.h"
#include "unzip.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <utility>

namespace drag::win {

namespace fs = std::filesystem;

namespace {

constexpr const char* kProgram = "drag_racing.exe";   // its name inside the package
constexpr int kTimeoutMs = 20000;

class Handle {
public:
    explicit Handle(HINTERNET h) : h_(h) {}
    ~Handle() { if (h_ != nullptr) WinHttpCloseHandle(h_); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    operator HINTERNET() const { return h_; }

private:
    HINTERNET h_;
};

std::wstring Wide(const std::string& s) {
    if (s.empty()) return std::wstring();
    std::wstring out(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

fs::path FindProgram() {
    std::wstring name(MAX_PATH, L'\0');
    for (;;) {
        const DWORD size = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
        if (size == 0) return fs::path();
        if (size < name.size()) {
            name.resize(size);
            return fs::path(name);
        }
        name.resize(name.size() * 2);
    }
}

// Where it was when it started: during the change the file has another name
const fs::path& ProgramPath() {
    static const fs::path at = FindProgram();
    return at;
}

fs::path WorkFolder() { return ProgramPath().parent_path() / "atualizacao"; }

bool WriteFile(const fs::path& path, const std::vector<unsigned char>& data) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    return !file.fail();
}

// An antivirus may still be looking at a file that has just been written
bool Move(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    for (int i = 0; i < 20; ++i) {
        ec.clear();
        fs::rename(from, to, ec);
        if (!ec) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return false;
}

}  // namespace

int Get(const std::string& url, const std::vector<std::string>& headers, const std::atomic<bool>& cancel, const std::function<bool(const char*, size_t, int64_t)>& take) {
    std::wstring address = Wide(url), host(256, L'\0');
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.lpszHostName = host.data();
    parts.dwHostNameLength = static_cast<DWORD>(host.size());
    parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(address.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS) return 0;
    const std::wstring path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) + std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);

    const Handle session(WinHttpOpen(L"ApexDragRacing-Windows", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (session == nullptr) return 0;
    WinHttpSetTimeouts(session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
    const Handle connection(WinHttpConnect(session, host.c_str(), parts.nPort, 0));
    if (connection == nullptr) return 0;
    const Handle request(WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (request == nullptr) return 0;
    for (const std::string& h : headers) WinHttpAddRequestHeaders(request, Wide(h).c_str(), static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request, nullptr)) return 0;

    DWORD answer = 0, length = 0, size = sizeof(DWORD);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &answer, &size, WINHTTP_NO_HEADER_INDEX)) return 0;
    if (answer != 200) return static_cast<int>(answer);
    size = sizeof(DWORD);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &length, &size, WINHTTP_NO_HEADER_INDEX)) length = 0;
    std::vector<char> piece(256 * 1024);
    for (;;) {
        DWORD got = 0;
        if (cancel || !WinHttpReadData(request, piece.data(), static_cast<DWORD>(piece.size()), &got)) return 0;
        if (got == 0) return static_cast<int>(answer);
        if (!take(piece.data(), got, static_cast<int64_t>(length))) return 0;
    }
}

std::string Fetch(const std::string& url, const std::vector<std::string>& headers, int64_t size, const std::string& sha256, const std::atomic<bool>& cancel, const std::function<void(int64_t)>& progress) {
    const fs::path work = WorkFolder();
    const fs::path fresh = work / "novo";
    std::error_code ec;
    fs::remove_all(work, ec);
    if (!WriteFile(work / "prova.txt", {'o', 'k'})) return "Não consigo escrever na pasta do jogo. Muda-a para os teus Documentos e tenta outra vez.";

    std::vector<unsigned char> zip;
    if (size > 0) zip.reserve(static_cast<size_t>(size));
    Sha256 sha;
    const int answer = Get(url, headers, cancel, [&](const char* bytes, size_t count, int64_t) {
        const auto* data = reinterpret_cast<const unsigned char*>(bytes);
        zip.insert(zip.end(), data, data + count);
        sha.Update(data, count);
        progress(static_cast<int64_t>(zip.size()));
        return true;
    });
    std::string problem;
    if (answer == 0) problem = "A transferência foi interrompida. Confirma a internet e tenta outra vez.";
    else if (answer != 200) problem = "O GitHub respondeu HTTP " + std::to_string(answer) + ".";
    else if (size > 0 && static_cast<int64_t>(zip.size()) != size) problem = "O ficheiro chegou incompleto. Tenta outra vez.";
    else if (!sha256.empty() && sha.Hex() != sha256) problem = "O ficheiro chegou danificado. Tenta outra vez.";
    if (problem.empty()) {
        bool written = true;
        const bool read = Unzip(zip, [&](const std::string& name, const std::vector<unsigned char>& data) {
            // Everything in the package is inside one folder with the name of the game
            const size_t inside = name.find('/');
            written = inside == std::string::npos || WriteFile(fresh / fs::u8path(name.substr(inside + 1)), data);
            return written && !cancel;
        });
        if (!written) problem = "Não há espaço no disco para a versão nova.";
        else if (!read || !fs::exists(fresh / kProgram, ec) || !fs::exists(fresh / "data", ec)) problem = "O ficheiro recebido não é uma versão do jogo.";
    }
    if (!problem.empty()) fs::remove_all(work, ec);
    return problem;
}

bool Swap() {
    const fs::path& program = ProgramPath();
    const fs::path home = program.parent_path();
    const fs::path fresh = WorkFolder() / "novo", old = WorkFolder() / "velho";
    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::recursive_directory_iterator it(fresh, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file()) files.push_back(fs::relative(it->path(), fresh));
    }
    if (ec || files.empty()) return false;

    // The program that is running can change its name, but not be written over
    std::vector<std::pair<fs::path, bool>> done;    // where each file went, and whether there was another one there
    bool good = true;
    for (const fs::path& file : files) {
        const fs::path place = file == fs::path(kProgram) ? program : home / file;
        const bool before = fs::exists(place, ec);
        good = !before || Move(place, old / file);
        if (!good) break;
        done.emplace_back(file, before);
        good = Move(fresh / file, place);
        if (!good) break;
    }
    if (good) return true;
    for (auto it = done.rbegin(); it != done.rend(); ++it) {
        const fs::path place = it->first == fs::path(kProgram) ? program : home / it->first;
        fs::remove(place, ec);
        if (it->second) Move(old / it->first, place);
    }
    return false;
}

void Relaunch() {
    const fs::path& program = ProgramPath();
    std::wstring line = L"\"" + program.wstring() + L"\"";
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    PROCESS_INFORMATION born{};
    if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, program.parent_path().c_str(), &start, &born)) return;
    CloseHandle(born.hThread);
    CloseHandle(born.hProcess);
}

void TidyUp() {
    std::error_code ec;
    fs::remove_all(WorkFolder(), ec);
}

}  // namespace drag::win

#endif
