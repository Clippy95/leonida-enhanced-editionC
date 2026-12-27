/* needs: gRL */
/* No Relationship Loss: the real sites and cave (the bytes in game/<version>/) with every number of points, and what the payload says about
   it. The two natives behind the sites run on the PC only with the eboot (not in this repository). x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop

static uint64_t g_base;
static uint8_t *at(uint64_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_own = 1, g_on[1], reads, dead_from = 1 << 30, said;
static long g_play_s;
static char logged[256], text[192]; static int verdict;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { assert(!w); if (reads++ >= dead_from) return -1; memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { assert(!strcmp(k, "No relationship loss")); return 0; }
static int live_get(const char *n) { cfg_index(n); return at(RL_EVENT)[0] == 0xE9; }
static int live_set(const char *n, int on) {
    cfg_index(n);
    if (on) line(&gRL[0], gRL[0].new_);
    for (int i = 1; i < 3; i++) line(&gRL[i], on ? gRL[i].new_ : gRL[i].orig);
    return 0;
}
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); said++; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_none(const char *n) { cfg_index(n); text[0] = 0; verdict = -1; }
static void check_value(const char *n, int ok, const char *f, ...) { cfg_index(n); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
#include "relationship.h"
#define BOX (*(struct rl_box *)at(RL_BOX))

/* ---- one pass through a site: all registers in and out */
enum { AX, BX, CX, DX, SI, DI, BP, R8, R9, R10, R11, R12, R13, R14, R15, NREG };
__attribute__((visibility("hidden"))) uint64_t g_r[NREG], g_site;
__asm__(".text\n.globl run_site\nrun_site:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
        "mov g_r(%rip),%rax; mov 8+g_r(%rip),%rbx; mov 16+g_r(%rip),%rcx; mov 24+g_r(%rip),%rdx; mov 32+g_r(%rip),%rsi; mov 40+g_r(%rip),%rdi; mov 48+g_r(%rip),%rbp\n"
        "mov 56+g_r(%rip),%r8; mov 64+g_r(%rip),%r9; mov 72+g_r(%rip),%r10; mov 80+g_r(%rip),%r11; mov 88+g_r(%rip),%r12; mov 96+g_r(%rip),%r13; mov 104+g_r(%rip),%r14; mov 112+g_r(%rip),%r15\n"
        "call *g_site(%rip)\n"
        "mov %rax,g_r(%rip); mov %rbx,8+g_r(%rip); mov %rcx,16+g_r(%rip); mov %rdx,24+g_r(%rip); mov %rsi,32+g_r(%rip); mov %rdi,40+g_r(%rip); mov %rbp,48+g_r(%rip)\n"
        "mov %r8,56+g_r(%rip); mov %r9,64+g_r(%rip); mov %r10,72+g_r(%rip); mov %r11,80+g_r(%rip); mov %r12,88+g_r(%rip); mov %r13,96+g_r(%rip); mov %r14,104+g_r(%rip); mov %r15,112+g_r(%rip)\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void run_site(void);

static uint8_t *obj;                            /* the game's object at RL_MGR */
static int32_t points(int mod, int32_t n, uint32_t name) {
    uint64_t in[NREG];
    for (int i = 0; i < NREG; i++) in[i] = 0x1111111111111111ull * (uint64_t)(i + 1);
    in[AX] = 0xABCDull << 32 | (uint32_t)n; in[mod ? R12 : CX] = (uint64_t)(uintptr_t)obj; in[R13] = name;
    memcpy(g_r, in, sizeof in);
    g_site = g_base + (mod ? RL_MOD : RL_EVENT);
    run_site();
    for (int i = 0; i < NREG; i++) assert(i == AX || i == (mod ? CX : BX) || g_r[i] == in[i]);
    assert(g_r[mod ? CX : BX] == (mod ? 100u : 43u));           /* the instruction that was there: the upper limit, or the value */
    return (int32_t)g_r[AX];
}
#define LEVELLOSS 0x97452F44u
#define LEVELGAIN 0x39465B8Fu

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m; obj = at(0x200000);
    memset(at(gRL[0].rva - 0x100), 0xCC, 0x400);                /* a jump beside the code stops there */
    BOX = (struct rl_box){ 0, 0, 0, 0 };
    uint64_t p = (uint64_t)(uintptr_t)obj; memcpy(at(RL_MGR), &p, 8);
    assert(gRL[1].rva == RL_EVENT && gRL[2].rva == RL_MOD && gRL[0].rva + gRL[0].n <= RL_BOX);
    int32_t value = 43, level = 1, upper = 100;
    memcpy(obj + 0x17C, &value, 4); memcpy(obj + 0x194, &level, 4); memcpy(obj + 0x188, &upper, 4);
    at(RL_EVENT)[gRL[1].n] = at(RL_MOD)[gRL[2].n] = 0xC3;       /* the game goes on here: ret */

    /* off: the game's own instruction, none of our code; on */
    live_set("No relationship loss", 0); assert(rlr_get() == 0);
    assert(points(0, -5, 7) == -5 && points(1, -5, 7) == -5 && !BOX.events);
    assert(!rlr_set(1) && rlr_get() == 1);
    static const int32_t N[] = { 0, 1, -1, 5, -5, 100, -100, 127, 128, -128, -129, 65536, -65536, INT32_MAX, INT32_MIN, INT32_MIN + 1 };
    static const uint32_t NAME[] = { 0, 7, LEVELGAIN, LEVELLOSS, LEVELLOSS + 1, LEVELLOSS - 1, 0xFFFFFFFFu };
    uint32_t events = 0, held = 0, passed = 0; int32_t last = 0;
    for (int mod = 0; mod < 2; mod++) for (unsigned k = 0; k < sizeof NAME / sizeof *NAME; k++) for (unsigned i = 0; i < sizeof N / sizeof *N; i++) {
        int through = mod && NAME[k] == LEVELLOSS;              /* only the second native knows "levelloss" */
        int32_t got = points(mod, N[i], NAME[k]);
        assert(got == (N[i] < 0 && !through ? 0 : N[i]));
        events++;
        if (N[i] < 0 && through) passed++; else if (N[i] < 0) { held++; last = N[i]; }
        assert(BOX.events == events && BOX.held == held && BOX.passed == passed && BOX.last == last);
    }
    /* off again: as before */
    assert(!rlr_set(0) && !rlr_get() && points(0, -5, 7) == -5 && points(1, -5, 7) == -5 && BOX.events == events);
    assert(!rlr_set(1));

    /* ---- the log: nothing is read before he is in the game; the first value, then changes only */
    reads = 0; g_on[0] = 1; rl_tick(); assert(!reads && !said && !text[0]);
    g_play_s = 1; g_on[0] = 0; rl_new_game(); rl_tick(); assert(said == 1 && !strcmp(logged, "Relationship: 43 of 100, level 1") && !text[0]);
    rl_tick(); assert(said == 1);
    value = 40; memcpy(obj + 0x17C, &value, 4); rl_tick(); assert(said == 2 && !strcmp(logged, "Relationship: 40 of 100, level 1, was 43, level 1"));
    level = 2; memcpy(obj + 0x194, &level, 4); rl_tick(); assert(said == 3);
    g_own = 0; g_on[0] = 1; rl_tick(); assert(!text[0] && rlr_get() == -1); g_own = 1;
    BOX = (struct rl_box){ 9, 4, -3, 1 }; rl_tick();
    assert(verdict == CHECK_OK && !strcmp(text, "40 of 100, level 2; 4 of 9 changes were a loss and held back, the last one -3; 1 to a lower level by a script"));
    /* its code is not in the game (another mod's bytes there): no "ok" */
    live_set("No relationship loss", 0); rl_tick(); assert(!text[0] && verdict == -1 && said == 3); live_set("No relationship loss", 1); rl_tick(); assert(verdict == CHECK_OK && text[0]);
    /* not readable, or not a relationship: no line in the log, and the note says it */
    static const int32_t odd[][2] = { { -1, 1 }, { 101, 1 }, { 50, -1 }, { 50, 4 } };
    for (int i = 0; i < 4; i++) { memcpy(obj + 0x17C, &odd[i][0], 4); memcpy(obj + 0x194, &odd[i][1], 4); rl_tick(); assert(said == 3 && verdict == CHECK_WAITS); }
    memcpy(obj + 0x17C, &value, 4); memcpy(obj + 0x194, &level, 4);
    for (int d = 0; d < 4; d++) { reads = 0; dead_from = d; text[0] = 0; rl_tick(); assert(said == 3 && !text[0]); }
    dead_from = 1 << 30; p = 0; memcpy(at(RL_MGR), &p, 8); verdict = -1; rl_tick(); assert(said == 3 && verdict == CHECK_WAITS);
    puts("No Relationship Loss tests passed");
    return 0;
}
