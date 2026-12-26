/* needs: gFP */
/* The FPS counter's code, run for real: the patch lines go into a block laid out like the game, the game's functions are
   stand-ins in C, and the payload's row and tick (fps_counter.h) work on the same memory. x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#pragma GCC diagnostic pop

static uint64_t g_base;
static uint8_t *at(uint32_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
#define U32(rva) (*(uint32_t *)at(rva))

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_own = 1, g_on[1], writes, dead;
static uint8_t *dead_at;                                        /* this place cannot be read or written */
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    if (dead || (dead_at && a <= (uint64_t)(uintptr_t)dead_at && (uint64_t)(uintptr_t)dead_at < a + n)) return -1;
    if (w) { writes++; memcpy((void *)(uintptr_t)a, b, n); } else memcpy(b, (void *)(uintptr_t)a, n);
    return 0;
}
static int cfg_index(const char *k) { assert(!strcmp(k, "FPS counter")); return 0; }
static int hexb(const char *h, uint8_t *o) { int n = 0; unsigned v; while (*h && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; } return n; }
static int is(const struct pline *l, const char *hex) { uint8_t b[1024]; assert(l->n <= sizeof b); hexb(hex, b); return !memcmp(b, at(l->rva), l->n); }
static int live_state(const struct pline *l, int n) {
    assert(l == gFP && n == 2);
    int cave = is(&l[0], l[0].new_), free_ = is(&l[0], l[0].orig), on = is(&l[1], l[1].new_), off = is(&l[1], l[1].orig);
    return on && cave ? 1 : off && (cave || free_) ? 0 : -1;
}
static int live_write(const struct pline *l, int n, int on) {   /* the cave first; off: it stays */
    if (live_state(l, n) < 0) return -1;
    if (on) hexb(l[0].new_, at(l[0].rva));
    hexb(on ? l[1].new_ : l[1].orig, at(l[1].rva));
    writes++;
    if (!on) assert(!at(FP_ON)[0]);                             /* never while the game may come to it */
    return 0;
}
static int live_set(const char *name, int on) { cfg_index(name); return live_write(gFP, 2, on); }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static int said = -1; static char text[192];
static void check_value(const char *name, int ok, const char *f, ...) { cfg_index(name); said = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
static void check_none(const char *name) { cfg_index(name); said = -1; }
#include "fps_counter.h"
#define BOX (*(struct fp_box *)at(FP_BOX))

/* ---------------------------------------------------------------- the game */
static struct { uint8_t a[0x18]; float work; uint8_t b[0x220 - 0x1C]; uint64_t start; } timer;
_Static_assert(offsetof(__typeof__(timer), start) == 0x220, "as asm/fps_counter.asm reads them");
static struct screen { uint64_t a; void *root; } screen;
static struct root { uint64_t *vt; } root;
static struct { uint64_t type; struct screen *screen; uint64_t texts[8]; } counter;   /* rbx */
static char calls[16]; static int right_type = 1;
static void called(char c) { size_t n = strlen(calls); assert(n < sizeof calls - 1); calls[n] = c; calls[n + 1] = 0; }
static uint8_t frame[0x100] __attribute__((aligned(16)));      /* the update's frame: rbp is its middle */
#define RBP (frame + 0x80)
#define ALIGNED() assert(!((uintptr_t)__builtin_frame_address(0) & 15))
/* a stand-in leaves nothing in the registers a function may use */
#define TRASH() __asm__ volatile("mov $-1, %%rcx; mov %%rcx, %%rdx; mov %%rcx, %%rsi; mov %%rcx, %%rdi; mov %%rcx, %%r8; mov %%rcx, %%r9; mov %%rcx, %%r10; mov %%rcx, %%r11; " \
    "pcmpeqd %%xmm0, %%xmm0; movdqa %%xmm0, %%xmm4; movdqa %%xmm0, %%xmm3" ::: "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "xmm0", "xmm3", "xmm4")
static int game_is(void *o, uint32_t *type) { ALIGNED(); assert(o == &root && *type == 0x77665544); called('t'); TRASH(); return right_type; }
static void game_detach(uint64_t layers, uint32_t name, void *o) { ALIGNED(); assert(layers == 0x1122334455667788 && name == 0xABCD && o == (right_type ? &root : NULL) && counter.screen); called('d'); TRASH(); }
static void game_drop(uint64_t layers, uint32_t *name) { ALIGNED(); assert(layers == 0x1122334455667788 && name == &U32(FP_LAYER)); called('r'); TRASH(); }
static void game_screen(void *c, void *s) { ALIGNED(); assert(c == &counter && !s); counter.screen = NULL; called('s'); TRASH(); }
static void game_unbind(void *t) { ALIGNED(); assert(t == counter.texts && !counter.screen); called('u'); TRASH(); }
/* the game's texts: made in the update's own place, handed over one by one, then shown */
static char said_[3][24]; static int texts;
static void game_format(char *to, const char *how, ...) { ALIGNED(); assert((uint8_t *)to == RBP - 0x50 && !strcmp(how, "%5.1f")); va_list v; va_start(v, how); vsnprintf(to, 24, how, v); va_end(v); TRASH(); }
static void game_assign(uint8_t *text, const char *s) { ALIGNED(); assert(text == (uint8_t *)&counter + 0x18 + 8 * texts && texts < 3); strcpy(said_[texts++], s); TRASH(); }
static void stand_in(uint32_t rva, uint64_t f) { uint8_t c[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; memcpy(c + 2, &f, 8); memcpy(at(rva), c, sizeof c); }
#define FN(f) (uint64_t)(uintptr_t)(void *)&(f)

/* one update from the site on, with every register filled and rsp aligned; both ways on are "mov eax, n; ret" */
__attribute__((visibility("hidden"))) uint64_t g_site, g_rbx, g_rbp, g_kept[3];
__asm__(".text\n.globl run_update\nrun_update:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"
        "mov g_rbx(%rip), %rbx; mov g_rbp(%rip), %rbp; mov $0x1313131313, %r13; mov $-1, %rcx; mov %rcx, %rdx; mov %rcx, %rsi; mov %rcx, %rdi\n"
        "mov %rcx, %r8; mov %rcx, %r9; mov %rcx, %r10; mov %rcx, %r11; mov %rcx, %r12; mov %rcx, %r14; mov %rcx, %r15\n"
        "pcmpeqd %xmm0, %xmm0; movdqa %xmm0, %xmm1; movdqa %xmm0, %xmm2; movdqa %xmm0, %xmm3; movdqa %xmm0, %xmm4\n"
        "sub $8, %rsp; lea 1f(%rip), %rax; mov %rax, (%rsp); mov %rcx, %rax; jmp *g_site(%rip)\n"
        "1: mov %r15, g_kept(%rip); mov %rbp, 8+g_kept(%rip); mov %r13, 16+g_kept(%rip)\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern int run_update(void);
enum { PRINT = 1, EXIT = 2 };
static double fps(void) { return strtod(said_[0], NULL); }
static double cpu(void) { return strtod(said_[1], NULL); }
static int makes;
/* the game's update: nothing while the byte is 0, the screen when there is none yet, then the site */
static int update(void) {
    if (!at(FP_ON)[1]) { at(FP_ON)[1] = 1; at(FP_ON)[0] = 0; }
    if (at(FP_ON)[0] != 1) return 0;
    if (!at(FP_ON)[2]) { counter.screen = &screen; at(FP_ON)[2] = 1; makes++; }
    assert(is(&gFP[1], gFP[1].new_));                           /* never without our code */
    memset(frame, 0xEE, sizeof frame);
    texts = 0; memset(said_, 0, sizeof said_);
    int way = run_update();
    assert(g_kept[1] == g_rbp && g_kept[2] == 0x1313131313);
    assert(way == EXIT ? !texts : texts == 3 && !strcmp(said_[2], "-") && g_kept[0] == (uint64_t)(uintptr_t)counter.texts);   /* no number behind "GPU:" */
    for (int i = 0; i < 0x100; i++) {                           /* of the update's frame only what is meant to change */
        int o = i - 0x80;
        assert(frame[i] == 0xEE || (way == PRINT && o >= -0x50 && o < -0x30) || (way == EXIT && o >= -0x34 && o < -0x30));
    }
    return way;
}
static void frame_of(double ms) { timer.start += (uint64_t)(ms / 0.0001 + 0.5); U32(FP_FRAME)++; }
static int near_(double a, double b) { return fabs(a - b) <= b * 0.002 + 0.051; }   /* one place behind the point */
static void play(double ms, double ms2, int frames, int every, int times) {
    for (int i = 0; i < frames; i++) { frame_of(i & 1 ? ms2 : ms); for (int k = 0; i % every == 0 && k < times; k++) assert(update() == PRINT); }
}
static void fresh(void) {
    memset(at(FP_BOX), 0, sizeof(struct fp_box)); memset(at(FP_ON), 0, 3); memset(&counter, 0, sizeof counter);
    for (int i = 0; i < 2; i++) hexb(gFP[i].orig, at(gFP[i].rva));
    calls[0] = 0; makes = writes = g_on[0] = 0; right_type = 1; timer.start = 5000000; timer.work = 12; U32(FP_FRAME) = 0xFFFFFFF0u;
    *(void **)at(FP_TIMER) = &timer;
}

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m;
    static uint64_t vt[6]; vt[5] = FN(game_is); root.vt = vt; screen.root = &root;
    stand_in(FP_DETACH, FN(game_detach)); stand_in(FP_DROP, FN(game_drop)); stand_in(FP_SCREEN, FN(game_screen)); stand_in(FP_UNBIND, FN(game_unbind));
    stand_in(FP_FORMAT, FN(game_format)); stand_in(FP_ASSIGN, FN(game_assign)); strcpy((char *)at(FP_FLOAT), "%5.1f");
    memcpy(at(FP_SHOW), "\xB8\x01\0\0\0\xC3", 6); memcpy(at(FP_EXIT), "\xB8\x02\0\0\0\xC3", 6);
    *(float *)at(FP_TICK_MS) = 0.0001f; *(uint64_t *)at(FP_LAYERS) = 0x1122334455667788; U32(FP_LAYER) = 0xABCD; U32(FP_TYPE) = 0x77665544;
    g_site = g_base + gFP[1].rva; g_rbx = (uint64_t)(uintptr_t)&counter; g_rbp = (uint64_t)(uintptr_t)RBP;

    /* off: nothing written, nothing run */
    fresh(); fp_tick(); assert(!writes && fpr_get() == 0 && !update());

    /* on: code, request, then the game's byte, before and after the game asked for its option; the row says on at once */
    for (int asked = 0; asked < 2; asked++) {
        fresh(); at(FP_ON)[1] = (uint8_t)asked;
        assert(!fpr_set(1)); g_on[0] = 1;
        assert(fpr_get() == 1 && BOX.want == 1 && at(FP_ON)[0] == 1 && at(FP_ON)[1] == 1 && !at(FP_ON)[2]);
        assert(update() == PRINT && makes == 1 && fps() == 0 && cpu() == 0);   /* no number yet */
    }
    /* the numbers, over the wrap of the frame number too: steady, uneven, with more or fewer updates than frames */
    static const struct { double a, b, fps; int every, times; } F[] = { { 1000 / 30., 1000 / 30., 30, 1, 1 }, { 25, 25, 40, 1, 1 }, { 1000 / 60., 1000 / 60., 60, 1, 1 },
        { 1000 / 120., 1000 / 120., 120, 1, 1 }, { 1000 / 60., 1000 / 30., 40, 1, 1 }, { 1000 / 60., 1000 / 60., 60, 1, 2 }, { 1000 / 60., 1000 / 60., 60, 2, 1 }, { 5, 5, 200, 1, 1 }, { 400, 400, 2.5, 1, 1 } };
    for (size_t i = 0; i < sizeof F / sizeof *F; i++) {
        fresh(); assert(!fpr_set(1));
        play(F[i].a, F[i].b, 402, F[i].every, F[i].times);
        assert(near_(fps(), F[i].fps) || (F[i].a != F[i].b && fabs(fps() - F[i].fps) < 1.5));
        assert(near_(cpu(), 1000 / 12.) && BOX.shown >= 2);
    }
    /* the average of the half second, and nothing of the one before */
    fresh(); assert(!fpr_set(1)); assert(update() == PRINT);
    for (int i = 0; i < 50; i++) { timer.work = i & 1 ? 8 : 16; frame_of(10.01); assert(update() == PRINT); }
    assert(BOX.shown == 1 && fabs(cpu() - 1000 / 12.) < 1);
    timer.work = 4; play(10.01, 10.01, 50, 1, 1);
    assert(BOX.shown == 2 && near_(cpu(), 250));
    /* numbers the game does not have: 0, never a wrong one */
    static const float NONE[] = { 0, -3, NAN };
    for (int i = 0; i < 3; i++) { timer.work = NONE[i]; play(20, 20, 60, 1, 1); assert(near_(fps(), 50) && cpu() == 0); }
    timer.work = 10; play(20, 20, 60, 1, 1); assert(near_(cpu(), 100));
    *(void **)at(FP_TIMER) = NULL; assert(update() == PRINT && near_(fps(), 50)); *(void **)at(FP_TIMER) = &timer;
    /* a minute without an update (a menu): the time in between is not counted */
    uint32_t shown = BOX.shown;
    play(20, 20, 3, 1, 1); timer.start += 600000000; U32(FP_FRAME) += 100;
    assert(update() == PRINT && BOX.shown <= shown + 1 && near_(fps(), 50)); play(20, 20, 30, 1, 1); assert(near_(fps(), 50));
    /* the game's clock began again, lower than before: half a second later the numbers go on */
    timer.start = 1000; shown = BOX.shown; play(5, 5, 250, 1, 1); assert(BOX.shown >= shown + 2 && near_(fps(), 200)); play(20, 20, 60, 1, 1);
    /* a load took the HUD and its screen: made again */
    makes = 0; counter.screen = NULL; assert(update() == PRINT && !at(FP_ON)[2] && update() == PRINT && makes == 1 && counter.screen);

    /* off: the game's own way down in its order, then the byte; our code goes only after that. On again works. */
    for (int k = 0; k < 3; k++) {
        g_on[0] = 1; fp_tick(); calls[0] = 0; right_type = k != 1; if (k == 2) counter.screen = NULL, at(FP_ON)[2] = 1;
        assert(!fpr_set(0)); g_on[0] = 0;
        assert(fpr_get() == 0 && !BOX.want && at(FP_ON)[0] == 1);
        fp_tick(); assert(fp_code() == 1);                      /* the game has not come by yet */
        assert(update() == EXIT && !strcmp(calls, k == 2 ? "u" : "tdrsu"));
        assert(!at(FP_ON)[0] && at(FP_ON)[1] == 1 && !at(FP_ON)[2] && !counter.screen && !BOX.time0 && !BOX.cpu.n && BOX.fps == 0 && BOX.cpu_fps == 0);
        assert(!update());
        fp_tick(); assert(fp_code() == 0 && fpr_get() == 0);
        writes = 0; fp_tick(); assert(!writes);
        makes = 0; assert(!fpr_set(1)); g_on[0] = 1; play(25, 25, 40, 1, 1); assert(makes == 1 && counter.screen && near_(fps(), 40));
    }
    /* on again before the game has taken it down */
    assert(!fpr_set(0) && !fpr_set(1)); calls[0] = 0; assert(update() == PRINT && !calls[0]);
    /* the game took the byte back between our write and its end: the tick asks again */
    at(FP_ON)[0] = 0; fp_tick(); assert(at(FP_ON)[0] == 1 && said == CHECK_OK && !strncmp(text, "40.0 FPS, CPU 100.0", 20));
    for (int i = 0; i < 5; i++) fp_tick();
    assert(said == CHECK_WAITS);
    play(25, 25, 40, 1, 1); fp_tick(); assert(said == CHECK_OK);

    /* a game start with the option on: the code is in, the tick does the rest; not before the block is there */
    fresh(); g_on[0] = 1; live_write(gFP, 2, 1); g_own = 0; writes = 0; fp_tick(); assert(!writes && fpr_get() == -1);
    g_own = 1; assert(fpr_get() == 1); fp_tick(); assert(BOX.want == 1 && at(FP_ON)[0] == 1 && update() == PRINT);
    /* not the game's bytes, other code at the site, memory that cannot be reached: nothing is switched on */
    fresh(); at(FP_ON)[2] = 7; assert(fpr_set(1) && fp_code() == 0 && !at(FP_ON)[0]);
    fresh(); at(gFP[1].rva)[0] = 0xE8; assert(fpr_get() == -1 && fpr_set(1) && !at(FP_ON)[0]); g_on[0] = 1; writes = 0; fp_tick(); assert(!writes);
    fresh(); dead_at = at(FP_BOX); assert(fpr_set(1) && !at(FP_ON)[0]); dead_at = NULL;
    fresh(); assert(!fpr_set(1)); g_on[0] = 1; at(FP_ON)[0] = 9; fp_tick(); assert(said == CHECK_WRONG && at(FP_ON)[0] == 9);
    fresh(); dead = 1; assert(fpr_set(0) && fpr_set(1)); dead = 0;
    puts("FPS counter tests passed");
    return 0;
}
