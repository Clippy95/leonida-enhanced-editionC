/* needs: HAS_WORLD */
/* The Weather and Time of Day rows against a simulated game: its weather state, its season tables, and what
   asm/weather_req.asm does with a request. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"

static uint64_t g_base = 0x400000;
static int g_own = 1, g_on[48], hooked, hook_bad, write_bad, logs, live_writes, writes, notes;
static char last_note[256];
static unsigned char weather[0x800], clock_data[32], story[16], box[0x40], vals[0x100], heap[0x8000];
static void *region(uint64_t a, size_t n) {
    const struct { uint64_t addr; void *data; size_t len; } blocks[] = {
        {g_base + WX_TYPES, weather, sizeof weather}, {g_base + WF_CLOCK, clock_data, sizeof clock_data},
        {g_base + WF_FLAGS, story, sizeof story}, {g_base + 0xE818600u, box, sizeof box},
        {g_base + OWNTOG_VAL_0, vals, sizeof vals}, {0x1000, heap, sizeof heap},
    };
    for (unsigned i = 0; i < sizeof blocks / sizeof *blocks; i++)
        if (n <= blocks[i].len && a - blocks[i].addr <= blocks[i].len - n)
            return (unsigned char *)blocks[i].data + (a - blocks[i].addr);
    return NULL;
}
static void put(uint64_t a, const void *p, size_t n) { void *d = region(a, n); assert(d); memcpy(d, p, n); }
static void i32(uint32_t rva, int32_t v) { put(g_base + rva, &v, 4); }
static int32_t get(uint32_t rva) { int32_t v; void *s = region(g_base + rva, 4); assert(s); memcpy(&v, s, 4); return v; }
static void u64(uint64_t a, uint64_t v) { put(a, &v, 8); }
static int cf_prd(void *c, uint64_t a, void *p, size_t n) { (void)c; void *s = region(a, n); if (!s) return -1; memcpy(p, s, n); return 0; }
static int cf_pwr(void *c, uint64_t a, const void *p, size_t n) { (void)c; put(a, p, n); writes++; return 0; }
static int cfg_index(const char *k) { return !strcmp(k, "Rain fix"); }
static int64_t now_ms(void) { return 0; }
static int64_t wf_latest_save(void) { return 0; }
static void lg(const char *f, ...) { (void)f; logs++; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); notes++; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int row_here(uint32_t rva, uint32_t key) { (void)rva; (void)key; return 1; }
static int live_state(const struct pline *l, int n) { assert(l == gWR && n == N_LINES(gWR)); return hook_bad ? -1 : hooked; }
static int live_write(const struct pline *l, int n, int on) { (void)l; (void)n; if (write_bad) return -1; hooked = on; live_writes++; return 0; }
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int lines_state(const struct pline *l, int n) { (void)l; (void)n; return S_MIXED; }   /* no season code here */
static int lines_write(const struct pline *l, int n, int on) { (void)l; (void)n; (void)on; assert(0); return -1; }
static int game_stop(void) { assert(0); return -1; }
static void game_cont(void) {}
#include "world_rows.h"
#pragma GCC diagnostic pop

#define TYPES 46
#define PIN    WF_PINNED
#define ROW_WX OWNTOG_VAL_46
#define ROW_TD OWNTOG_VAL_47
enum { STORY, SUNNY, CLOUDS, SUMMER_HAZE, OVERCAST, DARK_CLOUDS, MIST, FOG, THICK_FOG, DRIZZLE, LIGHT_RAIN, RAIN, HEAVY_RAIN, DRY_LIGHTNING, RAIN_AND_THUNDER, THUNDERSTORM, HURRICANE };
static int sched = 19;                          /* the type the season's schedule has now */
static struct wf_clock now_c;
static void game(void) {                        /* one second of the game: the request hook, the schedule, the timed change */
    struct wr_box b;
    struct wr_block w;
    memcpy(&b, box, sizeof b);
    memcpy(&w, region(g_base + WR_CUR, sizeof w), sizeof w);
    if (hooked && b.change) {
        int ours = wr_ours(&w, &b), taken = w.pin >= 0 && w.pin != (int)b.owned - 1;
        if (!ours) { b.owned = (uint32_t)wr_pinned(&w, &b) + 1; b.change = 0; }
        else if (taken || w.hold || get(WR_OVER) >= 0 || (ours < 0 && w.t.share == 0)) { w.target = -1; memset(&w.t, 0, sizeof w.t); b.change = 0; }
    }
    if (hooked && b.req) {
        assert(b.req == 1 && b.ask.length != 0 && b.ask.share >= 0 && b.ask.share < 1 && b.ask.left / b.ask.length > 0);
        if (w.pin == b.expect && (w.target == -1 || b.change) && (uint32_t)b.type < TYPES) {
            w.target = b.type; w.t = b.ask; b.length = b.ask.length; b.change = (uint32_t)b.type + 1; b.sets++;
            if (b.length < 0) { w.pin = -1; b.owned = 0; }
        } else b.refused++;
        b.req = 0;
    }
    if (hooked && b.time) { now_c.hour = (int32_t)b.time - 1; now_c.minute = now_c.second = 0; b.time = 0; }
    memcpy(box, &b, sizeof b);
    now_c.second += 29; if (now_c.second > 59) { now_c.second -= 60; now_c.minute++; } if (now_c.minute > 59) { now_c.minute = 0; now_c.hour = (now_c.hour + 1) % 24; }
    put(g_base + WF_CLOCK, &now_c, sizeof now_c);
    if (get(WR_OVER) >= 0) w.cur = w.next = get(WR_OVER);
    else if (w.pin < 0) w.cur = w.next = sched;
    if (w.target >= 0 && w.t.length != 0) {
        w.t.left -= 1000;
        float r = w.t.left / w.t.length;
        w.t.share = r < 0 ? 1 : 1 - (r > 1 ? 1 : r);
        if (w.t.share == 1) { w.cur = w.next = w.pin = w.target; w.target = -1; memset(&w.t, 0, sizeof w.t); }
    }
    put(g_base + WR_CUR, &w, sizeof w);
}
static void run(int seconds) { while (seconds--) { world_tick(); game(); } }
static int sky(void) { return get(WR_CUR); }
static void fresh(void) {
    static const uint8_t pick[WR_N] = { 0, 21, 27, 32, 31, 29, 22, 24, 25, 40, 20, 36, 35, 42, 41, 43, 45 };
    memset(weather, 0, sizeof weather); memset(box, 0, sizeof box); memset(vals, 0, sizeof vals); memset(heap, 0, sizeof heap);
    hooked = hook_bad = write_bad = live_writes = writes = notes = logs = 0; sched = 19;
    now_c = (struct wf_clock){0,17,7,2019,16,0,0,0};
    put(g_base + WF_CLOCK, &now_c, sizeof now_c);
    i32(WX_TYPES, TYPES); i32(WX_TYPES + 4, 25); u64(g_base + WX_TYPES + 0x38, 0x1000);
    for (int v = 1; v < WR_N; v++) { uint32_t h = joaat_l(WR_KEY[v]); put(0x1000 + pick[v] * 0x38ull, &h, 4); }
    i32(PIN, -1); i32(WF_TARGET, -1); i32(WR_CUR + 0x58, -1); i32(WR_CUR + 0x5C, -1); i32(WR_OVER, -1);
    i32(WR_CUR, sched); i32(WR_CUR + 4, sched);
    i32(WF_SETS - 8, 181); i32(WF_SETS + 8, 4); u64(g_base + WF_SETS, 0x3000);
    static const uint32_t set[4] = { 0x3eac282a, 0x6a4fdbc9, 0x91f6d955, 0x6c51f409 };
    static const uint32_t cyc[4][2] = { {0xb0dcb669, 0xd74c17e3}, {0x011cfbc6, 0x6f9d6d8a}, {0xe402eeea, 0x968b63d3}, {0xb0f34e0c, 0x2f8a57a0} };
    for (unsigned i = 0; i < 4; i++) {
        struct wf_set s = { .name = set[i], .n = 2, .cycles = 0x3100 + 0x80 * i };
        put(0x3000 + i * sizeof s, &s, sizeof s);
        for (unsigned k = 0; k < 2; k++) { struct wf_cycle c = { .name = cyc[i][k], .n = 52, .days = 0x4000 }; put(s.cycles + k * sizeof c, &c, sizeof c); }
    }
    uint32_t n = 32; put(g_base + WF_FLAGS, &n, 4); u64(g_base + WF_FLAGS + 8, 0x5000);
    put(0x5000 + (wf_story[1].flag & 31) * 12, &wf_story[1].flag, 4);   /* story: Summer cycle 0 */
    i32(WF_ACTIVE, 2);
    world_reset();
}

#define BOX ((struct wr_box *)box)
#define LONG 22                                 /* seconds: a change and the poll that asks for it */
static void weather_rows(void) {
    fresh(); run(20);
    assert(!hooked && !live_writes && !writes);           /* rows at 0: nothing is written, no hook */
    i32(ROW_WX, OVERCAST); run(1); i32(ROW_WX, DRIZZLE); run(1); i32(ROW_WX, THUNDERSTORM); run(4);
    assert(sky() == 19 && get(WF_TARGET) == 43 && BOX->sets == 1 && notes == 1);   /* only the one it stopped at */
    assert(!strcmp(last_note, "Weather: changing to Thunderstorm"));
    run(LONG); assert(sky() == 43 && get(PIN) == 43 && BOX->owned == 44);
    run(5000); assert(BOX->sets == 1 && live_writes == 1 && notes == 1);          /* it stays, without asking again */

    i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24);   /* a mission pins fog */
    run(600); assert(sky() == 24 && get(PIN) == 24 && notes == 2);
    i32(ROW_WX, RAIN); run(60); assert(sky() == 24 && notes == 3);   /* another pick waits too, said once more */
    i32(PIN, -1); run(2); assert(sky() == 19 && get(WF_TARGET) == -1);   /* the mission lets go: a moment for its next command */
    run(3 + LONG); assert(sky() == 36);

    i32(WF_TARGET, 27); run(20); i32(PIN, 27); i32(WR_CUR, 27); i32(WR_CUR + 4, 27); i32(WF_TARGET, -1);   /* faded in */
    run(60); assert(sky() == 27);
    i32(PIN, -1); run(6 + LONG); assert(sky() == 36);
    i32(WR_OVER, 22); run(60); assert(sky() == 22 && BOX->sets == 3);   /* scripted override */
    i32(WR_OVER, -1); run(6 + LONG); assert(sky() == 36 && BOX->sets == 4);    /* pin ours, sky not: again */

    i32(PIN, -1); i32(WF_DAYOFS, 5); sched = 31;          /* a script moves the day to one with overcast */
    run(30); assert(sky() == 31);
    sched = 26; run(6 + LONG); assert(sky() == 36);       /* until the schedule moves on */
    i32(PIN, -1); i32(WF_DAYOFS, 0); now_c.hour = 2; sched = 21;   /* a load: other clock, other offset, no lock */
    run(6 + LONG); assert(sky() == 36);

    i32(ROW_WX, 0); run(4); assert(hooked && get(WF_TARGET) == 36 && get(PIN) == -1);   /* on its way back */
    run(LONG); assert(get(PIN) == -1 && get(WF_TARGET) == -1 && sky() == 21 && !hooked && !BOX->owned && !BOX->change);   /* off: all gone */

    fresh(); i32(ROW_WX, THUNDERSTORM); run(8);                     /* the day moves in the middle of a change: ours goes soon */
    i32(WF_DAYOFS, 5); sched = 31; run(6); assert(sky() == 31 && get(WF_TARGET) == -1 && get(PIN) == -1);
    run(60); assert(sky() == 31 && notes == 2); sched = 26; run(6 + LONG); assert(sky() == 43);

    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG); world_reset(); run(10);   /* payload restart: the pin is known as ours */
    assert(BOX->sets == 1 && sky() == 43);
    i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24); i32(ROW_WX, 0); run(5);   /* off during a mission: its lock stays */
    assert(get(PIN) == 24 && !BOX->owned && !hooked);
    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG); i32(WF_TARGET, 24); i32(ROW_WX, 0); run(30);   /* off while a script fades: its end first */
    assert(get(PIN) == 43 && get(WF_TARGET) == 24); i32(WF_TARGET, -1); run(4 + LONG); assert(get(PIN) == -1 && !hooked);

    fresh(); i32(WF_TARGET, 3); i32(ROW_WX, SUNNY); run(5); assert(!hooked && sky() == 19);   /* picked during a transition */
    i32(WF_TARGET, -1); run(6 + LONG); assert(sky() == 21);

    fresh(); hook_bad = 1; i32(ROW_WX, CLOUDS); run(5);        /* another mod's bytes at the site: refused, row back to 0 */
    assert(!get(ROW_WX) && sky() == 19 && !live_writes && notes == 1);
    fresh(); hook_bad = 1; logs = 0; run(100);            /* another mod's hook there and every row at 0: not our business */
    assert(!logs && !writes);
    fresh(); i32(ROW_WX, CLOUDS); run(5 + LONG); hook_bad = 1; hooked = 0; i32(ROW_WX, 0); run(3);   /* the hook lost: at once, nothing stays */
    assert(get(PIN) == -1 && !BOX->owned && !BOX->change);
    fresh(); i32(ROW_WX, CLOUDS); run(8); hook_bad = 1; hooked = 0; i32(ROW_WX, 0); run(3);          /* and in the middle of a change */
    assert(get(PIN) == -1 && get(WF_TARGET) == -1 && !BOX->change);
    fresh(); i32(ROW_WX, CLOUDS); run(5 + LONG); write_bad = 1; logs = 0; i32(ROW_WX, 0); run(100);   /* ours cannot go out: said once */
    assert(hooked && logs == 3);
    write_bad = 0; run(2); assert(!hooked);

    fresh(); put(0x1000 + 45 * 0x38, "none", 4);          /* a game without Hurricane: said once, the row goes back */
    i32(ROW_WX, THUNDERSTORM); run(5 + LONG); i32(ROW_WX, HURRICANE); run(5 + LONG);
    assert(!get(ROW_WX) && notes == 2 && strstr(last_note, "Hurricane: not available") && sky() == 19 && !hooked);

    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG); assert(notes == 1); /* set again and again: announced once */
    for (int i = 0; i < 20; i++) { i32(WR_CUR, 19); run(4 + LONG); }
    assert(notes == 1 && BOX->sets > 10);

    fresh(); i32(ROW_WX, THUNDERSTORM); run(5 + LONG);              /* a request refused with the same type still owned: not done */
    i32(WR_CUR, 19); world_tick(); world_tick(); world_tick(); world_tick();
    assert(BOX->req == 1);
    i32(PIN, 24); game(); logs = 0; world_tick(); assert(BOX->refused == 1 && logs && notes == 2 && !strstr(last_note, "Weather: changing"));
}
static void names(void) {                       /* the same order as the names on the row, see test_weather_names.c */
    char all[300] = "";
    for (int i = 1; i < WR_N; i++) strcat(strcat(all, WR_NAME[i]), "|");
    assert(!strcmp(all, "Sunny|Clouds|Summer haze|Overcast|Dark clouds|Mist|Fog|Thick fog|Drizzle|Light rain|Rain|Heavy rain|Dry lightning|Rain and thunder|Thunderstorm|Hurricane|") && !strcmp(WR_NAME[HURRICANE], "Hurricane"));
    for (int i = 1; i < WR_N; i++) for (int k = 1; k < i; k++) assert(strcmp(WR_KEY[i], WR_KEY[k]));   /* none twice */
}
static void clock_rows(void) {
    fresh(); i32(ROW_TD, 7); run(1); i32(ROW_TD, 3); run(3);
    assert(now_c.hour == 3 && now_c.minute < 5 && !hooked);
    run(300); assert(now_c.hour > 4);                     /* set once, then it runs on */
    now_c.hour = 12; world_reset(); run(5); assert(now_c.hour == 12);   /* payload restart: not again */
    i32(ROW_TD, 0); run(5); assert(now_c.hour == 12);
    i32(ROW_TD, 24); run(3); assert(get(ROW_TD) == 23 && now_c.hour == 23);   /* past the end of the slider */
}
int main(void) {
    names();
    weather_rows();
    clock_rows();
    puts("World row checks passed");
    return 0;
}
