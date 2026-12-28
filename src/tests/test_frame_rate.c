/* needs: gHZ gHZ1 gHZK g0 g40 */
/* 60 and 40 FPS, 120 Hz and the speed of the game (frame_rate.h), and the wait for the game's code (code_wait.h), on a simulated game. The game here does what the real one's code does
   with the places Leonida writes: its settings give the frame time, the lock and the smallest step of the clock, its pacing
   makes a number of refreshes per picture of them, and its clock counts a picture as at least that step. */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#include "this_build.h"
#pragma GCC diagnostic pop
#ifndef HAS_DATA_LOOK
#define HAS_DATA_LOOK 0
#endif

#define N_GROUPS (int)(sizeof GROUPS / sizeof GROUPS[0])
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static uint8_t *image;
static uint64_t g_base = 0x400000, g_cr3 = 1, cr3_now = 1;
static pid_t g_pid = 1;
static int g_on[64], stopped, no_stop, notes, writes;
static uint32_t write_fails, unread;                           /* a place where that goes wrong */
static int64_t clock_ms;
static char logged[1 << 16], note[1024];
static void lg(const char *f, ...) {
    size_t k = strlen(logged);
    va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k - 1, f, a); va_end(a); strcat(logged, "\n");
}
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(note, sizeof note, f, a); va_end(a); notes++; }
static int64_t now_ms(void) { return clock_ms; }
static uint64_t proc_cr3(pid_t pid) { (void)pid; return cr3_now; }
static int own_gone(pid_t pid) { (void)pid; return cr3_now != g_cr3; }
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int left; static void check_left(const char *name, const char *why) { (void)name; (void)why; left = 1; }
static void check_value(const char *name, int ok, const char *f, ...) { (void)name; (void)ok; (void)f; }
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    uint32_t rva = (uint32_t)(va - g_base);
    if (rva == unread || (wr && rva == write_fails)) return -1;
    if (wr) { writes++; memcpy(image + rva, b, n); } else memcpy(b, image + rva, n);
    return 0;
}
static uint32_t kept_at_stop;                                  /* the game's last step before it stands still: the first screen is kept */
static int fake_kill(pid_t pid, int sig) { (void)pid; if (sig == SIGSTOP && no_stop) return -1; stopped = sig == SIGSTOP; if (stopped && kept_at_stop) memcpy(image + HZ_S + 0x2C, &kept_at_stop, 4); return 0; }
static void (*comes_in)(void); static int64_t comes_at;        /* something that happens in the game while Leonida waits */
static int fake_usleep(unsigned us) { clock_ms += us / 1000; if (comes_in && clock_ms >= comes_at) { comes_in(); comes_in = NULL; } return 0; }
#define kill fake_kill
#define usleep fake_usleep
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "tab_base.h"
static int group_state(uint64_t base, const struct pgroup *g) {
    int orig = 0, done = 0;
    for (int i = 0; i < g->n; i++) {
        uint8_t o[2048], w[2048], c[2048];
        hexb(g->l[i].orig, o, sizeof o); line_new(base, &g->l[i], w, sizeof w);
        if (phys_rw(base + g->l[i].rva, c, g->l[i].n, 0)) return S_FAIL;
        orig += !memcmp(c, o, g->l[i].n); done += !memcmp(c, w, g->l[i].n);
    }
    return orig == g->n ? S_ORIG : done == g->n ? S_DONE : S_MIXED;
}
#include "live_code.h"
static int apply_group(uint64_t base, const struct pgroup *g) { (void)base; return lines_write(g->l, g->n, 1); }
#include "cave_guard.h"
static int g_late, g_found_running;
#define OWN_MARK  0xE83F200u
#define OWN_MAGIC 0x4b4f4b434f4c424full
static int64_t gta_age_ms(void) { return clock_ms; }
static int in_own(const struct pgroup *g) { (void)g; return 0; }
static void uc_look(void) {}
#include "frame_rate.h"
#include "code_wait.h"
static int g_cfg[64], g_only_tab;
static const struct { const char *name; int cfg; } TOG[] = { { "Skip intro logos", 1 } };                     /* the rows as in vipatch.c */
static const struct { const char *cfg[2]; int (*get)(void); } OROWS[] = { { { "60 FPS", "40 FPS" }, NULL }, { { "120 Hz" }, NULL } };
#define NTOG 1
#define NOR 2
static void names_site_reset(uint64_t base) { (void)base; }   /* test_names_site.c, test_next_start.c */
#include "next_start.h"
#pragma GCC diagnostic pop

/* ---- the game */
#define AT(l) (image + (l).rva)
static int is_new(const struct pline *l) { return lines_state(l, 1) == S_DONE; }
static void put(uint32_t rva, uint64_t v, size_t n) { memcpy(image + rva, &v, n); }
static void put_float(uint32_t rva, float v) { memcpy(image + rva, &v, 4); }
static uint32_t game_rate = 30;                                /* what its settings ask for */
static void game_settings(void) {                              /* its start and every change of a setting: both setters, both writers of the step */
    for (int k = 3; k <= 4; k++) {
        uint32_t rate = AT(g0[k])[0] == 0xB8 ? AT(g0[k])[1] : game_rate;
        put(FRAME_US, 1000000 / rate, 4);
    }
    for (int k = 5; k <= 6; k++) image[FRAMELOCK] = AT(g40[k])[6];
    for (int k = 1; k <= 2; k++) if (!is_new(&g0[k])) put_float(SPEED_STEP->rva, 1.0f / 30);
}
static int display = 1, output = 60;                           /* 1 = the TV takes 120 Hz */
static void game_opens_screen(void) {
    uint64_t slot; memcpy(&slot, image + HZ_GOT, 8);
    if (slot != g_base + HZ_CAVE) return;
    uint32_t st; memcpy(&st, image + HZ_S + 24, 4);
    if (display) { output = 120; st = 1; } else if (!st) st = 2;     /* hzopen.asm */
    put(HZ_S + 24, st, 4);
}
/* game time per real second on a console that makes every picture in time; *pictures = how many it shows */
static float speed(float *pictures) {
    uint32_t us; float step; memcpy(&us, image + FRAME_US, 4); memcpy(&step, image + SPEED_STEP->rva, 4);
    int rate = (int)(1000000.0f / us), lock = image[FRAMELOCK], top = AT(gHZK[0])[0];
    if (lock == 0xFF) { lock = top / rate; lock = rate >= AT(gHZK[1])[0] ? 1 : lock > 4 ? 4 : lock; }
    float t = (float)lock / output;
    *pictures = 1 / t;
    return (t < step ? step : t) / t;
}
static int near(float a, float b) { return a - b < 0.02f && b - a < 0.02f; }

/* ---- one start of it with Leonida, as play_game and patch_game do it */
static int i60, i40, i120;
#define late g_late
static int64_t waited;                                         /* for the game's code */
static void old_run(void) { logged[0] = note[0] = 0; notes = writes = 0; g_hz_state = 0; }
#define SLOT 0x88033da30ull                                    /* sceVideoOutOpen */
#define NEXT "Some rows count only from the next start of GTA VI"      /* patch_game */
static void leonida(int rate, int hz) {
    old_run();
    memset(g_on, 0, sizeof g_on); g_on[i120] = hz; g_on[i60] = rate == 60; g_on[i40] = rate == 40;
    memcpy(g_cfg, g_on, sizeof g_cfg); next_start(g_base);
    rate_new_game(g_base);
    uint64_t slot, cave = g_base + HZ_CAVE; memcpy(&slot, image + HZ_GOT, 8);
    if (hz_wanted() && slot != cave) {
        if (late) g_hz_off = HZ_LATE;
        else if (!rate_theirs(slot != SLOT)) { lines_write(gHZ, N_LINES(gHZ), 1); if (lines_state(gHZ1, N_LINES(gHZ1)) == S_ORIG) lines_write(gHZ1, N_LINES(gHZ1), 1); put(HZ_S, slot, 8); phys_rw(g_base + HZ_GOT, &cave, 8, 1); }
    }
    else if (hz_wanted()) { uint32_t st; memcpy(&st, image + HZ_S + 24, 4); if (st > 1) g_hz_off = "the display does not take 120 Hz"; }   /* hz_install, the hook is in already */
    g_hz_hook = hz_installed();
    if (!g_hz_off && !g_hz_hook) g_hz_off = "screen hook unavailable";
    struct code_wait w; waited = clock_ms;
    if (code_wait(g_base, N_GROUPS, &w)) return;
    waited = clock_ms - waited;
    if (g_hz_off == HZ_THEIRS) return;
    int i = rate_chosen(), st = i < 0 ? S_DONE : group_state(g_base, &GROUPS[i]);
    if (st == S_MIXED && half_in(GROUPS[i].l, GROUPS[i].n)) st = S_ORIG;
    if (st != S_ORIG) { if (g_waits) notify(NEXT); return; }
    if (i == i40) {
        if (g_again && (!g_hz_off || g_hz_off == HZ_LATE)) { g_waits |= !g_hz_off; g_rate_told = 1; }
        else if (g_hz_off) fps40_left_out(g_hz_off); else g_40_wait = 1;
    } else if (!apply_group(g_base, &GROUPS[i])) {
        uint32_t us = 1000000 / 60;
        if (frame_data_ok()) phys_rw(g_base + FRAME_US, &us, 4, 1);
    }
    if (g_waits) notify(NEXT);
}
static void seconds(int n) { while (n--) { clock_ms += 1000; hz_guard(); hz_tick(); rate_tick(); assert(!stopped); } }
static void fresh(void) {
    static const struct { const struct pline *l; int n; } ALL[] = { { ROW_LINES(g0) }, { ROW_LINES(g40) }, { ROW_LINES(gHZ) }, { ROW_LINES(gHZK) }, { ROW_LINES(gHZ1) } };
    for (int i = 0; i < 5; i++) for (int k = 0; k < ALL[i].n; k++) hexb(ALL[i].l[k].orig, AT(ALL[i].l[k]), (int)ALL[i].l[k].n);
    put(HZ_GOT, SLOT, 8); memset(image + HZ_S, 0, 0x30); put(OWN_MARK, 0, 8);
    put(FRAME_US, 1000, 4); image[FRAMELOCK] = 0xFF;            /* the start values, both versions */
    write_fails = unread = 0; comes_in = NULL; no_stop = late = 0; display = 1; output = 60; game_rate = 30;
}
/* start, screen, 120 Hz known to Leonida while the start value is still there (as seen on 01.002.001), settings read, a minute */
static float play(int rate, int hz, float *pictures) {
    if (late) { game_settings(); leonida(rate, hz); }
    else { leonida(rate, hz); game_opens_screen(); }
    seconds(3);
    if (!late) game_settings();
    seconds(60);
    return speed(pictures);
}
static int has(const char *s) { return strstr(logged, s) != NULL; }
static const struct pline *chosen; static int chosen_n; static unsigned chosen_in;
static int foreign_at;
static void code_loads(void) { for (int k = 0; k < chosen_n; k++) hexb(chosen_in >> k & 1 ? chosen[k].new_ : chosen[k].orig, AT(chosen[k]), (int)chosen[k].n); }
static void other_mod(void) { code_loads(); AT(chosen[foreign_at])[chosen[foreign_at].n - 1] ^= 0x55; }
#undef assert
#define assert(x) ((x) ? (void)0 : (fprintf(stderr, "%d: %s\nspeed %.2f, %.0f pictures, note \"%s\"\n%s\n", __LINE__, #x, (double)s, (double)p, note, logged), abort()))

int main(void) {
    float s = 0, p = 0;
    if (!(image = calloc(1, 0xE840000))) return 1;
    i60 = cfg_index("60 FPS"); i40 = cfg_index("40 FPS"); i120 = cfg_index("120 Hz");
    assert(i60 >= 0 && i40 >= 0 && i120 >= 0);
    for (int k = 0; k < 5; k++) assert(g0[k].rva == g40[k].rva && !strcmp(g0[k].orig, g40[k].orig) && (k > 2 || !strcmp(g0[k].new_, g40[k].new_)));
    float step; hexb(SPEED_STEP->orig, (uint8_t *)&step, 4); assert(step == 1.0f / 30);
    hexb(SPEED_STEP->new_, (uint8_t *)&step, 4); assert(step < 0.001f && step > 0);

    /* the game by itself, and what it does at 120 Hz with nothing else: the fault */
    fresh(); game_settings(); s = speed(&p); assert(near(s, 1) && near(p, 30));
    output = 120; s = speed(&p); assert(near(s, 2) && near(p, 60));

    /* every choice, with 120 Hz on, off, refused by the TV, and loaded late: always the right speed */
    for (int rate = 30; rate <= 60; rate += rate == 30 ? 10 : 20) for (int way = 0; way < 4; way++) {
        fresh(); display = way != 2; late = way == 3; s = play(rate, way != 1, &p);
        assert(near(s, 1));
        int at120 = way == 0 && rate != 30;
        assert(output == (at120 ? 120 : 60) && near(p, rate == 40 && !at120 ? 30 : (float)rate));
        assert(image[FRAMELOCK] == (at120 && rate == 40 ? 3 : 0xFF) && !g_steps && !has("WRONG"));
        if (at120) assert(has(rate == 40 ? "40 FPS: applied" : "each 60 FPS frame on 2 refreshes") && notes == 1 && !strcmp(note, "120 Hz on"));
        if (rate == 30) assert(!notes && !writes && (way == 1 || g_hz_off == HZ_30));   /* nothing is touched, no message */
        if (rate == 40 && !at120) assert(has("40 FPS: left out"));
    }
    /* the frame time before the settings are read: only what the game itself can have written there */
#if HAS_DATA_LOOK
    static const struct { uint32_t us; int lock, ok; } HOLDS[] = { { 1000, 0xFF, 1 }, { 0, 0xFF, 1 }, { 33333, 0xFF, 1 }, { 33333, 2, 1 }, { 25000, 3, 1 },
        { 999, 0xFF, 0 }, { 1001, 0xFF, 0 }, { 4999, 0xFF, 0 }, { 100001, 0xFF, 0 }, { 1000, 5, 0 }, { 0x3D088889, 0xFF, 0 } };
    for (size_t i = 0; i < sizeof HOLDS / sizeof *HOLDS; i++) {
        fresh(); put(FRAME_US, HOLDS[i].us, 4); image[FRAMELOCK] = (uint8_t)HOLDS[i].lock; logged[0] = 0;
        assert(frame_data_ok() == HOLDS[i].ok && has("left alone") == !HOLDS[i].ok);
    }
    fresh(); put(FRAME_US, 0x3D088889, 4); s = play(40, 1, &p);     /* 40 FPS stays out for it: the log says so, the player is told, the speed is right */
    assert(near(s, 1) && has("40 FPS: SKIPPED (its frame time is not as expected)") && strstr(note, "40 FPS could not go in. The speed"));
#endif

    /* another mod at the same rate has written some of the same bytes: a second later all of them are in, and it runs as with Leonida alone */
    for (int rate = 40; rate <= 60; rate += 20) {
        chosen = rate == 60 ? g0 : g40; chosen_n = rate == 60 ? N_LINES(g0) : N_LINES(g40);
        for (chosen_in = 1; chosen_in < (1u << chosen_n) - 1; chosen_in++) {
            fresh(); code_loads(); s = play(rate, 1, &p);
            assert(waited >= FOREIGN_MS && waited < FOREIGN_MS + 100);
            assert(near(s, 1) && near(p, (float)rate) && lines_state(chosen, chosen_n) == S_DONE && notes == 1 && !strcmp(note, "120 Hz on"));
        }
        /* code that is not in yet is waited for, whatever is there already */
        for (chosen_in = 0; chosen_in < 2; chosen_in++) for (int64_t ms = 200; ms <= 3000; ms += 1400) {
            fresh(); code_loads(); for (int k = 1; k < chosen_n; k++) memset(AT(chosen[k]), 0, chosen[k].n);
            comes_in = code_loads; comes_at = clock_ms + ms; s = play(rate, 1, &p);
            assert(!comes_in && waited >= ms && waited < ms + FOREIGN_MS + 100 && near(s, 1) && near(p, (float)rate) && notes == 1);
        }
    }

    /* the chosen one cannot go in although 120 Hz is on */
    for (int rate = 40; rate <= 60; rate += 20) {
        const struct pline *l = rate == 60 ? g0 : g40; int n = rate == 60 ? N_LINES(g0) : N_LINES(g40);
        char want[80]; snprintf(want, sizeof want, "%d FPS could not go in. The speed of the game stays right.", rate);
        for (int k = 0; k < n; k++) for (int how = 0; how < 2; how++) {
            fresh();
            if (how) write_fails = l[k].rva;                   /* a write that fails */
            else if (!k) put_float(l->rva, 1.0f / 90);         /* another mod's step */
            leonida(rate, 1); game_opens_screen();
            if (!how && k) AT(l[k])[l[k].n - 1] ^= 0x55;       /* another mod's byte in its place, too late to leave 120 Hz to it */
            if (how && !k) {                                   /* the step itself cannot be written: said, tried again */
                seconds(3); s = speed(&p);
                assert(notes == 2 && strstr(note, "may run too fast") && has("taking that out FAILED"));
                write_fails = 0; game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && notes == 2);
                continue;
            }
            seconds(3); game_settings(); seconds(2); s = speed(&p);
            assert(near(s, 1) && notes == 2 && strstr(note, want));
            game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && notes == 2);     /* and again after a setting was changed */
        }
        fresh(); put_float(l->rva, 1.0f / 40);                 /* another mod's step that is too large for 120 Hz */
        leonida(rate, 1); game_opens_screen(); put(FRAME_US, 33333, 4); s = speed(&p); assert(near(s, 1.5f));
        seconds(3); s = speed(&p); assert(near(s, 1) && notes == 2 && strstr(note, want));
    }
    /* 60 FPS of another mod, as ours but for its step: up to 120 pictures, each counted as 1/60 s */
    fresh(); lines_write(g0, N_LINES(g0), 1); put_float(SPEED_STEP->rva, 1.0f / 60); leonida(60, 1); game_opens_screen(); game_settings();
    s = speed(&p); assert(near(s, 2) && near(p, 120));
    seconds(3); s = speed(&p); assert(near(s, 1) && g_steps == 1);
    fresh(); lines_write(g0, N_LINES(g0), 1); put_float(SPEED_STEP->rva, 1.0f / 120); leonida(60, 1); game_opens_screen(); game_settings();
    seconds(3); s = speed(&p); assert(near(s, 1) && !g_steps);          /* small enough: left alone */
    fresh(); no_stop = 1; s = play(40, 1, &p); assert(near(s, 1) && has("could not be stopped") && strstr(note, "40 FPS could not go in. The speed"));
    /* missing without 120 Hz, by a write that fails: 40 FPS is left out before, 60 FPS is in patch_game's count */
    for (int way = 0; way < 2; way++) {
        fresh(); display = way; write_fails = g40[4].rva; s = play(40, !way, &p); assert(near(s, 1) && output == 60 && has("40 FPS: left out"));
        fresh(); display = way; write_fails = g40[4].rva; s = play(60, !way, &p); assert(near(s, 1) && output == 60 && !notes);
    }
    /* another mod's own frame rate, there before Leonida or a moment after its hook, 120 Hz on and off: both are left to it, said once, at once */
    for (int rate = 40; rate <= 60; rate += 20) for (int k = 1; k < (rate == 60 ? N_LINES(g0) : N_LINES(g40)); k++) for (int way = 0; way < 4; way++) {
        fresh(); chosen = rate == 60 ? g0 : g40; chosen_n = rate == 60 ? N_LINES(g0) : N_LINES(g40); chosen_in = 0; foreign_at = k;
        if (way & 1) { memset(AT(chosen[1]), 0, chosen[1].n); comes_in = other_mod; comes_at = clock_ms + 60; } else other_mod();
        left = 0; leonida(rate, way < 2); uint64_t slot; memcpy(&slot, image + HZ_GOT, 8);
        assert(slot == SLOT && waited < 200 && !comes_in); game_opens_screen(); game_settings(); seconds(70); s = speed(&p);
        assert(output == 60 && near(s, 1) && notes == 1 && left && !strcmp(note, "Another mod sets the frame rate: Leonida leaves it and 120 Hz to it"));
        for (int j = 0; j < chosen_n; j++) assert(lines_state(&chosen[j], 1) == (j == k ? S_MIXED : S_ORIG));
    }
    /* it has the slot of 120 Hz and the same rate as Leonida: the same */
    for (int rate = 40; rate <= 60; rate += 20) {
        fresh(); chosen = rate == 60 ? g0 : g40; chosen_n = rate == 60 ? N_LINES(g0) : N_LINES(g40); chosen_in = 0x1D; code_loads(); put(HZ_GOT, 0x9000000, 8);
        leonida(rate, 1); uint64_t slot; memcpy(&slot, image + HZ_GOT, 8);
        assert(slot == 0x9000000 && notes == 1 && strstr(note, "leaves it and 120 Hz to it") && lines_state(&chosen[1], 1) == S_ORIG);
    }

    /* the TV refuses the first time the game opens its screen and takes 120 Hz at the second, 4 s later: as if it had taken it at once */
    for (int rate = 40; rate <= 60; rate += 20) {
        fresh(); display = 0; leonida(rate, 1); game_opens_screen(); seconds(4); assert(!notes && output == 60);
        display = 1; game_opens_screen(); seconds(2); game_settings(); seconds(60); s = speed(&p);
        assert(output == 120 && near(s, 1) && near(p, (float)rate) && notes == 1 && !strcmp(note, "120 Hz on"));
    }
    /* 120 Hz that comes on after Leonida gave it up */
    for (int rate = 40; rate <= 60; rate += 20) {
        fresh(); display = 0; s = play(rate, 1, &p); display = 1; game_opens_screen(); assert(output == 120);
        seconds(1); s = speed(&p); assert(near(s, 1) && notes == (rate == 40));
    }
    /* another mod writes over the hook after the screen was opened with it: the output stays at 120 Hz */
    fresh(); leonida(40, 1); game_opens_screen(); AT(gHZ[0])[5] ^= 0x55; seconds(3); game_settings(); seconds(1); s = speed(&p);
    assert(output == 120 && near(s, 1) && has("hook taken out") && strstr(note, "40 FPS left out"));
    /* the same over hzkeep.asm: the game's two calls are its own again, the hook stays */
    for (int k = 1; k < 4; k++) {
        fresh(); leonida(40, 1); assert(lines_state(gHZ1, N_LINES(gHZ1)) == S_DONE); game_opens_screen(); seconds(1); assert(!has("taken out"));
        uint8_t theirs = 0, zero[75] = { 0 };
        if (k < 3) { AT(gHZ1[0])[9] ^= 0x55; theirs = AT(gHZ1[k])[4] ^= 0x55; } else memcpy(AT(gHZ1[0]), zero, sizeof zero);   /* with one of the calls too; zeros */
        seconds(3); game_settings(); seconds(1); s = speed(&p);
        assert(output == 120 && near(s, 1) && near(p, 40) && hz_installed() && has("the two openings: taken out rc 0") && notes == 1);
        for (int i = 1; i < 3; i++) assert(i == k ? AT(gHZ1[i])[4] == theirs : lines_state(&gHZ1[i], 1) == S_ORIG);
    }
    /* between the first close and the second opening the calls stay and the code goes back in */
    fresh(); leonida(40, 1); game_opens_screen(); put(HZ_S + 0x2C, 0x4e100100, 4); AT(gHZ1[0])[9] ^= 0x55; seconds(1);
    assert(lines_state(gHZ1, N_LINES(gHZ1)) == S_DONE && has("the two openings: written again rc 0"));
    /* the game leaves that close out just before it stands still: what counts is what is there then */
    put(HZ_S + 0x2C, 0, 4); AT(gHZ1[0])[9] ^= 0x55; kept_at_stop = 0x4e100100; seconds(1); kept_at_stop = 0; assert(lines_state(gHZ1, N_LINES(gHZ1)) == S_DONE);
    AT(gHZ1[0])[9] ^= 0x55; writes = 0; cr3_now = 2; hz_guard(); assert(!writes && !stopped); cr3_now = 1;                         /* the game closed */
    put(HZ_S + 0x2C, 0xFFFFFFFF, 4); seconds(1); assert(lines_state(&gHZ1[1], 2) == S_ORIG);
    /* one of the two calls is another mod's from the start: 120 Hz goes in and stays all the same */
    for (int k = 1; k < 3; k++) { fresh(); AT(gHZ1[k])[4] ^= 0x55; s = play(40, 1, &p); assert(output == 120 && near(s, 1) && near(p, 40) && hz_installed() && notes == 1); }

    /* the rows changed while the game runs count from its next start; Leonida started again in the running game with them */
    for (int before = 40; before <= 60; before += 20) for (int now = 30; now <= 60; now += now == 30 ? 10 : 20) for (int hz = 0; hz < 2; hz++) {
        fresh(); play(before, 1, &p); assert(output == 120);
        leonida(now, hz); seconds(3); s = speed(&p); assert(near(s, 1) && !g_steps && has("120 Hz: on") == hz);   /* it is, whatever is chosen now */
        game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && near(p, (float)before));
        assert((now == before || now == 30) == !strstr(note, "could not go in"));
    }
    /* the same without our 120 Hz in the game: our own rate is there, not another mod's */
    for (int before = 40; before <= 60; before += 20) {
        fresh(); lines_write(before == 60 ? g0 : g40, before == 60 ? N_LINES(g0) : N_LINES(g40), 1); game_settings();
        late = g_found_running = 1; leonida(100 - before, 1); g_found_running = 0; seconds(3); s = speed(&p);
        assert(g_hz_off == HZ_LATE && !has("another mod") && !strstr(note, "Another mod"));
    }
    /* Leonida loaded again into a game that has been running, by whatever it shows that it was there (own block, screen hook, the other rate): a rate
       that was changed since is not written, one message says when it comes. The same rate: nothing is said, and 40 FPS that cannot go in without 120 Hz is for the log */
    for (int before = 30; before <= 60; before += before == 30 ? 10 : 20) for (int now = 30; now <= 60; now += now == 30 ? 10 : 20) for (int hz = 0; hz < 2; hz++) for (int mark = 0; mark < 2; mark++) {
        if (!mark && (before == 30 || !hz)) continue;           /* nothing of Leonida's to see: a first load */
        fresh(); play(before, hz, &p); if (mark) put(OWN_MARK, OWN_MAGIC, 8);
        float shown; speed(&shown); static uint8_t was[8][8]; for (int k = 0; k < N_LINES(g40); k++) memcpy(was[k], AT(g40[k]), g40[k].n);
        late = g_found_running = 1; int waits = now == 60 ? before != 60 : now == 40 ? before == 60 : before == 60 || (before == 40 && hz);
        leonida(now, hz); g_found_running = 0; if (waits) assert(!strcmp(note, NEXT)); int first = notes; seconds(5); s = speed(&p);
        for (int k = 0; k < N_LINES(g40); k++) assert(!memcmp(was[k], AT(g40[k]), g40[k].n));
        assert(near(s, 1) && near(p, shown) && !has("could not go in") && !has("another mod") && first == waits && notes == waits + (output == 120));
        game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && near(p, shown) && rate_chosen() == (now == 40 && before == 30 && hz ? i40 : before == 60 ? i60 : before == 40 && (hz || now == 40) ? i40 : now == 40 ? i40 : -1));
    }
    /* the first load into a running game puts 60 FPS in; and again: it is in, and nothing was changed: no message about 120 Hz */
    fresh(); late = g_found_running = 1; s = play(60, 1, &p); assert(near(s, 1) && near(p, 60) && !g_again && g_hz_off == HZ_LATE);
    put(OWN_MARK, OWN_MAGIC, 8); leonida(60, 1); seconds(3); assert(!notes);
    leonida(60, 0); seconds(3); assert(!notes);
    /* both choices on in settings.txt: the first one counts, and nothing waits */
    fresh(); play(60, 1, &p); late = 1; put(OWN_MARK, OWN_MAGIC, 8); old_run(); g_on[i60] = g_on[i40] = g_cfg[i60] = g_cfg[i40] = 1; next_start(g_base); assert(g_again && !g_waits && g_on[i60]);
    /* 40 FPS on a TV that does not take 120 Hz: the next start does not change that, so the message stays the one with the reason */
    fresh(); display = 0; play(40, 1, &p); put(OWN_MARK, OWN_MAGIC, 8); late = 1; leonida(40, 1); seconds(3); assert(has("40 FPS: left out") && !g_waits);
    /* another mod's rate in it: its message */
    fresh(); put(OWN_MARK, OWN_MAGIC, 8); chosen = g0; chosen_n = N_LINES(g0); chosen_in = 0; foreign_at = 3; other_mod(); late = 1; leonida(60, 1); seconds(3);
    assert(notes == 1 && strstr(note, "Another mod sets the frame rate") && !g_waits); g_found_running = 0;
    /* the very same bytes in a game that has just started with Leonida there: they can only be another mod's */
    for (int before = 40; before <= 60; before += 20) {
        fresh(); lines_write(before == 60 ? g0 : g40, before == 60 ? N_LINES(g0) : N_LINES(g40), 1); leonida(100 - before, 1); game_opens_screen();
        assert(output == 60 && notes == 1 && strstr(note, "Another mod sets the frame rate"));
    }
    /* a game 3.0.0 left too fast: the game's own 30 at 120 Hz, or 40 FPS that did not go in */
    for (int now = 30; now <= 60; now += now == 30 ? 10 : 20) for (int hz = 0; hz < 2; hz++) {
        fresh(); lines_write(gHZ, N_LINES(gHZ), 1); put(HZ_GOT, g_base + HZ_CAVE, 8); game_opens_screen(); game_settings();
        s = speed(&p); assert(near(s, 2));
        late = 1; leonida(now, hz); seconds(3); s = speed(&p); assert(near(s, 1));
    }

    /* the screen at 120 Hz by something else, our hook not in: the game's own 30, and a 40 that was left out; 60 FPS is right by itself */
    for (int rate = 30; rate <= 60; rate += rate == 30 ? 10 : 20) for (int way = 0; way < 2; way++) {
        fresh(); late = way; leonida(rate, way); output = 120; game_settings(); seconds(3); s = speed(&p);
        assert(near(s, rate == 60 ? 1 : 2) && !g_steps);
        for (int i = 0; i < 20; i++) { s = speed(&p); if (i < FAST_SECONDS) assert(near(s, rate == 60 ? 1 : 2)); speed_seen((uint32_t)(s * 1000), 1000); seconds(1); }
        s = speed(&p); assert(near(s, 1) && g_steps == (rate != 60) && has("something else had the screen at 120 Hz") == (rate != 60));
        game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && g_steps == 2 * (rate != 60));                 /* its settings put the step back */
    }
    /* at 60 Hz nothing is touched: single fast seconds (a hitch before them, a save), slow motion, a clock a little ahead */
    fresh(); leonida(30, 0); game_settings(); writes = 0;
    static const uint32_t MS[] = { 1000, 1300, 1300, 1000, 1149, 1150, 1100, 600, 2900, 2900, 1000 };
    for (int k = 0; k < 5; k++) for (size_t i = 0; i < sizeof MS / sizeof *MS; i++) { speed_seen(MS[i], 1000); seconds(1); }
    assert(!writes && !g_steps && g_fast < FAST_SECONDS);
    for (int k = 0; k < 3 * FAST_SECONDS; k++) assert(!speed_seen(1100, 1000));
    for (int k = 1; k < FAST_SECONDS; k++) assert(!speed_seen(2000, 1000));
    speed_seen(0, 1);                                           /* a second that does not count: from the start again */
    for (int k = 1; k < FAST_SECONDS; k++) assert(!speed_seen(1151, 1000));
    seconds(1); assert(!writes && !g_steps);
    assert(speed_seen(1151, 1000) && !speed_seen(1151, 1000)); seconds(1); assert(g_steps == 1);
    leonida(30, 0); assert(!g_fast);

    /* what the log says about the screen: for every choice what it really does, once, and why 40 FPS is not there */
#define SHOWS(n) do { for (int k = 0; k < 10; k++) rate_second(n, 1000); } while (0)
    static const struct { int rate, hz, tv; uint32_t pictures; const char *line; } SHOWN[] = {
        { 40, 1, 1, 40, "Screen: at 120 Hz (40.0 pictures a second, 3 refreshes each); 120 Hz: accepted; Frame Rate 40 FPS: in; Resolution 1440p\n" },
        { 40, 1, 1, 30, "Screen: at 120 Hz (30.0 pictures a second, 3 refreshes each); 120 Hz: accepted; Frame Rate 40 FPS: in, but the console does not make 40 here; Resolution 1440p\n" },
        { 40, 1, 1, 20, "Screen: as at 60 Hz (20.0 pictures a second, 3 refreshes each); 120 Hz: accepted; Frame Rate 40 FPS: in, but the screen is not at 120 Hz; Resolution 1440p\n" },
        { 40, 1, 0, 30, "Screen: as at 60 Hz (30.0 pictures a second, 2 refreshes each); 120 Hz: the display does not take 120 Hz; Frame Rate 40 FPS: left out, it needs 120 Hz; Resolution 1440p\n" },
        { 40, 0, 1, 30, "120 Hz: 120 Hz is off in settings.txt; Frame Rate 40 FPS: left out, it needs 120 Hz" },
        { 30, 1, 1, 30, "Screen: as at 60 Hz (30.0 pictures a second, 2 refreshes each); 120 Hz: neither 60 nor 40 FPS is on, and the game's own 30 FPS stays at 60 Hz; Frame Rate 30 FPS: the game's own" },
        { 60, 1, 1, 33, "Screen: at 120 Hz (33.0 pictures a second, 2 refreshes each); 120 Hz: accepted; Frame Rate 60 FPS: in" },
        { 60, 1, 1, 27, "Screen: rate not known, too few pictures to tell (27.0 pictures a second, 2 refreshes each); 120 Hz: accepted" } };
    for (size_t i = 0; i < sizeof SHOWN / sizeof *SHOWN; i++) {
        fresh(); display = SHOWN[i].tv; play(SHOWN[i].rate, SHOWN[i].hz, &p);
        if (image[FRAMELOCK] == 0xFF) image[FRAMELOCK] = 2;     /* the game writes what it picked there */
        SHOWS(90); SHOWS(90); assert(!has("Screen: "));         /* catching up after the load */
        for (int k = 0; k < 9; k++) rate_second(SHOWN[i].pictures, 1000);
        rate_second(0, 1); assert(!has("Screen: "));            /* a pause: ten seconds in a row */
        SHOWS(SHOWN[i].pictures); assert(has(SHOWN[i].line));
        logged[0] = 0; SHOWS(SHOWN[i].pictures); assert(!logged[0]);
    }
    fresh(); play(40, 1, &p); SHOWS(40); SHOWS(40); SHOWS(40); logged[0] = 0;
    SHOWS(15); assert(!logged[0]); SHOWS(20); assert(has("Screen: as at 60 Hz"));                    /* 120 Hz lost while playing; a slow stretch says nothing */
    logged[0] = 0; SHOWS(40); assert(has("Screen: at 120 Hz")); for (int i = 0; i < 9; i++) SHOWS(i & 1 ? 40 : 20);
    logged[0] = 0; SHOWS(20); SHOWS(40); assert(!logged[0]);    /* five lines per game */
    fresh(); AT(g0[4])[0] ^= 0x55; play(60, 1, &p); image[FRAMELOCK] = 2; SHOWS(30); SHOWS(30); SHOWS(40); assert(has("Frame Rate 60 FPS: left to the other mod"));
    /* both answers of the console are in the log: a refusal, then the second one */
    fresh(); display = 0; leonida(40, 1); game_opens_screen(); seconds(2); assert(has("the console says this screen does not take it") && !has("accepted"));
    display = 1; game_opens_screen(); seconds(1); assert(has("ConfigureOutput = 0x0, accepted") && has("120 Hz: on"));

    /* the game closes: nothing is written into it any more */
    fresh(); leonida(30, 1); g_hz_hook = 1; put(HZ_S + 24, 1, 4); writes = 0;
    cr3_now = 2; rate_tick(); assert(!writes); cr3_now = 1; rate_tick(); assert(writes == 1);
    /* a place that cannot be read for a moment: no verdict, no message */
    fresh(); leonida(60, 1); game_opens_screen(); AT(g0[4])[0] ^= 0x55; unread = SPEED_STEP->rva; seconds(3); assert(notes == 1);
    unread = g0[4].rva; seconds(1); s = speed(&p); assert(near(s, 1) && notes == 1);
    unread = 0; game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && notes == 2);
    /* 40 FPS into a game that has its settings already: its frame time and lock follow at once */
    fresh(); leonida(40, 1); game_opens_screen(); game_settings(); seconds(3); s = speed(&p); assert(near(s, 1) && near(p, 40) && image[FRAMELOCK] == 3);
    puts("frame rate: every choice at 60 and 120 Hz, what cannot go in, late screens, started again, the right speed in each");
    return 0;
}
