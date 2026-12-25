/*
 * state_watch.c  The host's watch on the undo log's pages (state_undo.c): pages made read-only, and the
 * fault of a first write reported and let go on (Windows: VirtualProtect and a vectored handler; Linux: mprotect
 * and SIGSEGV; the 3DS: svcControlProcessMemory and libctru's exception handler, or, where those are missing (an
 * emulator), none: the log compares). None on the PSP yet.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "naomi_host.h"
#include "naomi_state.h"

/* MVC2_STATE_FAULTS=2: faults in main RAM only, the rest compared, as on the 3DS */
static int in_ram(const void* p, size_t n) {
    const unsigned char* lo = HOST_RAM(SH4_RAM_BASE);
    return (const unsigned char*)p >= lo && (const unsigned char*)p + n <= lo + host_ram_size;
}

static int faults_mode(void) {
    const char* e = getenv("MVC2_STATE_FAULTS");
    return e != NULL ? atoi(e) : 1;
}

#if defined(_WIN32)
#include <stdlib.h>
#include <windows.h>

static LONG CALLBACK on_fault(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2 &&
        r->ExceptionInformation[0] == 1 && state_undo_written((void*)r->ExceptionInformation[1])) {
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static int protect(void* p, size_t n, int read_only) {
    DWORD old;
    return VirtualProtect(p, n, read_only ? PAGE_READONLY : PAGE_READWRITE, &old) != 0;
}

static const STATE_WATCH watch = { 4096, protect }, compare = { 4096, NULL },
                         ram = { 4096, protect, 0, 0, in_ram };

/* MVC2_STATE_FAULTS=0: none, the log compares, as on a host without them */
const STATE_WATCH* state_watch_host(void) {
    static int on;
    if (faults_mode() == 0) {
        return &compare;
    }
    if (!on) {
        AddVectoredExceptionHandler(1, on_fault);
        on = 1;
    }
    return faults_mode() == 2 ? &ram : &watch;
}

#else
#include <signal.h>
#include <string.h>
#include <sys/mman.h>

static struct sigaction before;

static void on_fault(int sig, siginfo_t* si, void* ctx) {
    if (state_undo_written(si->si_addr)) {
        return;
    }
    /* not main RAM's: what would have happened */
    if (before.sa_flags & SA_SIGINFO && before.sa_sigaction != NULL) {
        before.sa_sigaction(sig, si, ctx);
    } else if (before.sa_handler != SIG_DFL && before.sa_handler != SIG_IGN) {
        before.sa_handler(sig);
    } else {
        signal(SIGSEGV, SIG_DFL);
        raise(SIGSEGV);
    }
}

static int protect(void* p, size_t n, int read_only) {
    return mprotect(p, n, read_only ? PROT_READ : PROT_READ | PROT_WRITE) == 0;
}

#ifdef __arm__
#define COLD 32     /* an A9's faults cost more than its copies: hot pages kept longer */
#else
#define COLD 0
#endif
static const STATE_WATCH watch = { 4096, protect, 0, 0, NULL, COLD }, ram = { 4096, protect, 0, 0, in_ram, COLD };

const STATE_WATCH* state_watch_host(void) {
    static int on;
    if (!on) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = on_fault;
        sa.sa_flags = SA_SIGINFO | SA_NODEFER;
        sigemptyset(&sa.sa_mask);
        if (sigaction(SIGSEGV, &sa, &before) != 0) {
            return NULL;
        }
        on = 1;
    }
    return faults_mode() == 2 ? &ram : &watch;
}

#endif
