/* needs: gHZ gHZK g0 g40 */
/* Fixed or variable, and the frame lock of the VRR Low FPS row (vrr.h), beside a game that makes pictures and a screen that shows them: a fixed
   one at its next refresh, a variable one as soon as they are ready, within what the lock allows. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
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
#pragma GCC diagnostic pop
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static uint8_t *image;
static const uint64_t g_base = 0x400000;
static const char *g_hz_off; static const char HZ_THEIRS[] = "theirs";
static uint64_t g_cr3 = 1, cr3 = 1; static pid_t g_pid;
static int g_on[N_GROUPS], g_again, hz = 1, code = S_DONE, unread, writes, said; static char logged[1 << 16], check[200];
static double us, rate = 1596.3, lost, held;                           /* real time, ticks a us, us the ticks stood still (rest), us between two lines of ours */
static int64_t now_ms(void) { return 1000 + (int64_t)(us / 1000); }
#define TICKS(t) ((uint64_t)(((t) - lost) * rate) + 77777)
static uint64_t ticks(void) { if (rand() % 5 == 0) us += held; return TICKS(us); }
#define VRR_TICKS() ticks()
static void lg(const char *f, ...) { size_t k = strlen(logged); va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k - 1, f, a); va_end(a); strcat(logged, "\n"); }
static void check_value(const char *n, int ok, const char *f, ...) { (void)n; va_list a; va_start(a, f); vsnprintf(check, sizeof check, f, a); va_end(a); said = ok; }
static int cfg_index(const char *n) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, n)) return i; assert(0); return -1; }
static int hz_on(void) { return hz; }
static uint64_t proc_cr3(pid_t p) { (void)p; return cr3; }
static int rate_chosen(void) { int a = cfg_index("60 FPS"), b = cfg_index("40 FPS"); return g_on[a] ? a : g_on[b] ? b : -1; }
static int group_state(uint64_t b, const struct pgroup *g) { (void)b; (void)g; return code; }
static int lines_state(const struct pline *l, int n) { (void)l; (void)n; return code; }
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    if (unread) return -1;
    if (wr) { assert(va == g_base + FRAMELOCK && n == 1 && (*(uint8_t *)b == 2 || *(uint8_t *)b == 3)); writes++; }     /* nothing else is ever written */
    if (wr) memcpy(image + (va - g_base), b, n); else memcpy(b, image + (va - g_base), n);
    return 0;
}
#include "vrr.h"

/* ---- the game and the screen */
static double R = 8341.67;                             /* us a refresh */
#define LOCK image[FRAMELOCK]
static int variable, frozen, on3; static double work = 20, spread = 2, shown, grid; static int64_t number;
static double jitter(void) { double s = 0; for (int i = 0; i < 6; i++) s += (double)rand() / RAND_MAX - .5; return s; }
static void put(int64_t n, int at, uint64_t v) { memcpy(image + FLIP_TIMES + (n & 15) * 0x90 + at, &v, 8); }
static void picture(void) {                            /* the next one: its number now, its time when it is on the screen */
    int lock = LOCK == 0xFF ? 2 : LOCK;
    double ready = shown + (work + spread * jitter()) * 1000, t = shown + lock * R;
    if (!variable) { if (ready > t) t = ready; t = grid + (double)(int64_t)((t - grid) / R + .999) * R; if (t < shown + (lock - .5) * R) t += R; grid = t; }
    else if (ready > t) { double most = shown + (lock - 1) * R + 20850; t = ready <= most ? ready : most + R > ready ? most + R : ready; }
    put(number, 0x78, TICKS(t + 20 * jitter()));
    shown = t; number++; put(number, 0, (uint64_t)number);
}
static void run(double seconds) {
    for (double end = us + seconds * 1e6; us < end; us += 50000) {
        while (!frozen && shown < us) picture();
        if (frozen) shown = us;
        vrr_tick();
        if (LOCK == 3) on3++;
    }
}
static int has(const char *s) { return strstr(logged, s) != NULL; }
static int count(const char *s) { int n = 0; for (const char *p = logged; (p = strstr(p, s)); p++) n++; return n; }
static void start(int fps, int row, int vrr) {
    memset(g_on, 0, sizeof g_on); if (fps) g_on[cfg_index(fps == 60 ? "60 FPS" : "40 FPS")] = 1;
    g_on[cfg_index(VRR_LOW)] = row; variable = vrr; hz = 1; code = S_DONE; g_hz_off = NULL; g_again = frozen = unread = writes = on3 = 0; cr3 = 1; logged[0] = 0; work = 20; spread = 2; held = 0; R = 8341.67;
    memset(image + FLIP_TIMES, 0, 16 * 0x90); for (int i = 0; i < 16; i++) put(i, 0, (uint64_t)-1);
    LOCK = fps == 40 ? 3 : 2; memset(image + PLAYER_PED, 1, 8); vrr_new_game();
}
static void fps(double f) { work = 1000 / f; }
int main(void) {
    image = calloc(1, 0xE840000); assert(image);
    static const double SPEEDS[] = { 28, 31, 34, 37, 42, 48, 55, 90 };

    /* what the screen is: never wrong, at any frame rate, lock and row; said once */
    for (int v = 0; v < 2; v++) for (int f = 40; f <= 60; f += 20) for (int row = 0; row < 2; row++) for (size_t s = 0; s < 8; s++) for (int wide = 0; wide < 2; wide++) {
        start(f, row, v); fps(SPEEDS[s]); spread = wide ? 5 : 1.5; run(90);
        assert(!has(v ? "Screen: fixed" : "Screen: variable") && count("Screen: ") <= 1);
        if (!v || f == 40 || !row) assert(!writes);                    /* fixed, 40 FPS or switched off: the lock is never touched */
        if ((f == 60 && (s == 4 || s == 5)) || (f == 40 && s == 1)) assert(count("Screen: ") == 1);   /* well inside what tells */
        if (s == 7) assert(!writes);
    }
    start(60, 1, 1); fps(32); spread = 3; run(120); assert(has("Screen: variable") && LOCK == 3);   /* slow all the time, as a base PS5 at 1440p */
    start(60, 1, 0); fps(32); spread = 5; run(240); assert(has("Screen: fixed") && !writes);

    /* the first 20 s after a load do not count, nor what comes in a load, a pause or with the player gone */
    start(60, 1, 1); fps(45); run(19); assert(!logged[0]); run(15); assert(has("Screen: variable") && !writes && said == CHECK_OK);
    start(60, 1, 1); fps(45); for (int i = 0; i < 40; i++) { run(3); frozen = 1; run(.4); frozen = 0; } assert(count("Screen: ") <= 1 && !has("fixed"));
    start(60, 1, 1); fps(45); memset(image + PLAYER_PED, 0, 8); run(60); assert(!logged[0]);
    memset(image + PLAYER_PED, 1, 8); run(19); assert(!logged[0]); frozen = 1; run(30); assert(!logged[0] && said == CHECK_WAITS); frozen = 0; run(15); assert(has("Screen: variable"));

    /* 60 FPS on a variable screen: 3 for the slow place, 2 again after it, and it stays where it belongs */
    start(60, 1, 1); fps(45); run(40); assert(LOCK == 2 && !writes);
    fps(31); run(2); assert(LOCK == 3 && writes == 1 && has("frame lock 3 (under 36 FPS)")); run(60); assert(LOCK == 3 && writes == 1);
    fps(37); run(30); assert(LOCK == 3 && writes == 1);                 /* between the two: no going back and forth */
    fps(50); run(3); assert(LOCK == 2 && writes == 2 && has("38 FPS or more again")); run(60); assert(writes == 2);
    fps(37); run(30); assert(writes <= 4);                              /* both locks show it at once, now and then a slow second is taken for less */
    int w = writes; for (int i = 0; i < 40; i++) { fps(i & 1 ? 50 : 31); run(.3); } assert(writes <= w + 12);        /* at most one change a second */
    fps(31); run(3); assert(LOCK == 3); w = writes;
    assert(!vrr_set(0) && vrr_get() == 0); run(.5); assert(LOCK == 2 && writes == w + 1); run(20); assert(writes == w + 1);   /* switched off: back at once */
    /* the screen becomes fixed in the middle (another input, the PS5 setting) */
    vrr_set(1); fps(45); run(20); fps(31); run(3); assert(LOCK == 3); variable = 0; grid = shown; fps(30); run(30); assert(has("Screen: fixed") && LOCK == 2); w = writes; run(30); assert(writes == w && said == CHECK_WAITS);

    /* the output goes to 60 Hz in the middle: 3 would be 20 FPS there. 2 again within 3 s, and it stays */
    for (int f = 25; f <= 55; f += 10) {
        start(60, 1, 1); fps(45); run(40); fps(31); run(3); assert(LOCK == 3 && said == CHECK_OK);
        variable = 0; R *= 2; grid = shown; fps(f); run(3); assert(LOCK == 2 && has("measured anew") && said == CHECK_WAITS); w = writes; run(300); assert(LOCK == 2 && writes == w);
        start(60, 1, 1); fps(45); run(40); variable = 0; R *= 2; grid = shown; fps(f); on3 = 0; run(300); assert(LOCK == 2 && writes <= 2 && on3 <= 60);   /* at most 3 s of it */
    }
    start(60, 1, 1); fps(45); run(40); fps(31); run(3); fps(22); run(3); assert(LOCK == 2); fps(45); run(20); fps(31); run(3); assert(LOCK == 3);   /* too slow for 3; later it helps again */
    /* switched on long after the measurement: nothing before a new one */
    start(60, 0, 1); fps(45); run(40); assert(has("variable")); variable = 0; grid = shown; fps(31); run(60); vrr_set(1); run(120); assert(!writes);
    start(60, 0, 1); fps(45); run(40); vrr_set(1); fps(31); spread = 3; run(1); assert(!writes); run(90); assert(LOCK == 3);

    for (int k = 0; k < 24; k++) { start(60, 0, 1); fps(45); run(30 + k * .25); vrr_set(1); run(.3); assert(said == CHECK_WAITS && strstr(check, "not measured yet")); }   /* CHECK blames no other mod */

    /* the frame lock or the code is another mod's */
    start(60, 1, 1); fps(45); run(40); fps(31); LOCK = 3; run(20); assert(!writes); LOCK = 4; run(20); LOCK = 1; run(20); assert(!writes);
    start(60, 1, 1); fps(45); run(40); code = S_MIXED; fps(31); run(20); assert(!writes); code = S_FAIL; run(5); assert(!writes); code = S_DONE; run(2); assert(writes == 1);
    code = S_MIXED; fps(50); run(20); assert(writes == 1 && said == CHECK_WAITS && strstr(check, "another mod"));              /* it came while our 3 stood: not touched any more */
    start(60, 1, 1); fps(45); run(40); fps(31); for (int i = 0; i < 600; i++) { run(.1); if (LOCK == 3) LOCK = 2; } assert(writes == 3 && has("something else sets the frame lock"));
    start(60, 1, 1); fps(45); run(40); fps(31); for (int i = 0; i < 6; i++) { run(3); assert(LOCK == 3); fps(50); LOCK = 2; run(80); fps(31); } assert(!has("something else"));   /* taken back at once, but far between */
    start(60, 1, 1); fps(45); run(40); fps(31); for (int i = 0; i < 8; i++) { run(20); assert(LOCK == 3); LOCK = 0xFF; run(.05); LOCK = 2; } assert(writes == 8);   /* the game's settings now and then: goes on */
    start(60, 1, 1); g_hz_off = HZ_THEIRS; fps(45); run(40); fps(31); run(20); assert(!writes);
    start(60, 1, 1); hz = 0; fps(31); run(60); assert(!writes && !logged[0] && said == CHECK_WAITS);

    start(60, 1, 1); LOCK = 3; fps(50); run(60); assert(LOCK == 3 && !writes);   /* a 3 that was there before us */

    /* Leonida loaded again while its 3 stands: taken over, or put back when the row is off now. With 40 FPS the 3 is not ours */
    start(60, 1, 1); LOCK = 3; g_again = 1; fps(50); run(40); assert(LOCK == 2 && writes == 1);
    start(60, 0, 1); LOCK = 3; g_again = 1; fps(31); run(1); assert(LOCK == 2 && writes == 1);
    start(40, 1, 1); g_again = 1; fps(50); run(60); assert(LOCK == 3 && !writes);

    /* the game is gone, or its memory cannot be read: nothing is written. A clock that stood still (rest), a payload held up while it
       reads it, a second as even as a fixed screen, a hitch every 2 s: nothing wrong is said */
    start(60, 1, 1); fps(45); run(40); fps(31); cr3 = 2; run(10); assert(!writes); cr3 = 1; unread = 1; run(10); assert(!writes);
    for (int v = 0; v < 2; v++) for (int k = 0; k < 40; k++) { start(60, 0, v); fps(45); run(18 + k * .1); lost += 1e5 + k * 5e3; run(30); assert(!has(v ? "fixed" : "variable") && has("Screen: ")); }
    for (int v = 0; v < 2; v++) { start(60, 0, v); held = 9e4; fps(45); run(300); assert(!has(v ? "fixed" : "variable") && has("Screen: ")); }
    start(60, 0, 1); fps(1000 / 25.025); spread = .05; run(24); fps(45); spread = 2; run(20); assert(!has("fixed") && has("variable"));
    start(60, 0, 0); fps(45); for (int k = 0; k < 60; k++) { run(2); frozen = 1; run(.4); frozen = 0; } assert(!logged[0]);
    printf("fixed and variable are told apart, the lock moves only on a variable screen, %d s of play\n", (int)(us / 1e6));
    return 0;
}
