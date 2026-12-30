// Diagnostic only: appends a native backtrace to flashback.log when the game crashes.
#include "CrashLog.hpp"
#include <csignal>
#include <cstdint>
#include <dlfcn.h>
#include <ucontext.h>
#include <unistd.h>
#include <unwind.h>

namespace bedrocktools::crashlog {
namespace {
constexpr int Signals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE, SIGTRAP};
struct sigaction previous[6];
int logFd = -1;

void text(const char* s) {
    unsigned n = 0;
    while (s[n]) ++n;
    (void)!::write(logFd, s, n);
}

void hex(std::uintptr_t v) {
    char b[19] = "0x";
    for (int i = 0; i < 16; ++i) b[2 + i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 15];
    text(b);
}

void frame(const char* tag, std::uintptr_t pc) {
    Dl_info info{};
    text(tag);
    if (dladdr(reinterpret_cast<void*>(pc), &info) && info.dli_fname) {
        hex(pc - reinterpret_cast<std::uintptr_t>(info.dli_fbase));
        text(" ");
        text(info.dli_fname);
    } else hex(pc);
    text("\n");
}

_Unwind_Reason_Code step(_Unwind_Context* context, void* count) {
    if (++*static_cast<int*>(count) > 40) return _URC_END_OF_STACK;
    if (const auto pc = _Unwind_GetIP(context)) frame("  bt ", pc);
    return _URC_NO_REASON;
}

void handler(int sig, siginfo_t* info, void* context) {
    static volatile sig_atomic_t busy = 0;
    int index = 0;
    while (index < 5 && Signals[index] != sig) ++index;
    if (!busy) {
        busy = 1;
        text("\n==== CRASH signal "); hex(sig);
        text(" address "); hex(reinterpret_cast<std::uintptr_t>(info->si_addr)); text("\n");
#if defined(__aarch64__)
        const auto& m = static_cast<ucontext_t*>(context)->uc_mcontext;
        frame("  pc ", m.pc);
        frame("  lr ", m.regs[30]);
#endif
        int count = 0;
        _Unwind_Backtrace(step, &count);
        fsync(logFd);
    }
    // Hand back to the previous handler so Android still sees the crash.
    sigaction(sig, &previous[index], nullptr);
    if (sig == SIGABRT || info->si_code <= 0) raise(sig);
}
}

void install(int fd) {
    if (fd < 0) return;
    logFd = fd;
    for (int i = 0; i < 6; ++i) {
        struct sigaction current{};
        sigaction(Signals[i], nullptr, &current);
        if ((current.sa_flags & SA_SIGINFO) && current.sa_sigaction == handler) continue;
        struct sigaction action{};
        action.sa_sigaction = handler;
        action.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigemptyset(&action.sa_mask);
        sigaction(Signals[i], &action, &previous[i]);
    }
}
}
