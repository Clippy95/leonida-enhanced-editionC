/* needs: gSI */
/* First Person Sights: the real site and cave (the bytes in game/<version>/) through a player's aims, and what the payload says about it. The
   game's function around the site runs on the PC only with the eboot (not in this repository). x86-64 only. */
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
#include "data_log.h"
#pragma GCC diagnostic pop

static uint64_t g_base;
static uint8_t *at(uint64_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_own = 1, g_on[1], reads, broken;
static long g_play_s;
static char text[192]; static int verdict;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { assert(!w); reads++; if (broken) return -1; memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { assert(!strcmp(k, "First person sights")); return 0; }
static int live_get(const char *n) { cfg_index(n); return at(SI_SITE)[0] == 0xE9; }
static int live_set(const char *n, int on) { cfg_index(n); if (on) line(&gSI[0], gSI[0].new_); line(&gSI[1], on ? gSI[1].new_ : gSI[1].orig); return 0; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { cfg_index(n); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
#include "sights.h"
#define BOX (*(struct si_box *)at(SI_BOX))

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


#define ON 0xE6454F59u
#define OFF 0x5EEE3E6Au
static uint8_t *aim, *ped, *part, *view, *mgr, *slot; static uint32_t frame = 100, ms = 0xFFFFFC00u;
static void p64(void *a, void *v) { memcpy(a, &v, 8); }
static void p32(void *a, uint32_t v) { memcpy(a, &v, 4); }
static uint32_t g32(void *a) { uint32_t v; memcpy(&v, a, 4); return v; }
static struct { uint32_t start, iron, l2, done, id; int other; } w = { 2, 1, 1, 0, ON, 0 };
/* one frame, 33 ms: what the game starts from when it looks at the prompts, 2 or 3 */
static uint32_t look(void) {
    uint64_t in[NREG];
    for (int i = 0; i < NREG; i++) in[i] = 0x1111111111111111ull * (uint64_t)(i + 1);
    in[BX] = (uint64_t)(uintptr_t)aim; in[R14] = (uint64_t)(uintptr_t)ped + (w.other ? 8 : 0); in[R12] = 0xABCDEF00 | w.iron;
    p32(aim + 0xC58, w.start); p32(aim + 0xCB0, w.l2 << 24 | (0x9E3779B9u * ms & 0xFEFFFFFFu));
    uint8_t *a = mgr + 0x2000, *b = a + 0x40, *c = a + 0x80;     /* three prompts done in this frame, ours in the middle, or one */
    p32(a + 0x24, 7); p32(b + 0x24, w.id); p32(b + 0x20, w.done); p32(c + 0x24, w.id == ON ? OFF : 8); p32(c + 0x20, 3);
    p64(mgr + 0x3000, a); p64(mgr + 0x3008, b); p64(mgr + 0x3010, c);
    p32(mgr + 0xE94, w.done ? 3 : frame & 1);
    p32(at(FRAME_COUNT), ++frame); p32(at(PR_CLOCK), ms += 33);
    memcpy(g_r, in, sizeof in); g_site = g_base + SI_SITE; run_site();
    for (int i = 0; i < NREG; i++) assert(i == AX || i == CX || i == DX || i == SI || i == DI || (i >= R8 && i <= R11) || g_r[i] == in[i]);
    assert(g_r[AX] == (uint64_t)(uintptr_t)mgr);                /* the instruction that was there */
    return g32(aim + 0xC58);
}
static void looks(int n, uint32_t want) { while (n--) assert(look() == want); }
static void away(int n) { frame += (uint32_t)n; ms += 33u * (uint32_t)n; w.done = 0; w.l2 = 1; }   /* L2 let go, and again after n frames */

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m; aim = at(0x200000); ped = at(0x202000); part = at(0x203000); view = at(0x204000); mgr = at(0x210000);
    memset(at(gSI[0].rva - 0x80), 0xCC, 0x300); memset(&BOX, 0, sizeof BOX);
    assert(gSI[1].rva == SI_SITE && gSI[0].rva + gSI[0].n <= SI_BOX);
    p64(at(PLAYER_PED), ped); p64(at(SI_PROMPTS), mgr); p64(mgr + 0xE98, mgr + 0x3000);
    uint8_t *ride = at(SI_RIDE); ride[0] = 0x48; ride[1] = 0xB8; p64(ride + 2, part); p32(ped + 0x9C, 0x60003); p32(ped + 8 + 0x9C, 0x60004);
    memcpy(ride + 10, "\x81\xFF\x03\x00\x06\x00\x74\x02\x31\xC0\xC3", 11);                                          /* mov rax, part; his handle in edi? else 0; ret */
    p32(part + 0x10, ~0x820u); p32(view + 0x98, 2);
    uint8_t *table = at(0x220000); slot = table + 0x54 * 0x110 + 0x10 + 15 * 16;                 /* 128 groups: the key's own one is 0x54 */
    p32(at(FOV_REG_CNT), 0x80); p64(at(FOV_REG_TBL), table); p32(slot, 0x2B95EA5E); p64(slot + 8, view);
    p32(slot + 16, 0x2B95EA5E); p64(slot + 24, view);           /* behind its group: not looked at */

    /* off: the game's own instruction, none of our code */
    at(SI_SITE)[gSI[1].n] = 0xC3;                               /* the game goes on here: ret */
    live_set("First person sights", 0); assert(!sir_get());
    assert(at(SI_SITE)[0] == 0x48 && !BOX.aims);
    assert(!sir_set(1) && sir_get() == 1);

    /* who never presses R3 has the game's own aims */
    looks(20, 2); away(10); looks(20, 2); assert(BOX.aims == 2 && !BOX.raised && !BOX.press && !BOX.want);
    /* R3 while he aims: the game makes 3 of the 2. L2 let go: the prompt ends some frames later */
    w.done = 50; looks(10, 2); assert(BOX.want == 1 && BOX.press == 1); w.l2 = 0; looks(3, 2);
    w.done = 0; looks(2, 3); assert(BOX.kept == 1);             /* he keeps the sights until the gun is down */
    away(30); looks(20, 3); assert(BOX.raised == 1);            /* the next L2 */
    w.other = 1; looks(1, 2); w.other = 0; looks(1, 3); assert(BOX.aims == 3);
    /* R3 again: the game makes 2 of the 3, and the next aims stay without */
    w.done = 51; looks(5, 3); assert(!BOX.want && BOX.press == 2); away(30); looks(5, 2); assert(BOX.press == 2 && BOX.aims == 4);
    /* a prompt a second R3 undoes: on, off, on within an aim */
    w.done = 52; looks(3, 2); w.done = 0; looks(3, 2); assert(!BOX.want); w.done = 52; looks(3, 2); assert(BOX.want == 1 && BOX.press == 5);
    /* L2 again at once, the prompt of the last aim goes only then */
    w.l2 = 0; looks(2, 2); w.l2 = 1; looks(5, 2); w.done = 0; looks(5, 3); assert(BOX.want == 1 && BOX.press == 5);
    /* long after L2 changed an end is an R3 (he aims without holding L2, and the prompt was done from the start) */
    w.done = 53; looks(1, 3); w.l2 = 0; looks(1, 3); ms += 1000 - 2 * 33; looks(1, 3); w.done = 0; looks(1, 3); assert(BOX.want == 1 && BOX.press == 7);
    w.done = 54; looks(1, 3); w.l2 = 1; looks(1, 3); ms += 999 - 2 * 33; looks(1, 3); w.done = 0; looks(1, 2); assert(!BOX.want && BOX.press == 8);
    w.done = 55; looks(1, 2); assert(BOX.want == 1);
    /* the same prompt after a pause: as it was. Another one: R3 before the first look */
    frame += 500; looks(3, 2); assert(BOX.want == 1); frame += 500; w.done = 56; looks(3, 3); assert(!BOX.want); w.done = 57; looks(3, 3); assert(!BOX.want);
    away(9); looks(1, 2); w.id = OFF; w.done = 58; looks(2, 2); assert(BOX.want == 1); w.id = ON; away(9); looks(4, 3);
    /* the frames an aim may miss: three */
    uint32_t aims = BOX.aims; frame += 2; looks(1, 3); assert(BOX.aims == aims); frame += 3; looks(1, 3); assert(BOX.aims == aims + 1);

    /* not ours: a scope, a weapon that starts with its sights, another ped, in a vehicle, getting in, third person, no view */
    struct si_box was = BOX;
#define NOTHING(on, back) do { on; uint32_t s = w.start; int other = w.other; w.done = 60; looks(3, s); w.done = 0; looks(3, s); back; if (!other) was.frame = 0; \
    assert(!memcmp(&was, &BOX, sizeof was)); } while (0)
    NOTHING(w.other = 1, w.other = 0);
    NOTHING(w.iron = 0, w.iron = 1); NOTHING(w.start = 3, w.start = 2); NOTHING(w.start = 4, w.start = 2); NOTHING(w.start = 1, w.start = 2);
    NOTHING(p32(part + 0x10, 0x20), ;); NOTHING(p32(part + 0x10, 0x800), p32(part + 0x10, 0));
    NOTHING(p64(ride + 2, NULL), p64(ride + 2, part));
    NOTHING(p32(view + 0x98, 1), ;); NOTHING(p32(view + 0x98, 3), p32(view + 0x98, 2));
    NOTHING(p32(slot, 1), p32(slot, 0x2B95EA5E)); NOTHING(p64(slot + 8, NULL), p64(slot + 8, view));
    NOTHING(p32(at(FOV_REG_CNT), 0), p32(at(FOV_REG_CNT), 0x80)); NOTHING(p64(at(FOV_REG_TBL), NULL), p64(at(FOV_REG_TBL), table));
    looks(3, 3);                                                /* and then as he wanted it */
    assert(!sir_set(0) && !sir_get()); assert(!sir_set(1)); looks(1, 3);

    /* ---- the log */
    text[0] = 0; reads = 0; g_on[0] = 1; si_tick(); assert(!reads); g_play_s = 1; g_on[0] = 0; si_tick(); g_on[0] = 1; g_own = 0; si_tick(); assert(!reads && !text[0] && sir_get() == -1); g_own = 1;
    live_set("First person sights", 0); si_tick(); assert(!text[0]); live_set("First person sights", 1);     /* left out, or another mod's bytes */
    broken = 1; si_tick(); assert(!text[0]); broken = 0;
    BOX = (struct si_box){ .aims = 9, .raised = 4, .press = 3, .want = 1, .kept = 2 }; si_tick();
    assert(verdict == CHECK_OK && !strcmp(text, "9 aims in first person, 4 with the sights from the start; R3 changed it 3 times, now with sights; 2 prompts ended without R3"));
    BOX.want = 0; si_tick(); assert(strstr(text, "now without;"));
    BOX.aims = 0; si_tick(); assert(verdict == CHECK_WAITS);
    puts("First Person Sights tests passed");
    return 0;
}
