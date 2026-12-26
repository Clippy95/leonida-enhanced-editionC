/* needs: HAS_WORLD */
/* The names on the Weather row (weather_names.h): the game's array of option lists as it lies in its memory, and the tab's own
   record and labels for the row. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"

static uint64_t g_base = 0x119d8000;
static int logs, writes, no_write; static int64_t ms; static char last[256];
static uint64_t root_ptr; static uint8_t heap[0x4000]; static uint64_t dead;      /* the game's memory: one global and a heap */
#define HEAP 0x880000000ull
static uint8_t *mem(uint64_t a, size_t n) {
    if (a == g_base + LISTS_ROOT && n == 8) return (uint8_t *)&root_ptr;
    return a < HEAP || a - HEAP > sizeof heap - n || (dead && a <= dead && dead < a + n) ? NULL : heap + (a - HEAP);
}
static int cf_prd(void *c, uint64_t a, void *p, size_t n) { (void)c; uint8_t *s = mem(a, n); if (!s) return -1; memcpy(p, s, n); return 0; }
static int cf_pwr(void *c, uint64_t a, const void *p, size_t n) { (void)c; assert(n == 4); if (no_write && writes >= no_write) return -1; uint8_t *s = mem(a, n); assert(s); memcpy(s, p, n); writes++; return 0; }
static int64_t now_ms(void) { return ms; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
#define lg(...) (logs++, snprintf(last, sizeof last, __VA_ARGS__))
#include "weather_names.h"
#pragma GCC diagnostic pop

#define TABLE 0x100u
#define LIST  0x2000u
#define GROUP 0x2100u
static const uint32_t SHARED = 0x24403D9D;                    /* option 8's text is also in list 0xCB0F7A05 */
static struct wn_list *list(void) { return (struct wn_list *)(void *)(heap + LIST); }
static struct wn_group *group(int g) { return (struct wn_group *)(void *)(heap + GROUP) + g; }
static void entry(unsigned i, uint32_t id, uint64_t at) { memcpy(heap + TABLE + 16 * i, &id, 4); memcpy(heap + TABLE + 16 * i + 8, &at, 8); }
static void fresh(unsigned lists, unsigned place, int groups) {   /* as K read it on the console: 193 lists, ours somewhere */
    memset(heap, 0, sizeof heap); dead = 0; root_ptr = HEAP + 0x10;
    uint64_t t = HEAP + TABLE; uint16_t n = (uint16_t)lists;
    memcpy(heap + 0x18, &t, 8); memcpy(heap + 0x20, &n, 2);
    for (unsigned i = 0; i < lists; i++) entry(i, i < place ? 0x1000u + i : i == place ? WN_LIST : 0x70000000u + i, i == place ? HEAP + LIST : HEAP + 0x3000);
    *list() = (struct wn_list){ .vt = g_base + LISTS_CLASS, .refs = 1, .groups = (uint32_t)groups, .at = HEAP + GROUP };
    for (int g = 0; g < groups; g++) memset(group(g)->full, 0x80, 16);
    for (uint32_t o = 0; o < WN_N; o++) {
        struct wn_group *b = group((int)o % groups); int i = (int)(o * 7 % 16);
        while (b->full[i] >= 0) i = (i + 1) % 16;
        b->full[i] = (int8_t)(o * 11); b->o[i].option = o; b->o[i].key = WN_GAME[o];
    }
    logs = writes = no_write = 0; ms = 0; g_wn_at = g_wn_told = g_wn_in = 0;
}
static uint32_t *key(uint32_t option) {
    for (uint32_t g = 0; g < list()->groups && g < 8; g++) for (int i = 0; i < 16; i++) if (group((int)g)->full[i] >= 0 && group((int)g)->o[i].option == option) return &group((int)g)->o[i].key;
    return NULL;
}
static int named(void) { int n = 0; for (uint32_t o = 0; o < WN_N; o++) n += *key(o) == wn_key((int)o); return n; }

/* the tab's lines, as they stand in the version's folder */
static int hex(const char *h, uint32_t o) { unsigned v; assert(sscanf(h + 2 * o, "%2x", &v) == 1); return (int)v; }
static int tab8(uint32_t rva) { for (size_t i = 0; i < sizeof g_names / sizeof *g_names; i++) if (rva - g_names[i].rva < g_names[i].n) return hex(g_names[i].new_, rva - g_names[i].rva); assert(0); return 0; }
static uint64_t tab(uint32_t rva, int n) { uint64_t v = 0; while (n--) v = v << 8 | (uint64_t)tab8(rva + (uint32_t)n); return v; }
static void label(uint32_t hash, char *out) {
    uint32_t n = (uint32_t)tab(0xE806400, 8), at = 0; int found = 0;
    for (uint32_t i = 0; i < n; i++) if (tab(0xE806408 + 16 * i, 8) == hash) { at = (uint32_t)(tab(0xE806410 + 16 * i, 8) - 0x400000); found++; }
    assert(found == 1); at = (uint32_t)(tab(at + 8, 8) - 0x400000);
    while ((*out++ = (char)tab8(at++))) ;
}

int main(void) {
    for (unsigned place = 0; place < 193; place += 24) for (int groups = 1; groups < 3; groups++) {   /* found wherever it stands */
        fresh(193, place, groups); assert(wn_put() == 1 && writes == WN_N && named() == WN_N);
        assert(wn_put() == 1 && writes == WN_N);              /* once */
    }
    fresh(193, 81, 1); weather_names(); assert(named() == WN_N && logs == 1); ms = 9999; root_ptr = 0; weather_names(); assert(g_wn_in);
    root_ptr = HEAP + 0x10; ms = 10000; weather_names(); assert(g_wn_in && logs == 1); root_ptr = 0;   /* said once */
    ms = 20000; weather_names(); assert(!g_wn_in && logs == 1);  /* gone, there again with the game's keys: named again */
    fresh(193, 81, 1); weather_names(); assert(named() == WN_N);

    /* nothing is written: no list, not this one, not its ten options */
    fresh(193, 81, 1); root_ptr = 0; assert(!wn_put()); root_ptr = 5; assert(!wn_put());
    fresh(0, 0, 1); assert(!wn_put()); fresh(193, 81, 1); entry(81, WN_LIST - 1, HEAP + LIST); assert(!wn_put() && !writes);
    fresh(193, 81, 1); entry(81, WN_LIST, 0); assert(!wn_put()); entry(81, WN_LIST, 0x1234); assert(wn_put() == -1);
    fresh(193, 81, 1); list()->vt += 8; assert(wn_put() == -1); fresh(193, 81, 1); list()->has_default = 1; assert(wn_put() == -1);
    fresh(193, 81, 1); list()->groups = 0; assert(wn_put() == -1); list()->groups = 9; assert(wn_put() == -1); fresh(193, 81, 1); list()->at = 0; assert(wn_put() == -1);
    for (uint32_t o = 0; o < WN_N; o++) {
        fresh(193, 81, 1); *key(o) ^= 1; assert(wn_put() == -1 && !writes);                       /* another text */
        fresh(193, 81, 1); (key(o))[-1] = WN_N; assert(wn_put() == -1 && !writes);                /* another number */
        fresh(193, 81, 1); (key(o))[-1] = (o + 1) % WN_N; assert(wn_put() == -1 && !writes);      /* one twice */
        fresh(193, 81, 2); group((int)o % 2)->full[((uintptr_t)key(o) - (uintptr_t)group((int)o % 2)->o) / 8] = -1; assert(wn_put() == -1 && !writes);   /* one less */
        fresh(193, 81, 1); no_write = (int)o + 1; if (o + 1 < WN_N) assert(wn_put() == -1); no_write = 0; assert(wn_put() == 1 && named() == WN_N);   /* a write failed: the next look ends it */
    }
    for (uint64_t a = LIST; a < GROUP + 0x90; a += 4) if (a < LIST + 0x28 || a >= GROUP) { fresh(193, 81, 1); dead = HEAP + a; assert(wn_put() == -1 && !writes); }
    fresh(193, 81, 1); root_ptr = 0; for (int i = 0; i < 200; i++) { weather_names(); ms += 1000; }
    assert(logs == 1 && strstr(last, "is not there") && !writes);  /* said once */

    /* the tab: a list row on this list, 0 to 9, and a label of ours for each option, none of them one of the game's keys */
    uint32_t rec = OWNTOG_TITLE_46 - 0x10; char s[64], all[300] = "";
    assert(tab(rec + 0x10, 4) == joaat_l("vip_weather") && tab(rec + 0x18, 4) == 2 && tab(rec + 0x1C, 4) == WN_LIST);
    assert(!tab(rec + 0x28, 4) && tab(rec + 0x2C, 4) == WN_N - 1 && tab(rec + 0x30, 4) == 1 && !tab(rec + 0x34, 4) && tab(rec + 0x38, 4) == WN_N - 1);
    for (int o = 0; o < WN_N; o++) { label(wn_key(o), s); strcat(strcat(all, s), "|"); }
    assert(!strcmp(all, "Story|Sunny|Clouds|Overcast|Fog|Drizzle|Rain|Heavy rain|Thunderstorm|Hurricane|"));
    for (uint32_t i = 0, n = (uint32_t)tab(0xE806400, 8); i < n; i++) for (int o = 0; o < WN_N; o++) assert(tab(0xE806408 + 16 * i, 8) != WN_GAME[o]);
    assert(WN_GAME[8] == SHARED);
    puts("Weather name checks passed");
    return 0;
}
