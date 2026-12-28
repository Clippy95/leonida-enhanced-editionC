/* needs: gFC */
/* freecam.h: the free camera is given the game's own Look setting, and only values that really are that setting. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "colorfilter.h"
#include "patches.h"
#pragma GCC diagnostic pop
#define DIR_ "/nowhere"
enum { S_DONE = 1 };
static uint64_t g_base = 0x119d8000, object; static uint8_t cave[0x80], settings[0x1000], seen[0x80]; static int state = S_DONE, bad_read, writes; static char logged[4096];
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); }
static void switched(const char *f, ...) { (void)f; }
static void check_ran(const char *n, uint32_t c) { (void)n; (void)c; }
static int group_state(uint64_t b, const struct pgroup *g) { assert(b == g_base && g->l == gFC); return state; }
static int keyis(const char *k, const char *w) { return !strncmp(k, w, strlen(w)); }
static uint64_t settings_obj(void) { return object; }
static int phys_rw(uint64_t a, void *v, size_t n, int w) {
    if (a >= g_base + FC_S && a + n <= g_base + FC_S + sizeof cave) { memcpy(w ? cave + (a - g_base - FC_S) : v, w ? v : cave + (a - g_base - FC_S), n); writes += w; return 0; }
    assert(!w && object && a >= object && a + n <= object + sizeof settings);
    memcpy(v, settings + (a - object), n); return bad_read;
}
#include "freecam.h"
static uint32_t inv(void) { uint32_t v; memcpy(&v, cave + 0x6C, 4); return v; }    /* where asm/freecam.asm reads it (ST_INV) */
static void set(uint32_t look, uint32_t end) { memcpy(settings + 0x808 + 0x1E4, &look, 4); memcpy(settings + 0x808 + 0x698, &end, 4); }

int main(void) {
    static const char *const SAID[] = { "(not inverted)", "(up / down inverted)", "(left / right inverted)", "(both inverted)" };
    assert(offsetof(struct fcst, speed) == 0x60 && offsetof(struct fcst, ntog) == 0x68 && offsetof(struct fcst, inv) == 0x6C);
    fc_tick(); assert(!inv() && strstr(logged, "not readable yet")); logged[0] = 0; fc_tick(); assert(!logged[0]);   /* the game still loads: told once */
    object = 0x7f1200000000; set(1, 0); fc_tick(); assert(!inv());         /* its block is not made yet */
    static const uint32_t NEXT[] = { 1, 3, 2, 0, 2, 1, 0 };
    for (int k = 0; k < 14; k++) {                                          /* changed in the menu while the game runs */
        logged[0] = 0; set(NEXT[k % 7], k < 7 ? 0xCAFED00Du : 0xCAFEBABEu); fc_tick(); assert(inv() == NEXT[k % 7]);
        if (k) assert(strstr(logged, SAID[NEXT[k % 7]]));
        writes = 0; logged[0] = 0; fc_tick(); assert(!writes && !strstr(logged, "Look"));
    }
    set(1, 0xCAFED00Du); fc_tick(); memcpy(seen, cave, sizeof cave);
    set(4, 0xCAFED00Du); fc_tick(); set(0, 0xCAFED00Cu); fc_tick(); object = 0; fc_tick(); object = 0x7f1200000000; set(0, 0xCAFED00Du); bad_read = 1; fc_tick();
    assert(!memcmp(seen, cave, sizeof cave)); bad_read = 0;                 /* no such value, another block, none, a failed read: as it was */
    state = 0; fc_tick(); assert(inv() == 1); state = S_DONE; fc_tick(); assert(!inv());   /* another mod's code there: nothing is written */
    puts("the free camera follows the game's Look setting: ok");
    return 0;
}
