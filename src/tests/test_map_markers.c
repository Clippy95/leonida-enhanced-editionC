/* needs: gMK */
/* More Map Markers: the game's two questions before it adds a marker, run for real with the row's number, and when the payload lets the row
   be on. x86-64 only. */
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
#define line_new(base, l, b, n) hexb((l)->new_, b, n)            /* tab_base.h: the same for a line without pointers */
static uint8_t *at(uint64_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static void hexb(const char *h, uint8_t *b, size_t n) { for (size_t i = 0; i < n && h[2 * i]; i++) { unsigned v; assert(sscanf(h + 2 * i, "%2x", &v) == 1); b[i] = (uint8_t)v; } }

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_on[1], reads, dead, sets, told, said, state;
static long g_play_s;
static char logged[256], note[256], text[192];
static const char *left;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { assert(!w); reads++; if (dead) return -1; memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { assert(!strcmp(k, "More map markers")); return 0; }
static int live_get(const char *n) { cfg_index(n); return state; }
static int live_set(const char *n, int on) { cfg_index(n); sets++; state = on; hexb(on ? gMK[0].new_ : gMK[0].orig, at(gMK[0].rva), gMK[0].n); return 0; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); said++; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(note, sizeof note, f, a); va_end(a); told++; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { cfg_index(n); assert(ok == CHECK_OK); va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
static void check_none(const char *n) { cfg_index(n); text[0] = 0; }
static void check_left(const char *n, const char *why) { cfg_index(n); left = why; }
static int check_late(int *looks, int bad, int most) { *looks = !bad ? 0 : *looks <= most ? *looks + 1 : *looks; return *looks > most; }
#include "map_markers.h"

/* the questions as they stand in the game, the site at its place: 1 = a marker may be added */
static int may_add(uint32_t mine, uint32_t all) {
    int (*f)(uint32_t, uint32_t) = (int (*)(uint32_t, uint32_t))(uintptr_t)(g_base + gMK[0].rva - 2);
    return f(mine, all) & 1;
}
static struct mk_pool pool;
static void icons(uint32_t size, uint32_t used) { pool = (struct mk_pool){ 0x10000, 0x150, size, used, 0 }; }
static void ticks(int n) { while (n--) { g_play_s++; mk_tick(); } }
static void fresh(int on) { mk_new_game(); g_on[0] = on; live_set("More map markers", on); g_play_s = dead = sets = told = said = 0; text[0] = logged[0] = note[0] = 0; left = NULL; }

int main(void) {
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m;
    uint8_t *s = at(gMK[0].rva);
    s[-2] = 0x89; s[-1] = 0xF1;                                 /* mov ecx, esi; then the site: cmp edi, n */
    memcpy(s + 3, "\x0F\x92\xC0\x83\xF9\x3B\x0F\x9E\xC1\x20\xC8\xC3", 12);   /* setb al (the game's); cmp ecx, 59; setle cl; and al, cl; ret */
    uint64_t p = (uint64_t)(uintptr_t)&pool; memcpy(at(MK_POOL), &p, 8);
    unsigned most = mk_limit();
    assert(most == 60 && gMK[0].n == 3);

    /* the game: 10 of his own; with the row: 60, all its list has room for */
    for (int on = 0; on < 2; on++) {
        live_set("More map markers", on);
        for (uint32_t mine = 0; mine <= 70; mine++) for (uint32_t all = mine; all <= 70; all++) assert(may_add(mine, all) == (mine < (on ? most : 10) && all < 60));
    }

    /* the row: on only with room for the new ones and MK_KEEP for the game; off always */
    fresh(0); icons(1000, 900); assert(!mkr_set(1) && state == 1 && !told); assert(!mkr_set(0) && !state);
    icons(1000, 1000 - 90); assert(!mkr_set(1)); mkr_set(0);
    icons(1000, 1000 - 89); sets = 0; assert(mkr_set(1) == -2 && told == 1 && !sets && !strcmp(note, "More Map Markers stays off: the game has only 89 map icons left"));
    /* a pool that is not as we know it: never on */
    static const struct mk_pool odd[] = { { 0, 0x150, 100, 1, 0 }, { 1, 0x140, 100, 1, 0 }, { 1, 0x150, 0, 0, 0 }, { 1, 0x150, 0x10000, 1, 0 }, { 1, 0x150, 100, 101, 0 } };
    for (int i = 0; i < 5; i++) { pool = odd[i]; assert(mk_read(&(struct mk_pool){ 0, 0, 0, 0, 0 }) == -1 && mkr_set(1) == -1 && !sets); }
    icons(1000, 10); dead = 1; assert(mkr_set(1) == -1 && !sets); dead = 0;
    p = 0; memcpy(at(MK_POOL), &p, 8); assert(mkr_set(1) == -1 && !sets); p = (uint64_t)(uintptr_t)&pool; memcpy(at(MK_POOL), &p, 8);

    /* the log line comes once, after a minute, with the row off too */
    fresh(0); icons(1500, 612); reads = 0; mk_tick(); assert(!said && !reads); ticks(59); assert(!said); ticks(1); assert(said == 1 && !strcmp(logged, "Map icons: 612 of 1500 in use")); ticks(100); assert(said == 1 && !sets && !text[0]);
    fresh(0); pool = odd[1]; ticks(70); assert(said == 1 && !strcmp(logged, "Map icons: NOT as we know them") && !sets && !told);
    /* on: the numbers for CHECK, with the most there was */
    fresh(1); icons(1500, 700); sets = 0; ticks(1); icons(1500, 612); ticks(1); assert(!strcmp(text, "up to 60; 612 of 1500 map icons in use, 700 at most") && !sets && !left);
    /* they run out for a moment (a load): it stays; for longer: off, said once, and not on again by itself */
    icons(1500, 1461); ticks(5); assert(!sets); icons(1500, 1460); ticks(1); icons(1500, 1461); ticks(5); assert(!sets && state == 1);
    ticks(1); assert(sets == 1 && !state && told == 1 && left && !text[0]); ticks(50); icons(1500, 100); ticks(50); assert(sets == 1 && told == 1 && !state && !text[0]);
    /* from settings.txt: after a minute it needs what the row asks for, once; not before, and not with the row */
    fresh(1); icons(1000, 911); ticks(64); assert(!sets && state == 1); ticks(1); assert(sets == 1 && !state && told == 1 && left && !strcmp(logged, "More map markers: off, 911 of 1000 map icons are in use")); ticks(50); assert(sets == 1 && told == 1);
    fresh(1); icons(1000, 911); ticks(64); icons(1000, 910); ticks(1); icons(1000, 960); sets = 0; ticks(50); assert(!sets && state == 1);   /* 90 free once, then 40 will do */
    fresh(1); icons(1000, 100); ticks(59); icons(1000, 911); ticks(6); assert(!state);                                                       /* the save's own icons count */
    fresh(0); icons(1000, 910); assert(!mkr_set(1)); g_on[0] = 1; icons(1000, 960); sets = 0; ticks(100); assert(!sets && state == 1);
    fresh(1); icons(1500, 100); mkr_set(0);
    /* the player switches it on again */
    assert(!mkr_set(1) && state == 1); ticks(1); assert(!strncmp(text, "up to 60; 100 of 1500", 21));
    /* the pool is gone */
    fresh(1); sets = 0; pool = odd[0]; ticks(5); assert(!sets); ticks(1); assert(sets == 1 && !state && told == 1);
    /* another mod's bytes there: not ours to take out */
    fresh(1); sets = 0; state = -1; ticks(20); assert(!sets && !told && !text[0]);
    icons(1500, 100); state = 1; ticks(1); assert(text[0]); state = 0; ticks(1); assert(!text[0]);   /* no "ok" while the number is not in */
    /* the same number put in by another mod while the row is off: not ours either */
    fresh(0); state = 1; icons(1500, 1499); ticks(20); assert(!sets && !told && !text[0] && state == 1);
    puts("More Map Markers tests passed");
    return 0;
}
