/*
 * diag.c  Notes in the log for when something goes wrong, at no cost while nothing does. A crash logs its place and
 * its stack (on Windows, also a small minidump beside the log). A watchdog thread logs when the main loop has made no
 * turn for 5 seconds, which part of the turn it is stuck in and the game thread's place and stack, and again when the
 * frames come back. Late frames are counted as they are shown; a minute with any gets a line (written by the
 * watchdog's thread, not the game's), and the exit a summary of the run. umvc2-frames.log has each late or heavy
 * frame, with the time and what the turn was spent on, and a line for each fight: the game's thread only notes them
 * in memory, and the watchdog's writes them.
 */

#ifndef _WIN32
#define _GNU_SOURCE     /* dladdr, process_vm_readv */
#endif

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

#include "naomi_host.h"
#include "diag.h"
#include "frame_log.h"
#ifdef MVC2_DC
#include "stage_mods.h"
#endif

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <signal.h>
#else
#include <dlfcn.h>
#include <time.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <sys/uio.h>
#include <sys/resource.h>
#if defined(__GLIBC__)
#include <execinfo.h>
#endif
#endif

volatile int diag_stage;
volatile unsigned diag_turns;
void (*diag_watch_begin)(void);
void (*diag_each_second)(void);

static const char* const stages[] = { "the start", "the events", "the game", "the sound", "the picture's present",
                                      "the menu", "netplay", "the exit", "the saving", "the wait for the frame's time",
                                      "the display" };

static pthread_t watcher;
static volatile int watching;

static const char* stage_name(void) {
    int s = diag_stage;
    return s >= 0 && s < (int)(sizeof stages / sizeof *stages) ? stages[s] : "?";
}

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&t, NULL);
#endif
}

#ifdef _WIN32
/* ---- Windows: places as module+offset, and the code addresses found on a stack ---- */

static HANDLE game_thread;
static char dump_path[1100];
static uintptr_t stack_words[4096];

static int is_code(uintptr_t a) {
    MEMORY_BASIC_INFORMATION m;
    if (a < 0x10000 || VirtualQuery((LPCVOID)a, &m, sizeof m) == 0) {
        return 0;
    }
    return m.State == MEM_COMMIT && m.Type == MEM_IMAGE &&
           (m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

/* a return address: the instruction before it is a call (E8 rel32, or FF /2 through a register or memory) */
static int after_call(uintptr_t a) {
    unsigned char b[8];
    SIZE_T got = 0;
    int i;
    if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(a - 8), b, 8, &got) || got != 8) {
        return 0;
    }
    if (b[3] == 0xE8) {
        return 1;
    }
    for (i = 1; i <= 6; i++) {
        if (b[8 - i - 1] == 0xFF && (b[8 - i] & 0x38) == 0x10) {
            return 1;
        }
    }
    return 0;
}

static const char* place(uintptr_t a, char* buf, size_t size) {
    HMODULE m = NULL;
    char path[MAX_PATH];
    const char* name = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)a, &m) &&
        GetModuleFileNameA(m, path, sizeof path) > 0) {
        name = strrchr(path, '\\') != NULL ? strrchr(path, '\\') + 1 : path;
    }
    snprintf(buf, size, "%s+%lx", name, (unsigned long)(a - (uintptr_t)m));
    return buf;
}

/* the stack from SP, as far as it reads (copied while its thread may be held: no heap, no locks) */
static int copy_stack(uintptr_t sp) {
    int n = 0;
    while (n < 4096) {
        SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(sp + n * sizeof(uintptr_t)), &stack_words[n],
                               256 * sizeof(uintptr_t), &got) ||
            got == 0) {
            break;
        }
        n += (int)(got / sizeof(uintptr_t));
    }
    return n;
}

/* the place it was at, then the stack's words that point into code: its callers among them */
static void log_stack(uintptr_t pc, int words) {
    char at[300];
    int i, shown = 0;
    uintptr_t last = 0;
    host_log("  at %s", place(pc, at, sizeof at));
    for (i = 0; i < words && shown < 32; i++) {
        uintptr_t w = stack_words[i];
        if (w != last && is_code(w) && after_call(w)) {
            host_log("  stack %s", place(w, at, sizeof at));
            last = w, shown++;
        }
    }
}

static void context_pc_sp(const CONTEXT* c, uintptr_t* pc, uintptr_t* sp) {
#if defined(_M_X64) || defined(__x86_64__)
    *pc = (uintptr_t)c->Rip, *sp = (uintptr_t)c->Rsp;
#elif defined(_M_ARM64) || defined(__aarch64__)
    *pc = (uintptr_t)c->Pc, *sp = (uintptr_t)c->Sp;
#else
    *pc = (uintptr_t)c->Eip, *sp = (uintptr_t)c->Esp;
#endif
}

/* the game thread held for a moment, its registers and stack copied, then let go before anything is looked up */
static void game_stack(void) {
    CONTEXT c;
    uintptr_t pc, sp;
    int n;
    if (game_thread == NULL || SuspendThread(game_thread) == (DWORD)-1) {
        return;
    }
    memset(&c, 0, sizeof c);
    c.ContextFlags = CONTEXT_CONTROL;
    if (!GetThreadContext(game_thread, &c)) {
        ResumeThread(game_thread);
        return;
    }
    context_pc_sp(&c, &pc, &sp);
    n = copy_stack(sp);
    ResumeThread(game_thread);
    log_stack(pc, n);
}

typedef BOOL(WINAPI* DUMP_FN)(HANDLE, DWORD, HANDLE, int, const void*, const void*, const void*);

/* MINIDUMP_EXCEPTION_INFORMATION, as dbghelp.h has it */
typedef struct {
    DWORD thread;
    EXCEPTION_POINTERS* pointers;
    BOOL client;
} DUMP_EXCEPTION;

static void write_dump(EXCEPTION_POINTERS* ep) {
    HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
    DUMP_FN dump = dbghelp != NULL ? (DUMP_FN)(void*)GetProcAddress(dbghelp, "MiniDumpWriteDump") : NULL;
    HANDLE f;
    DUMP_EXCEPTION e = { GetCurrentThreadId(), ep, FALSE };
    if (dump == NULL || dump_path[0] == 0) {
        return;
    }
    f = CreateFileA(dump_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        return;
    }
    /* MiniDumpNormal | MiniDumpWithThreadInfo: each thread's stack and registers, no heap; tens of KB */
    if (dump(GetCurrentProcess(), GetCurrentProcessId(), f, 0x1000, ep != NULL ? &e : NULL, NULL, NULL)) {
        host_log("crash: a minidump for the developers in %s", dump_path);
    }
    CloseHandle(f);
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS* ep) {
    static LONG once;
    const EXCEPTION_RECORD* r = ep->ExceptionRecord;
    uintptr_t pc, sp;
    char at[300];
    if (InterlockedExchange(&once, 1) != 0) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    host_log("crash: exception %08lX at %s, in thread %lu%s (the game's thread was in %s, turn %u)",
             (unsigned long)r->ExceptionCode, place((uintptr_t)r->ExceptionAddress, at, sizeof at),
             (unsigned long)GetCurrentThreadId(),
             game_thread != NULL && GetThreadId(game_thread) == GetCurrentThreadId() ? ", the game's" : "",
             stage_name(), diag_turns);
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2) {
        host_log("crash: %s address %p", r->ExceptionInformation[0] == 0 ? "reading" : r->ExceptionInformation[0] == 8
                 ? "running" : "writing", (void*)r->ExceptionInformation[1]);
    }
    context_pc_sp(ep->ContextRecord, &pc, &sp);
    log_stack(pc, copy_stack(sp));
    write_dump(ep);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void on_abort(int sig) {
    CONTEXT c;
    uintptr_t pc, sp;
    (void)sig;
    host_log("crash: the C library's abort (the game's thread was in %s, turn %u)", stage_name(), diag_turns);
    RtlCaptureContext(&c);
    context_pc_sp(&c, &pc, &sp);
    log_stack(pc, copy_stack(sp));
    write_dump(NULL);
    signal(SIGABRT, SIG_DFL);
}

#else
/* ---- Linux: the fault's stack through glibc's unwinder ---- */

void diag_fatal(int sig) {
    host_log("crash: signal %d (the game's thread was in %s, turn %u), its stack:", sig, stage_name(), diag_turns);
#if defined(__GLIBC__)
    {
        void* at[64];
        int n = backtrace(at, 64);
        backtrace_symbols_fd(at, n, 2);
        if (host_log_file != NULL) {     /* umvc2.log too, not only stderr */
            fflush(host_log_file);
            backtrace_symbols_fd(at, n, fileno(host_log_file));
        }
    }
#endif
}

/* ---- Linux: the game thread's place, for the watchdog. A signal's handler notes its registers; its stack is read
   after, by process_vm_readv, which stops at an unmapped page instead of faulting ---- */

extern char __executable_start[], etext[];

static pthread_t game_thread;
static volatile int sampled;
static volatile uintptr_t sample_pc, sample_lr, sample_sp;
static uintptr_t stack_words[1024];

static void on_sample(int sig, siginfo_t* info, void* context) {
    const ucontext_t* u = context;
    (void)sig, (void)info;
#if defined(__arm__)
    sample_pc = u->uc_mcontext.arm_pc, sample_lr = u->uc_mcontext.arm_lr, sample_sp = u->uc_mcontext.arm_sp;
#elif defined(__x86_64__)
    sample_pc = (uintptr_t)u->uc_mcontext.gregs[REG_RIP], sample_lr = 0;
    sample_sp = (uintptr_t)u->uc_mcontext.gregs[REG_RSP];
#elif defined(__i386__)
    sample_pc = (uintptr_t)u->uc_mcontext.gregs[REG_EIP], sample_lr = 0;
    sample_sp = (uintptr_t)u->uc_mcontext.gregs[REG_ESP];
#else
    (void)u;
    sample_pc = sample_lr = sample_sp = 0;
#endif
    sampled = 1;
}

/* the program's own code as an offset for addr2line; a library's as its name and offset */
static const char* place(uintptr_t a, char* buf, size_t size) {
    Dl_info d;
    if (a >= (uintptr_t)__executable_start && a < (uintptr_t)etext) {
        snprintf(buf, size, "program+%lx", (unsigned long)(a - (uintptr_t)__executable_start));
    } else if (dladdr((void*)a, &d) != 0 && d.dli_fname != NULL) {
        const char* name = strrchr(d.dli_fname, '/') != NULL ? strrchr(d.dli_fname, '/') + 1 : d.dli_fname;
        snprintf(buf, size, "%s+%lx", name, (unsigned long)(a - (uintptr_t)d.dli_fbase));
    } else {
        snprintf(buf, size, "%08lx", (unsigned long)a);
    }
    return buf;
}

static void game_stack(void) {
    struct iovec mine, theirs;
    char at[300];
    int i, n, shown = 0, waited;
    ssize_t got;
    uintptr_t last = 0;
    sampled = 0;
    if (pthread_kill(game_thread, SIGUSR2) != 0) {
        return;
    }
    for (waited = 0; !sampled && waited < 200; waited++) {
        sleep_ms(1);
    }
    if (!sampled) {
        host_log("  (its thread didn't answer)");
        return;
    }
    host_log("  at %s", place(sample_pc, at, sizeof at));
    if (sample_lr != 0) {
        host_log("  from %s", place(sample_lr, at, sizeof at));
    }
    mine.iov_base = stack_words, mine.iov_len = sizeof stack_words;
    theirs.iov_base = (void*)sample_sp, theirs.iov_len = sizeof stack_words;
    got = process_vm_readv(getpid(), &mine, 1, &theirs, 1, 0);
    n = got > 0 ? (int)(got / sizeof(uintptr_t)) : 0;
    for (i = 0; i < n && shown < 24; i++) {
        uintptr_t w = stack_words[i];
        if (w != last && w >= (uintptr_t)__executable_start && w < (uintptr_t)etext) {
            host_log("  stack %s", place(w, at, sizeof at));
            last = w, shown++;
        }
    }
}
#endif

/* ---- frames shown late: counted by the game's thread, a minute's written by the watchdog's ---- */

typedef struct {
    unsigned shown, late, long_, stalls;    /* late: over 1.5 frames; long_: over 50 ms; stalls: over 250 ms */
    unsigned timed;                         /* excludes startup and the first frame after a pause */
    double timed_ms, worst_ms, worst_draw, worst_show;
    double worst_at;                        /* seconds into the run */
} FRAMES;

static FRAMES run, minute, done_minute;
static volatile unsigned minutes_done;
static double late_ms;
static uint64_t last_us, minute_us, start_us;
static uint64_t now_us(void);
static void note_frame(double ms, double step_ms);

/* the parts of the turn since the last frame shown */
static uint64_t part_us[DIAG_PARTS], part_from;

void diag_at(int stage) {
    uint64_t now = now_us();
    if (part_from != 0) {
        part_us[diag_stage] += now - part_from;
    }
    part_from = now;
    diag_stage = stage;
}

static uint64_t now_us(void) {
#ifdef _WIN32
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (f.QuadPart == 0) {
        QueryPerformanceFrequency(&f);
    }
    QueryPerformanceCounter(&c);
    return (uint64_t)((double)c.QuadPart * 1e6 / (double)f.QuadPart);
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
#endif
}

static void frame_count(FRAMES* f, double ms, double draw_ms, double show_ms, double at) {
    f->shown++;
    if (ms <= 0) {
        return;
    }
    f->timed++;
    f->timed_ms += ms;
    f->late += ms > late_ms;
    f->long_ += ms > 50;
    f->stalls += ms > 250;
    if (ms > f->worst_ms) {
        f->worst_ms = ms, f->worst_draw = draw_ms, f->worst_show = show_ms, f->worst_at = at;
    }
}

void diag_shown(double hz, double draw_ms, double show_ms) {
    uint64_t now = now_us();
    double ms = 0, at;
    if (start_us == 0) {
        start_us = minute_us = now;
    }
    if (last_us != 0 && hz > 0 && run.shown >= 60) {     /* not the first second's: the start's wait */
        ms = (double)(now - last_us) / 1000.0;
        late_ms = 1500.0 / hz;
    }
    last_us = now;
    diag_at(diag_stage);
    note_frame(ms, hz > 0 ? 1000.0 / hz : 0);
    at = (double)(now - start_us) / 1e6;
    frame_count(&run, ms, draw_ms, show_ms, at);
    frame_count(&minute, ms, draw_ms, show_ms, at);
    if (now - minute_us >= 60000000u) {
        done_minute = minute;
        memset(&minute, 0, sizeof minute);
        minute_us = now;
        minutes_done++;
    }
}

void diag_idle(void) {
    last_us = 0;
}

/* the worst frame's parts, where they were timed */
static const char* parts(const FRAMES* f, char* buf, size_t size) {
    buf[0] = 0;
    if (f->worst_draw >= 0) {
        snprintf(buf, size, " (its drawing %.1f ms, its wait and present %.1f ms)", f->worst_draw, f->worst_show);
    }
    return buf;
}

static void minute_line(const FRAMES* f) {
    int at = (int)f->worst_at;
    uint64_t now = (now_us() - start_us) / 1000000u;
    char split[100];
    if (f->late == 0) {
        return;
    }
    host_log("frames: %u late (over %.1f ms) of %u in the minute to %d:%02d, %u over 50 ms, %u over 250 ms; the worst "
             "%.1f ms at %d:%02d%s", f->late, late_ms, f->shown, (int)(now / 60), (int)(now % 60), f->long_, f->stalls,
             f->worst_ms, at / 60, at % 60, parts(f, split, sizeof split));
}

static void run_summary(void) {
    const FRAMES* f = &run;
    int at = (int)f->worst_at, played = (int)(f->timed_ms / 1000);
    char split[100];
    if (f->shown == 0) {
        return;
    }
    if (f->timed_ms <= 0) {
        host_log("frames: %u shown, unpaced", f->shown);
        return;
    }
    host_log("frames: %u shown in %d:%02d of play (%.2f a second), %u late (over %.1f ms), %u over 50 ms, %u over "
             "250 ms; the worst %.1f ms at %d:%02d%s", f->shown, played / 60, played % 60,
             f->timed * 1000.0 / f->timed_ms, f->late, late_ms, f->long_, f->stalls,
             f->worst_ms, at / 60, at % 60, parts(f, split, sizeof split));
}

/* ---- umvc2-frames.log: each late or heavy frame and each fight ---- */

/* what a turn can have met: read each frame (two calls into the kernel, a microsecond), told apart when it is late */
typedef struct {
    uint64_t cpu_us;                /* the game's thread's own work */
    long preempted, faults;         /* taken off its processor, and pages read from the disk */
    FRAME_LOG io;                   /* the disc's files and the textures made */
} METER;

typedef struct {
    time_t when;
    int kind, millis;
    unsigned frame;
    int state, clock, stage, mod;   /* state: a fight's (VS_*), -1 outside of one */
    double ms;
    float part[DIAG_PARTS];
    METER used;
    /* a fight's */
    unsigned shown, late, heavy, over50;
    double mean, p99, worst, seconds;
    int worst_clock;
} NOTE;

enum { NOTE_LATE, NOTE_HEAVY, NOTE_FIGHT };
enum { NOTES = 128, NOTES_A_RUN = 4000, BINS = 400, BIN_US = 250 };

static FILE* frames_log;            /* the watchdog's thread's; set before it starts */
static NOTE notes[NOTES];
static unsigned notes_in, notes_out, notes_lost;    /* in: the game's thread's; out: the watchdog's */
static METER meter_was;
static int fight_state = -1, fight_clock, fight_stage, fight_mod, fight_seen;

static struct {
    unsigned shown, late, heavy, over50, bins[BINS];
    double ms, work, worst;
    int on, stage, mod, worst_clock, quiet;
} fight;

void host_fight_frame(int state, int clock, int stage, int mod) {
    fight_state = state, fight_clock = clock, fight_stage = stage, fight_mod = mod;
    fight_seen = 1;
}

static void meter_read(METER* m) {
    m->io = fl;
#ifdef __linux__
    {
        struct timespec t;
        struct rusage r;
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
        m->cpu_us = (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
        if (getrusage(RUSAGE_THREAD, &r) == 0) {
            m->preempted = r.ru_nivcsw, m->faults = r.ru_majflt;
        }
    }
#endif
}

static NOTE* note_new(int kind) {
    unsigned in = notes_in;
    NOTE* n = &notes[in % NOTES];
    struct timespec t;
    /* the fights' lines are always kept */
    if ((in >= NOTES_A_RUN && kind != NOTE_FIGHT) || in - __atomic_load_n(&notes_out, __ATOMIC_ACQUIRE) >= NOTES) {
        notes_lost++;
        return NULL;
    }
    memset(n, 0, sizeof *n);
    clock_gettime(CLOCK_REALTIME, &t);
    n->when = t.tv_sec, n->millis = (int)(t.tv_nsec / 1000000), n->kind = kind, n->frame = run.shown;
    return n;
}

static void note_done(void) {
    __atomic_store_n(&notes_in, notes_in + 1, __ATOMIC_RELEASE);
}

static void fight_end(void) {
    NOTE* n;
    if (fight.on && fight.shown >= 60 && (n = note_new(NOTE_FIGHT)) != NULL) {
        unsigned i, above = 0;
        for (i = BINS - 1; i > 0 && (above += fight.bins[i]) <= fight.shown / 100; i--) {
        }
        n->stage = fight.stage, n->mod = fight.mod, n->worst_clock = fight.worst_clock;
        n->shown = fight.shown, n->late = fight.late, n->heavy = fight.heavy, n->over50 = fight.over50;
        n->mean = fight.work / fight.shown, n->p99 = (i + 1) * BIN_US / 1000.0;
        n->worst = fight.worst, n->seconds = fight.ms / 1000;
        note_done();
    }
    memset(&fight, 0, sizeof fight);
}

/* a frame shown ms after the last (0: not timed), where each has step_ms */
static void note_frame(double ms, double step_ms) {
    METER now = {0};
    double part[DIAG_PARTS], work = 0;
    int i, in_fight = fight_seen, late, heavy;
    for (i = 0; i < DIAG_PARTS; i++) {
        part[i] = (double)part_us[i] / 1000.0;
        part_us[i] = 0;
        work += i == DIAG_WAIT || i == DIAG_SHOW ? 0 : part[i];
    }
    fight_seen = 0;
    if (frames_log == NULL || step_ms <= 0) {
        return;
    }
    meter_read(&now);
    if (in_fight && fight.on && (fight.stage != fight_stage || fight.mod != fight_mod)) {
        fight_end();
    }
    fight.quiet = in_fight ? 0 : fight.quiet + 1;
    if (fight.on && fight.quiet >= 30) {
        fight_end();
    }
    if (ms > 0) {
        /* late: a quarter of a frame and more, which shows; heavy: in time, but with less than a quarter left over */
        late = ms > step_ms * 1.25;
        heavy = !late && work > step_ms * 0.75;
        if (in_fight) {
            int bin = (int)(work * 1000 / BIN_US);
            fight.on = 1, fight.stage = fight_stage, fight.mod = fight_mod;
            fight.shown++, fight.late += late, fight.heavy += heavy, fight.over50 += ms > 50;
            fight.bins[bin < BINS ? bin : BINS - 1]++;
            fight.ms += ms, fight.work += work;
            if (ms > fight.worst) {
                fight.worst = ms, fight.worst_clock = fight_clock;
            }
        }
        if (late || heavy) {
            NOTE* n = note_new(late ? NOTE_LATE : NOTE_HEAVY);
            if (n != NULL) {
                n->state = in_fight ? fight_state : -1;
                n->clock = fight_clock, n->stage = fight_stage, n->mod = fight_mod, n->ms = ms;
                for (i = 0; i < DIAG_PARTS; i++) {
                    n->part[i] = (float)part[i];
                }
                n->used = now;
                n->used.cpu_us -= meter_was.cpu_us;
                n->used.preempted -= meter_was.preempted, n->used.faults -= meter_was.faults;
                /* With MVC2_FRAMELOG the main loop resets these counters every frame.
                   Consecutive reads can have the same size but very different durations. */
                if (!getenv("MVC2_FRAMELOG")) {
                    n->used.io.gd_ns -= meter_was.io.gd_ns, n->used.io.gd_bytes -= meter_was.io.gd_bytes;
                    n->used.io.conv_ns -= meter_was.io.conv_ns, n->used.io.tex_conv -= meter_was.io.tex_conv;
                }
                note_done();
            }
        }
    }
    meter_was = now;
}

/* from here on the watchdog's thread */

static const char* fight_place(int stage, int mod) {
    static const char* const names[] = { "AIRSHIP", "DESERT", "FACTORY", "CARNIVAL", "SWAMP", "CAVE", "CLOCK TOWER", "RIVER",
        "ABYSS TEMPLE", "AIRSHIP 2", "DESERT 2", "TRAINING", "CARNIVAL 2", "GARDEN", "CAVE 2", "CLOCK TOWER 2", "RIVER 2" };
    const char* extra = NULL;
#ifdef MVC2_DC
    extra = stage == STAGE_MOD_BASE && mod ? host_stage_mod_name(mod) : NULL;
#else
    (void)mod;
#endif
    return extra != NULL ? extra : stage >= 0 && stage < (int)(sizeof names / sizeof *names) ? names[stage] : "?";
}

#ifdef __linux__
/* one number of a file of the system's, -1 without it */
static long system_number(const char* path) {
    FILE* f = fopen(path, "r");
    long v = -1;
    if (f != NULL) {
        if (fscanf(f, "%ld", &v) != 1) {
            v = -1;
        }
        fclose(f);
    }
    return v;
}

/* what else the PC was at, up to a quarter of a second after the late frame */
static void system_line(void) {
    char path[128];
    double load = -1;
    int card, hw;
    FILE* f = fopen("/proc/loadavg", "r");
    if (f != NULL) {
        if (fscanf(f, "%lf", &load) != 1) {
            load = -1;
        }
        fclose(f);
    }
    fprintf(frames_log, "             system: load %.2f", load);
    for (card = 0; card < 4; card++) {
        long busy, hz = -1;
        snprintf(path, sizeof path, "/sys/class/drm/card%d/device/gpu_busy_percent", card);
        busy = system_number(path);
        for (hw = 0; busy >= 0 && hz < 0 && hw < 12; hw++) {
            snprintf(path, sizeof path, "/sys/class/drm/card%d/device/hwmon/hwmon%d/freq1_input", card, hw);
            hz = system_number(path);
        }
        if (busy >= 0) {
            fprintf(frames_log, ", card %d %ld%% busy", card, busy);
            if (hz > 0) {
                fprintf(frames_log, " at %ld MHz", hz / 1000000);
            }
        }
    }
    fputc('\n', frames_log);
}
#endif

static void notes_write(void) {
    static const char* const states[] = { "setting up", "waiting", "entrances", "ready", "fighting", "over", "win pose",
                                          "boss", "bonus", "leaving" };
    static unsigned lost_told;
    unsigned in = __atomic_load_n(&notes_in, __ATOMIC_ACQUIRE);
    int any = 0;
    if (frames_log == NULL || notes_out == in) {
        return;
    }
    for (; notes_out != in; __atomic_store_n(&notes_out, notes_out + 1, __ATOMIC_RELEASE)) {
        const NOTE* n = &notes[notes_out % NOTES];
        struct tm* tm = localtime(&n->when);
        char when[20] = "?";
        if (tm != NULL) {
            strftime(when, sizeof when, "%H:%M:%S", tm);
        }
        if (n->kind == NOTE_FIGHT) {
            fprintf(frames_log, "%s.%03d FIGHT  on %s: %.0f s, %u frames, %u late (%u over 50 ms), %u heavy; worst %.1f ms "
                    "at clock %d; work a frame %.1f ms, 99%% under %.1f ms\n", when, n->millis, fight_place(n->stage, n->mod),
                    n->seconds, n->shown, n->late, n->over50, n->heavy, n->worst, n->worst_clock, n->mean, n->p99);
            continue;
        }
        any = 1;
        fprintf(frames_log, "%s.%03d %s %6.1f ms  ", when, n->millis, n->kind == NOTE_LATE ? "LATE " : "heavy", n->ms);
        if (n->state < 0) {
            fprintf(frames_log, "not in a fight");
        } else {
            fprintf(frames_log, "%s, %s, clock %d", fight_place(n->stage, n->mod),
                    n->state < (int)(sizeof states / sizeof *states) ? states[n->state] : "?", n->clock);
        }
        fprintf(frames_log, ", frame %u | game %.1f, sound %.1f, picture %.1f, wait %.1f, display %.1f, events %.1f, saving "
                "%.1f, other %.1f | cpu %.1f, preempted %ld, disk faults %ld | files %u KB in %.1f ms, textures %u in %.1f ms\n",
                n->frame, n->part[DIAG_GAME], n->part[DIAG_SOUND], n->part[DIAG_PRESENT], n->part[DIAG_WAIT],
                n->part[DIAG_SHOW], n->part[DIAG_EVENTS], n->part[DIAG_SAVE],
                n->part[DIAG_START] + n->part[DIAG_MENU] + n->part[DIAG_NETPLAY] + n->part[DIAG_EXIT],
                (double)n->used.cpu_us / 1000.0, n->used.preempted, n->used.faults, (unsigned)n->used.io.gd_bytes >> 10,
                (double)n->used.io.gd_ns / 1e6, (unsigned)n->used.io.tex_conv, (double)n->used.io.conv_ns / 1e6);
    }
    if (notes_lost != lost_told) {
        lost_told = notes_lost;
        fprintf(frames_log, "             (%u not written: too many)\n", lost_told);
    }
#ifdef __linux__
    if (any) {
        system_line();
    }
#else
    (void)any;
#endif
    fflush(frames_log);
}

/* umvc2-frames.log beside the game, or MVC2_FRAMES_LOG's file: runs one after another, the older half let go at 1 MB.
   Only where there is a log at all (log = off, and a test run without that variable, have none) */
static void frames_open(void) {
    const char* own = getenv("MVC2_FRAMES_LOG");
    char path[1100], old[1100], when[40] = "";
    time_t now = time(NULL);
    struct tm* tm = localtime(&now);
    if (own == NULL && host_log_file == NULL) {
        return;
    }
    snprintf(path, sizeof path, "%s", own != NULL ? own : host_save_path("umvc2-frames.log"));
    frames_log = fopen(path, "a");
    if (frames_log != NULL && own == NULL && fseek(frames_log, 0, SEEK_END) == 0 && ftell(frames_log) > 1000000) {
        fclose(frames_log);
        snprintf(old, sizeof old, "%s", host_save_path("umvc2-frames.old.log"));
        remove(old);
        rename(path, old);
        frames_log = fopen(path, "a");
    }
    if (frames_log == NULL) {
        return;
    }
    if (tm != NULL) {
        strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", tm);
    }
#ifdef UMVC2_VERSION
    fprintf(frames_log, "\n==== %s, version %s\n", when, UMVC2_VERSION);
#else
    fprintf(frames_log, "\n==== %s\n", when);
#endif
    fflush(frames_log);
    meter_read(&meter_was);
}

/* ---- the watchdog: no turn of the main loop for 5 s, and again at 30 s ---- */

static void* watch(void* arg) {
    unsigned last = diag_turns, minutes = 0;
    int quiet = 0, told = 0, ticks = 0;
    (void)arg;
    if (diag_watch_begin != NULL) {
        diag_watch_begin();
    }
    while (watching) {
        sleep_ms(250);
        notes_write();
        if (minutes != minutes_done) {
            minutes = minutes_done;
            minute_line(&done_minute);
        }
        if (++ticks % 4 == 0 && diag_each_second != NULL) {
            diag_each_second();
        }
        if (diag_turns != last) {
            if (told) {
                host_log("watchdog: frames again after %.1f s", quiet / 1000.0);
            }
            last = diag_turns, quiet = 0, told = 0;
            continue;
        }
        quiet += 250;   /* counted in sleeps, so a PC's own sleep or hibernation doesn't count */
        if ((told == 0 && quiet >= 5000) || (told == 1 && quiet >= 30000)) {
            told++;
            host_log("watchdog: no frame for %d s (turn %u); the game's thread is in %s", quiet / 1000, last,
                     stage_name());
            game_stack();
        }
    }
    return NULL;
}

void diag_start(void) {
#ifdef _WIN32
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &game_thread,
                    THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
    if (!config_log_off()) {    /* log = off: no crash dump either */
        snprintf(dump_path, sizeof dump_path, "%s", host_save_path("umvc2-crash.dmp"));
    }
    SetUnhandledExceptionFilter(on_crash);
    signal(SIGABRT, on_abort);
#else
    {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = on_sample;
        sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigaction(SIGUSR2, &sa, NULL);
        game_thread = pthread_self();
    }
#endif
    frames_open();
    watching = 1;
    if (pthread_create(&watcher, NULL, watch, NULL) != 0) {
        watching = 0;
    }
}

void diag_stop(void) {
    if (watching) {
        watching = 0;
        pthread_join(watcher, NULL);
        fight_end();
        notes_write();
    }
    if (frames_log != NULL) {
        fprintf(frames_log, "==== the end: %u frames shown, %u late by half a frame or more, worst %.1f ms\n", run.shown, run.late,
                run.worst_ms);
        fclose(frames_log);
        frames_log = NULL;
    }
    run_summary();
}
