#include "crash_log.h"

#ifdef __SWITCH__

#include <raylib.h>
#include <switch.h>
#include <sys/stat.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

std::FILE* g_log = nullptr;

void WriteLine(int level, const char* text, va_list args) {
    if (g_log == nullptr || level < LOG_INFO) return;
    static const char* const kNames[] = {"", "", "", "INFO ", "AVISO ", "ERRO ", "FATAL ", ""};
    std::fputs(kNames[(level >= 0 && level <= LOG_NONE) ? level : 0], g_log);
    std::vfprintf(g_log, text, args);
    std::fputc('\n', g_log);
    std::fflush(g_log);
    if (level == LOG_FATAL) std::exit(EXIT_FAILURE);
}

// Code addresses are written relative to the start of the program, ready for addr2line on drag_racing.elf
uintptr_t ProgramBase() {
    MemoryInfo info{};
    u32 page = 0;
    if (R_FAILED(svcQueryMemory(&info, &page, reinterpret_cast<u64>(&ProgramBase)))) return 0;
    return info.addr;
}

}  // namespace

extern "C" {

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);

void __libnx_exception_handler(ThreadExceptionDump* ctx) {
    if (g_log != nullptr) {
        const uintptr_t base = ProgramBase();
        std::fprintf(g_log, "CRASH tipo 0x%x endereco 0x%lx\n", ctx->error_desc, static_cast<unsigned long>(ctx->far.x));
        std::fprintf(g_log, "  pc +0x%lx\n  lr +0x%lx\n", static_cast<unsigned long>(ctx->pc.x - base),
                     static_cast<unsigned long>(ctx->lr.x - base));
        uintptr_t fp = ctx->fp.x;
        for (int i = 0; i < 24 && fp != 0 && (fp & 7) == 0; ++i) {
            MemoryInfo info{};
            u32 page = 0;
            if (R_FAILED(svcQueryMemory(&info, &page, fp)) || (info.perm & Perm_R) == 0) break;
            const auto* frame = reinterpret_cast<const uintptr_t*>(fp);
            if (frame[1] == 0) break;
            std::fprintf(g_log, "  #%d +0x%lx\n", i, static_cast<unsigned long>(frame[1] - base));
            if (frame[0] <= fp) break;
            fp = frame[0];
        }
        std::fclose(g_log);
        g_log = nullptr;
    }
    svcBreak(BreakReason_Panic, 0, 0);
}

}  // extern "C"

namespace drag {

void OpenCrashLog(const char* version) {
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/drag_racing", 0777);
    g_log = std::fopen("sdmc:/switch/drag_racing/log.txt", "w");
    if (g_log == nullptr) return;
    std::fprintf(g_log, "Apex Drag Racing %s | modo %s\n", version,
                 appletGetAppletType() == AppletType_Application ? "aplicacao" : "applet");
    std::fflush(g_log);
    SetTraceLogCallback(WriteLine);
}

}  // namespace drag

#else

namespace drag {

void OpenCrashLog(const char*) {}

}  // namespace drag

#endif
