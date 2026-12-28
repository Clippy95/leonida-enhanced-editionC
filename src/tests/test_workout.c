/* needs: HAS_WORLD */
/* No Workout: the game's records and its script's tick on the PC, written after the script (gamemodes, the same in both versions), with days of
   play, sleep, long skips, trainings and saves; and what workout.h does with a record that is not as we know it. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#include "weather.h"
#pragma GCC diagnostic pop

/* ---- the game's memory: pieces at made-up addresses */
static struct { uint64_t at; uint8_t b[0x2800]; } g_mem[16];
static int g_pieces, g_reads, g_writes, g_stopped, g_dead;
static const uint64_t g_base = 0x7000000;
static uint8_t *mem(uint64_t a, size_t n) {
    for (int i = 0; i < g_pieces; i++) if (a >= g_mem[i].at && a + n <= g_mem[i].at + sizeof g_mem[i].b) return g_mem[i].b + (a - g_mem[i].at);
    return NULL;
}
static uint64_t piece(uint64_t at) { assert(g_pieces < 16); g_mem[g_pieces++].at = at; return at; }
static void put32(uint64_t a, uint32_t v) { memcpy(mem(a, 4), &v, 4); }
static uint64_t get64(uint64_t a) { uint64_t v; memcpy(&v, mem(a, 8), 8); return v; }
static void put64(uint64_t a, uint64_t v) { memcpy(mem(a, 8), &v, 8); }
static int32_t get32(uint64_t a) { int32_t v; memcpy(&v, mem(a, 4), 4); return v; }

/* ---- vipatch.c, live_code.h and log_check.h on this memory */
static int g_on[1];
static long g_play_s;
static int g_only_tab;
static char logged[512], text[192]; static int verdict, said;
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    uint8_t *p = mem(a, n);
    g_reads++;
    if (!p || g_dead) return -1;
    if (w) { assert(g_stopped && n == 4); g_writes++; memcpy(p, b, n); } else memcpy(b, p, n);
    return 0;
}
static int cfg_index(const char *k) { assert(!strcmp(k, "No workout")); return 0; }
static void (*g_between)(void);           /* what the script does between our look and the stop */
static int game_stop(void) { if (g_between) { g_between(); g_between = NULL; } g_stopped = 1; return 0; }
static void game_cont(void) { assert(g_stopped); g_stopped = 0; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); said++; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { cfg_index(n); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
#include "workout.h"

/* ---- the game */
#define HOUR 3600
static int64_t g_now, g_seen;             /* the game's clock; the time of the script's last tick */
static uint64_t g_rec[2], g_arr[2], g_list[2];
static void clock_put(void) {
    int64_t d = g_now / 86400, s = g_now % 86400, y = 1970;
    static const int M[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    struct wf_clock c = { .hour = (int32_t)(s / 3600), .minute = (int32_t)(s / 60 % 60), .second = (int32_t)(s % 60) };
    for (int leap; d >= 365 + (leap = (y % 4 == 0 && y % 100) || y % 400 == 0); y++) d -= 365 + leap;
    int leap = (y % 4 == 0 && y % 100) || y % 400 == 0, m = 0;
    for (; d >= M[m] + (m == 1 && leap); m++) d -= M[m] + (m == 1 && leap);
    c.year = (int32_t)y; c.month = m; c.day = (int32_t)d + 1;
    assert(wf_seconds(&c) == g_now);
    memcpy(mem(g_base + WF_CLOCK, sizeof c), &c, sizeof c);
}
static int timer(int w, uint32_t id) { for (int i = 0; i < get32(g_list[w] + 0x10); i++) if ((uint32_t)get32(g_arr[w] + 0x2C + 8 * i) == id) return i; return -1; }
static int32_t end_of(int w, uint32_t id) { int i = timer(w, id); return i < 0 ? 0 : get32(g_arr[w] + 0x28 + 8 * i); }
static void timer_set(int w, uint32_t id, int64_t end) {
    int i = timer(w, id), n = get32(g_list[w] + 0x10);
    if (i < 0) { i = n; put32(g_list[w] + 0x10, (uint32_t)n + 1); }
    put32(g_arr[w] + 0x28 + 8 * i, (uint32_t)end); put32(g_arr[w] + 0x2C + 8 * i, id);
}
static void timer_out(int w, uint32_t id) {
    int i = timer(w, id), n = get32(g_list[w] + 0x10);
    if (i < 0) return;
    memmove(mem(g_arr[w] + 0x28 + 8 * i, 8), mem(g_arr[w] + 0x30 + 8 * i, 8), (size_t)(n - i - 1) * 8);
    put64(g_arr[w] + 0x28 + 8 * (n - 1), 0); put32(g_list[w] + 0x10, (uint32_t)n - 1);
}
enum { LEVEL = 0, POINTS = 4, SESSIONS = 8 };
static uint64_t skill(int w, int k) { return g_rec[w] + (k == GYM_STRENGTH ? 0x1C : 0x28); }
static int hours(int k, int level) { return k == GYM_STRENGTH ? (level <= 2 ? 72 : 48) : level == 0 ? 120 : level == 1 ? 96 : 72; }
/* The script's tick: a timer that is over costs a session, below zero a level (never the lowest one); the end of a cooldown starts the timer anew. */
static void script_tick(void) {
    for (int w = 0; w < 2; w++) {
        for (int k = 0; k < GYM_BOTH; k++) {
            uint64_t s = skill(w, k);
            if (timer(w, (uint32_t)k) < 0 || g_now <= end_of(w, (uint32_t)k)) continue;
            int left = get32(s + SESSIONS) - 1;
            put32(s + POINTS, 0);
            if (left < 0 && get32(s + LEVEL) == 0) { put32(s + SESSIONS, 0); timer_out(w, (uint32_t)k); continue; }
            if (left < 0) { left = 2; put32(s + LEVEL, (uint32_t)get32(s + LEVEL) - 1); }
            put32(s + SESSIONS, (uint32_t)left);
            timer_set(w, (uint32_t)k, g_now + hours(k, get32(s + LEVEL)) * HOUR);
        }
        for (int k = 0; k < GYM_BOTH; k++) {
            uint32_t cool = k == GYM_STRENGTH ? 3 : 4;
            if (timer(w, cool) < 0 || g_now <= end_of(w, cool)) continue;
            timer_out(w, cool);
            timer_set(w, (uint32_t)k, g_now + hours(k, get32(skill(w, k) + LEVEL)) * HOUR);
        }
    }
    g_seen = g_now;
}
static void train(int w, int k) {        /* three sessions make a level */
    uint64_t s = skill(w, k);
    int n = get32(s + SESSIONS) + 1;
    if (n == 3 && get32(s + LEVEL) < 4) { put32(s + LEVEL, (uint32_t)get32(s + LEVEL) + 1); n = 0; }
    put32(s + SESSIONS, (uint32_t)n);
    timer_out(w, (uint32_t)k); timer_set(w, k == GYM_STRENGTH ? 3 : 4, g_now + 16 * HOUR);
}
static void pass(int64_t seconds) { g_now += seconds; clock_put(); script_tick(); g_play_s += GYM_EVERY; gym_tick(); }
static void play(int days) { for (int i = 0; i < days * 24 * 6; i++) pass(600); }

static void new_game(void) {
    memset(g_mem, 0, sizeof g_mem); g_pieces = 0;
    piece(g_base + (WF_CLOCK & ~0xFFull)); piece(g_base + GYM_SAVES); piece(g_base + GYM_POOLS); piece(g_base + PLAYER_PED); put64(g_base + PLAYER_PED, 0x25000000);
    uint64_t list = piece(0x20000000), host = piece(0x21000000), slots = piece(0x22000000), heap = piece(0x23000000), more = piece(0x24000000);
    put32(g_base + GYM_SAVES, 32); put64(g_base + GYM_SAVES + 8, list); put64(g_base + GYM_POOLS, host);
    for (int i = 0; i < 32; i++) { put64(list + 0x28 * i, 0x1111u * (unsigned)(i + 1)); put32(list + 0x28 * i + 0x20, 0x55555555); }
    put64(host + 0x15A0 + 3 * 0x40 + 8, slots); put32(host + 0x15A0 + 3 * 0x40 + 0x14, 16);
    for (int w = 0; w < 2; w++) {
        uint64_t o = heap + 0x400 * (unsigned)w, r = g_rec[w] = heap + 0x1000 + 0x400 * (unsigned)w;
        g_list[w] = more + 0x100 * (unsigned)w; g_arr[w] = more + 0x400 + 0x200 * (unsigned)w;
        put64(list + 0x28 * (w ? 7 : 21), w ? 0xA941457304A59CCFull : 0x9FC29911CF4F0083ull);
        put32(list + 0x28 * (w ? 7 : 21) + 0x20, 0xAB000003u | (unsigned)(40 + w) << 4);
        put64(slots + 16 * (unsigned)(40 + w), 0x0200000000000000ull | o);
        put64(o + 0x28, o + 0x80); put64(o + 0x88, o + 0x100); put64(o + 0x128, r);
        put32(r + 8, w ? 0xD058819F : 0x072B3FF4);
        put64(r + 0x70, g_list[w]); put64(g_list[w] + 8, g_arr[w]); put32(g_arr[w] + 8, 16);
        for (int k = 0; k < GYM_BOTH; k++) { put32(skill(w, k) + LEVEL, 2); put32(skill(w, k) + SESSIONS, 1); }
        g_now = g_seen = 1561939200;          /* 1 July 2019 */
        timer_set(w, 9, g_now); timer_set(w, 1, g_now + 30 * HOUR); timer_set(w, 8, g_now); timer_set(w, 0, g_now + 20 * HOUR); timer_set(w, 2, g_now + 7 * HOUR);
    }
    clock_put(); gym_new_game(); g_on[0] = 0; g_play_s = GYM_EVERY; g_writes = said = 0; text[0] = logged[0] = 0; g_dead = 0;
}
static int same(int level, int sessions) {
    for (int w = 0; w < 2; w++) for (int k = 0; k < GYM_BOTH; k++) if (get32(skill(w, k) + LEVEL) != level || get32(skill(w, k) + SESSIONS) != sessions) return 0;
    return 1;
}
static uint8_t g_was[sizeof g_mem];
static void keep(void) { memcpy(g_was, g_mem, sizeof g_mem); }
static int changed(void) { return memcmp(g_was, g_mem, sizeof g_mem) != 0; }
static void out_1(void) { timer_out(0, 9); train(0, GYM_STRENGTH); }

int main(void) {
    /* off: the game's own loss, and nothing of ours is written */
    new_game(); play(30); assert(!g_writes && !same(2, 1) && get32(skill(0, GYM_STRENGTH) + LEVEL) == 0 && !text[0]);
    assert(!strncmp(logged, "Training: ", 10));

    /* on, for 200 days of play: nothing is lost by either of them; the other timers are the game's; few writes */
    new_game(); assert(gmr_get() == 0 && !gmr_set(1) && gmr_get() == 1 && g_writes == 4);
    for (int w = 0; w < 2; w++) assert(end_of(w, 0) == g_now + GYM_FAR && end_of(w, 1) == g_now + GYM_FAR && end_of(w, 9) == 1561939200 && end_of(w, 8) == 1561939200 && end_of(w, 2) == 1561939200 + 7 * HOUR);
    play(200); assert(same(2, 1) && g_writes == 4 * 6 && verdict == CHECK_OK && !strcmp(text, "4 of 4 timers held far ahead, the others are not running"));
    /* skips the script sees as one jump: a night, a week, a season */
    static const int SKIP[] = { 8, 24, 48, 72, 121, 7 * 24, 30 * 24, 120 * 24, 300 * 24 };
    for (unsigned i = 0; i < sizeof SKIP / sizeof *SKIP; i++) { pass((int64_t)SKIP[i] * HOUR); assert(same(2, 1)); }
    /* a full window (48 to 120 h) would not do for these */
    new_game(); for (int k = 0; k < GYM_BOTH; k++) timer_set(0, (uint32_t)k, g_now + 72 * HOUR);
    pass(7 * 24 * HOUR); assert(get32(skill(0, GYM_STRENGTH) + SESSIONS) == 0);

    /* training counts; its cooldown keeps its own end, and the timer that comes after it is moved */
    new_game(); gmr_set(1); play(1);
    for (int i = 0; i < 2; i++) { train(1, GYM_STRENGTH); int32_t cool = end_of(1, 3); pass(600); assert(end_of(1, 3) == cool && timer(1, 1) < 0); play(2); }
    assert(get32(skill(1, GYM_STRENGTH) + LEVEL) == 3 && get32(skill(1, GYM_STRENGTH) + SESSIONS) == 0 && get32(skill(0, GYM_STRENGTH) + LEVEL) == 2);
    assert(end_of(1, 1) - g_now > GYM_AGAIN && timer(1, 3) < 0);
    pass(100 * 24 * HOUR); assert(get32(skill(1, GYM_STRENGTH) + LEVEL) == 3);

    /* off again: 72 hours, then the game's own loss; a second time off changes nothing; on after that */
    assert(!gmr_set(0)); for (int w = 0; w < 2; w++) for (uint32_t k = 0; k < GYM_BOTH; k++) assert(end_of(w, k) == g_now + 72 * HOUR);
    keep(); assert(!gmr_set(0)); assert(!changed()); play(4); assert(get32(skill(0, GYM_CARDIO) + SESSIONS) == 0); assert(!gmr_set(1)); play(30); assert(get32(skill(0, GYM_CARDIO) + SESSIONS) == 0);
    /* off leaves the game's own ends alone */
    new_game(); keep(); assert(!gmr_set(0) && !changed());

    /* the script changes the list between our look and the stop: only the right timers are moved */
    new_game(); g_between = out_1; assert(!gmr_set(1));
    assert(timer(0, 1) < 0 && end_of(0, 3) == g_now + 16 * HOUR && end_of(0, 0) == g_now + GYM_FAR && end_of(0, 2) == 1561939200 + 7 * HOUR);

    /* the row is switched before their records are there, or while one is missing: it stays as switched, and each follows once it is there */
    for (int gone = 0; gone < 3; gone++) {
        uint64_t list[2];
        new_game(); g_play_s = gone == 2 ? 0 : 5;
        for (int w = 0; w < 2; w++) { list[w] = get64(g_rec[w] + 0x70); if (gone == 2 || w == gone) put64(g_rec[w] + 0x70, 0); }
        assert(!gmr_set(1) && gmr_get() == 1 && strstr(logged, gone == 2 ? "of both cannot" : "of one of them cannot"));
        for (int w = 0; w < 2; w++) put64(g_rec[w] + 0x70, list[w]);
        g_play_s = 5; gym_tick(); assert(verdict == CHECK_OK); for (int w = 0; w < 2; w++) assert(end_of(w, 0) == g_now + GYM_FAR);
        g_play_s = gone == 2 ? 0 : 5;
        for (int w = 0; w < 2; w++) if (gone == 2 || w == gone) put64(g_rec[w] + 0x70, 0);
        assert(!gmr_set(0) && !gmr_get()); g_play_s = 5; gym_tick();
        for (int w = 0; w < 2; w++) put64(g_rec[w] + 0x70, list[w]);
        g_play_s = 10; gym_tick(); for (int w = 0; w < 2; w++) for (uint32_t k = 0; k < GYM_BOTH; k++) assert(end_of(w, k) == g_now + 72 * HOUR);
        g_play_s = 15; keep(); gym_tick(); assert(!changed());               /* and then off only reads */
    }
    /* off in one game, before a save was loaded; the next game loads that save, made with the row on: its timers go back, and the game's own loss is there again.
       The same for another such save in the same game. What is left of the year does not matter, and the game's longest own window stays. */
    for (int left = 330; left > 30; left -= 100) {
        new_game(); for (int w = 0; w < 2; w++) for (uint32_t k = 0; k < GYM_BOTH; k++) timer_set(w, k, g_now + left * GYM_DAY);
        for (int save = 0; save < 2; save++) {
            timer_set(save, 1, g_now + 200 * GYM_DAY); timer_set(save, 3, g_now + 16 * HOUR); g_play_s += GYM_EVERY; gym_tick();
            for (int w = 0; w < 2; w++) for (uint32_t k = 0; k < GYM_BOTH; k++) assert(end_of(w, k) == g_now + 72 * HOUR);
            assert(end_of(save, 3) == g_now + 16 * HOUR);
        }
        play(4); assert(get32(skill(0, GYM_CARDIO) + SESSIONS) == 0);
    }
    new_game(); timer_set(0, 0, g_now + 120 * HOUR); keep(); gym_tick(); assert(!changed());
    /* a save loads, and the seconds in the game stand still: the other save's records are there before its clock is. Nothing is written until he plays again,
       and then a normal timer is left alone, one of ours goes back, and with the row on both go ahead */
    for (int on = 0; on < 2; on++) {
        new_game(); g_on[0] = on; gym_tick(); int64_t now = g_now;
        for (int w = 0; w < 2; w++) { timer_set(w, 1, now + 335 * GYM_DAY); timer_set(w, 0, now + 100 * HOUR); }
        g_now -= 90 * GYM_DAY; clock_put(); keep();
        for (int i = 0; i < 20; i++) { gym_tick(); assert(!changed()); }
        put64(g_base + PLAYER_PED, 0); keep(); g_play_s += GYM_EVERY; gym_tick(); assert(!changed());       /* and when it began just after a second that counts */
        put64(g_base + PLAYER_PED, 0x25000000);
        g_now = now; clock_put(); g_play_s += GYM_EVERY; gym_tick();
        for (int w = 0; w < 2; w++) assert(end_of(w, 1) == now + (on ? 335 * GYM_DAY : 72 * HOUR) && end_of(w, 0) == now + (on ? GYM_FAR : 100 * HOUR));
    }
    /* a safe start puts the row to off by itself: the timers stay a year ahead, also when the row is switched in it, and the log says so */
    new_game(); gmr_set(1); play(1); g_on[0] = 0; g_only_tab = 1; keep(); g_writes = 0;
    for (int i = 0; i < 3; i++) { g_play_s += GYM_EVERY; gym_tick(); assert(!changed() && !g_writes); }
    for (int v = 1; v >= 0; v--) {
        assert(!gmr_set(v) && gmr_get() == v && !changed() && strstr(logged, "a safe start leaves")); g_play_s += GYM_EVERY; gym_tick(); assert(!changed());
        if (v) assert(verdict == CHECK_WAITS && strstr(text, "a safe start leaves"));
    }
    pass(100 * 24 * HOUR); assert(same(2, 1) && !g_writes); g_only_tab = 0; gmr_set(1); assert(g_writes == 4);   /* and the next start puts the year back */
    /* what is not as we know it is not touched, on or off, and the log says so */
    for (int bad = 0; bad < 13; bad++) {
        new_game();
        switch (bad) {
        case 0: put32(g_rec[0] + 8, 1); break;                       /* another owner */
        case 1: put32(skill(0, GYM_CARDIO), 5); break;
        case 2: put32(skill(0, GYM_STRENGTH) + SESSIONS, 4); break;
        case 3: put32(g_list[0] + 0x10, 12); break;                  /* more timers than there are */
        case 4: put32(g_arr[0] + 8, 4); break;                       /* more than there is room for */
        case 5: put32(g_arr[0] + 0x2C, 11); break;                   /* an unknown timer */
        case 6: put32(g_arr[0] + 0x2C, 1); break;                    /* one twice */
        case 7: put64(g_rec[0] + 0x70, 0); break;
        case 8: put64(0x20000000 + 0x28 * 21, 5); break;             /* not in the save list */
        case 9: put32(g_base + GYM_SAVES, 300); break;
        case 10: put32(0x21000000 + 0x15A0 + 3 * 0x40 + 0x14, 0); break;
        case 11: put32(g_base + WF_CLOCK + offsetof(struct wf_clock, year), 0); break;
        case 12: put32(g_arr[0] + 0x30, 0x80000000u); break;        /* an end no clock can reach */
        }
        keep(); gym_move(0, 1); gym_move(0, 0); assert(!changed() && !g_writes && !g_stopped);
        assert(!gmr_set(1) && gmr_get() == 1 && strstr(logged, "cannot be read now"));
        g_play_s = 5; gym_tick(); assert(verdict == CHECK_WAITS && strstr(text, bad == 9 || bad == 10 || bad == 11 ? "both" : "one of them"));
    }
    new_game(); g_dead = 1; assert(!gmr_set(1)); g_play_s = 5; gym_tick(); assert(!said || strstr(logged, "row"));
    /* not in the game yet, and between two looks: no read at all */
    new_game(); g_on[0] = 1; g_reads = 0; g_play_s = 0; gym_tick(); g_play_s = 6; gym_tick(); assert(!g_reads);
    puts("No Workout tests passed");
    return 0;
}
