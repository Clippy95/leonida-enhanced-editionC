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
static int logs, writes, no_write, lost; static int64_t ms; static char last[256];
static uint64_t root_ptr, class_[9]; static uint8_t heap[0x4000], own[0x1000]; static uint64_t dead;   /* the game's memory: two globals and a heap; our block */
#define HEAP 0x880000000ull
static uint8_t *mem(uint64_t a, size_t n) {
    if (dead && a <= dead && dead < a + n) return NULL;
    if (a == g_base + LISTS_ROOT && n == 8) return (uint8_t *)&root_ptr;
    if (a == g_base + LISTS_CLASS && n == sizeof class_) return (uint8_t *)class_;
    if (a >= g_base + 0xE818000 && a + n <= g_base + 0xE819000) return own + (a - g_base - 0xE818000);
    return a < HEAP || a - HEAP > sizeof heap - n ? NULL : heap + (a - HEAP);
}
static uint64_t the_place;                                    /* the pointer in the array: the only thing of the game's that may change */
static int reads, goes_at, how, went;                         /* after that many reads the array is another one */
static void array_goes(void) {
    uint64_t v = 5; went = 1;
    if (how == 0) root_ptr = 0;
    if (how == 1) memcpy(mem(the_place, 8), &v, 8);
    if (how == 2) memcpy(mem(the_place - 8, 4), &v, 4);
}
static int cf_prd(void *c, uint64_t a, void *p, size_t n) {
    (void)c; uint8_t *s = mem(a, n); if (!s) return -1;
    memcpy(p, s, n);
    if (++reads == goes_at) array_goes();
    return 0;
}
static int cf_pwr(void *c, uint64_t a, const void *p, size_t n) {
    (void)c; writes++;
    if (writes == no_write) return -1;
    assert(a != the_place || !went);
    assert(a == the_place ? n == 8 : a >= g_base + 0xE818E00 && a + n <= g_base + 0xE818FA0);
    uint8_t *s = mem(a, n); if (!s) return -1;
    if (!lost) memcpy(s, p, n);
    return 0;
}
static int64_t now_ms(void) { return ms; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
#define lg(...) (logs++, snprintf(last, sizeof last, __VA_ARGS__))
#include "weather_names.h"
#pragma GCC diagnostic pop

#define TABLE 0x100u
#define LIST  0x2000u
#define GROUP 0x2100u
static struct wn_list *list(void) { return (struct wn_list *)(void *)(heap + LIST); }
static struct wn_group *group(int g) { return (struct wn_group *)(void *)(heap + GROUP) + g; }
static void entry(uint32_t i, uint32_t id, uint64_t at) { struct { uint32_t id, a; uint64_t at; } e = { id, 0, at }; memcpy(heap + TABLE + i * 16, &e, 16); }
/* the game fills its lists by the same hash the lookup uses */
static void fresh(uint32_t lists, uint32_t place, int groups) {
    memset(heap, 0, sizeof heap); memset(own, 0, sizeof own); dead = 0;
    struct { uint64_t vt, table; uint16_t n; } root = { 1, HEAP + TABLE, (uint16_t)lists };
    memcpy(heap + 0x10, &root, sizeof root); root_ptr = HEAP + 0x10;
    for (uint32_t i = 0; i < lists; i++) entry(i, i < place ? WN_LIST - (place - i) * 0x4000u : WN_LIST + (i - place) * 0x4000u, HEAP + (i == place ? LIST : 0x3F00));
    the_place = HEAP + TABLE + place * 16 + 8;
    for (int i = 0; i < 9; i++) class_[i] = g_base + 0x51D0000u + (uint32_t)i * 0x100;
    *list() = (struct wn_list){ .vt = g_base + LISTS_CLASS, .groups = (uint32_t)groups, .at = HEAP + GROUP };
    for (int g = 0; g < 8; g++) memset(group(g)->full, -128, 16);
    for (uint32_t o = 0; o < WN_OLD; o++) {
        uint32_t h = wn_hash(o); struct wn_group *b = group((int)(h >> 7 & (uint32_t)(groups - 1))); int i = 0;
        while (b->full[i] >= 0) i++;
        b->full[i] = (int8_t)(h & 0x7F); b->o[i].option = o; b->o[i].key = WN_GAME[o];
    }
    logs = writes = no_write = reads = goes_at = went = 0; ms = 0; g_wn_at = g_wn_told = g_wn_in = 0;
}
/* the game's lookup of an option's text, step by step as at 0x51CF92B; 0 = none */
static uint32_t text_of(uint64_t at, uint32_t option) {
    struct wn_list l; assert(!cf_prd(NULL, at, &l, sizeof l)); if (!l.groups) return 0;
    uint32_t h = wn_hash(option);
    for (uint32_t g = h >> 7, tries = 0;; g++) {
        assert(tries++ < 64);                                 /* it has no end of its own when no group has an empty place */
        struct wn_group b; assert(!cf_prd(NULL, l.at + (g & (l.groups - 1)) * sizeof b, &b, sizeof b));
        for (int i = 0; i < 16; i++) if ((uint8_t)b.full[i] == (h & 0x7F) && b.o[i].option == option) return b.o[i].key;
        for (int i = 0; i < 16; i++) if ((uint8_t)b.full[i] == 0x80) return 0;
    }
}
static uint64_t in_array(void) { uint64_t v; memcpy(&v, mem(the_place, 8), 8); return v; }
/* The game's own list, option 0 up: the colors of the icons in shop lists (issue 46). Not taken from weather_names.h. */
static uint32_t games(int o) {
    static const char *const color[10] = { "color_shop_icon_default", "color_shop_icon_unaffordable", "color_shop_icon_new", "color_shop_icon_warning", "color_shop_icon_exclusive", "color_shop_icon_personal", 0, 0, "color_heat", 0 };
    return color[o] ? joaat_l(color[o]) : o == 6 ? 0x4A995F1D : o == 7 ? 0x7E01B79A : 0xF4C2B832;
}
static int named(void) {                                      /* the array leads to our list, and every option has its label */
    uint64_t at = in_array(); struct wn_list l; uint64_t vt[9];
    if (at != g_base + 0xE818E50 || cf_prd(NULL, at, &l, sizeof l) || cf_prd(NULL, l.vt, vt, sizeof vt)) return 0;
    for (int o = 0; o < WN_N; o++) if (text_of(at, (uint32_t)o) != (o < 10 ? games(o) : joaat_l(o == 10 ? "vip_weather_10" : o == 11 ? "vip_weather_11" : o == 12 ? "vip_weather_12" : "vip_weather_13"))) return 0;
    struct wn_group g[2]; if (l.groups != 2 || cf_prd(NULL, l.at, g, sizeof g) || !memchr(g[0].full, 0x80, 16) || !memchr(g[1].full, 0x80, 16)) return 0;   /* a search can end in each */
    if (text_of(at, WN_OPTIONS) || text_of(at, 0xFFFFFFFF) || l.has_default || l.default_key) return 0;
    /* taking a list down (functions 0 and 1) does nothing: it is the one that only says 1. The others are the game's. */
    return vt[0] == class_[2] && vt[1] == class_[2] && !memcmp(vt + 2, class_ + 2, 7 * 8);
}
static int untouched(void) { static uint8_t zero[sizeof own]; return in_array() == HEAP + LIST && !memcmp(own, zero, sizeof own); }
static uint32_t *key(uint32_t option) {
    for (uint32_t g = 0; g < list()->groups && g < 8; g++) for (int i = 0; i < 16; i++) if (group((int)g)->full[i] >= 0 && group((int)g)->o[i].option == option) return &group((int)g)->o[i].key;
    return NULL;
}

/* the tab's lines, as they stand in the version's folder */
static int hex(const char *h, uint32_t o) { unsigned v; assert(sscanf(h + 2 * o, "%2x", &v) == 1); return (int)v; }
static int tab8(uint32_t rva) { for (size_t i = 0; i < (size_t)TAB_COUNT; i++) if (rva - TAB_LINES[i].rva < TAB_LINES[i].n) return hex(TAB_LINES[i].new_, rva - TAB_LINES[i].rva); assert(0); return 0; }
static uint64_t tab(uint32_t rva, int n) { uint64_t v = 0; while (n--) v = v << 8 | (uint64_t)tab8(rva + (uint32_t)n); return v; }
static void label(uint32_t hash, char *out) {
    uint32_t n = (uint32_t)tab(0xE806400, 8), at = 0; int found = 0;
    for (uint32_t i = 0; i < n; i++) if (tab(0xE806408 + 16 * i, 8) == hash) { at = (uint32_t)(tab(0xE806410 + 16 * i, 8) - 0x400000); found++; }
    assert(found == 1); at = (uint32_t)(tab(at + 8, 8) - 0x400000);
    while ((*out++ = (char)tab8(at++))) ;
}

int main(void) {
    /* the hash is the game's: the order of the ten options in the running game (r310-console, lists.txt) comes out of it */
    fresh(193, 81, 2); { static const uint8_t live[2][7] = { { 6, 0, 2, 3, 6, 8, 9 }, { 4, 1, 4, 5, 7 } }; for (int g = 0; g < 2; g++) for (int i = 0; i < live[g][0]; i++) assert(group(g)->full[i] >= 0 && group(g)->o[i].option == live[g][i + 1]); }
    for (uint32_t o = 0; o < WN_OLD; o++) assert(text_of(HEAP + LIST, o) == WN_GAME[o]);
    assert(text_of(HEAP + LIST, 8) == 0x24403D9D && text_of(HEAP + LIST, 9) == 0xF4C2B832 && text_of(HEAP + LIST, 1) == 0x2C1D9043);

    /* every key the game's list has stays at its place in ours: whoever asks for one of its ten options gets what the game would have given */
    for (int o = 0; o < 10; o++) { fresh(193, 81, 2); uint32_t before = text_of(in_array(), (uint32_t)o); assert(before == games(o) && wn_put() == 1 && in_array() != HEAP + LIST && text_of(in_array(), (uint32_t)o) == before); }

#ifdef LEONIDA_QSSR
    {
        qs_select_menu(1);
        static const char *sizes[] = {"1440p","1112p","1080p","960p","900p","846p","720p","480p","1440p","2160p"};
        fresh(193, 81, 2);
        assert(wn_put()==1 && named() && WN_N==14 && WN_OPTIONS==24);
        for (int i=0;i<WN_OPTIONS-WN_N;i++) {
            char text[64];
            label(text_of(in_array(),WN_N+i),text);
            assert(!strcmp(text,sizes[i]));
        }
        qs_select_menu(0);
        fresh(193, 81, 2);
        assert(wn_put()==1 && named() && WN_OPTIONS==14);
        for (int i=WN_N;i<WN_MAX;i++) assert(!text_of(in_array(),i));
    }
#endif
    for (unsigned place = 0; place < 193; place += 24) for (int groups = 1; groups < 3; groups++) {   /* found wherever it stands */
        fresh(193, place, groups); uint8_t before[sizeof heap]; memcpy(before, heap, sizeof heap);
        assert(wn_put() == 1 && writes == 2 && named());
        for (size_t i = 0; i < sizeof heap; i++) assert(heap[i] == before[i] || HEAP + i - the_place < 8);   /* the game's own list stays as it is */
        assert(wn_put() == 1 && writes == 2);                 /* once */
    }
    fresh(193, 81, 1); weather_names(); assert(named() && logs == 1); ms = 9999; root_ptr = 0; weather_names(); assert(g_wn_in);
    root_ptr = HEAP + 0x10; ms = 10000; weather_names(); assert(g_wn_in && logs == 1); root_ptr = 0;   /* said once */
    ms = 20000; weather_names(); assert(!g_wn_in && logs == 1);
    root_ptr = HEAP + 0x10; ms = 30000; entry(81, WN_LIST, HEAP + LIST); weather_names(); assert(named() && writes == 3);   /* the game read its lists anew: only the pointer */
    own[0xE00 + 0x90] ^= 1; ms = 60000; weather_names(); assert(named() && writes == 4);   /* our list was written over */

    /* nothing is written: no list, not this one, not its ten options */
    fresh(193, 81, 1); root_ptr = 0; assert(!wn_put()); root_ptr = 5; assert(!wn_put() && untouched());
    fresh(0, 0, 1); assert(!wn_put()); fresh(193, 81, 1); entry(81, WN_LIST - 1, HEAP + LIST); assert(!wn_put() && untouched());
    fresh(193, 81, 1); entry(81, WN_LIST, 0); assert(!wn_put()); entry(81, WN_LIST, 0x1234); assert(wn_put() == -1 && !writes);
    fresh(193, 81, 1); list()->vt += 8; assert(wn_put() == -1 && untouched()); fresh(193, 81, 1); list()->has_default = 1; assert(wn_put() == -1 && untouched());
    fresh(193, 81, 1); list()->groups = 0; assert(wn_put() == -1); list()->groups = 9; assert(wn_put() == -1); fresh(193, 81, 1); list()->at = 0; assert(wn_put() == -1 && untouched());
    for (int i = 0; i < 9; i++) { fresh(193, 81, 1); class_[i] = 0; assert(wn_put() == -1 && untouched()); }
    for (uint32_t o = 0; o < WN_OLD; o++) {
        fresh(193, 81, 1); *key(o) ^= 1; assert(wn_put() == -1 && untouched());                       /* another text */
        fresh(193, 81, 1); (key(o))[-1] = WN_OLD; assert(wn_put() == -1 && untouched());              /* another number */
        fresh(193, 81, 1); (key(o))[-1] = (o + 1) % WN_OLD; assert(wn_put() == -1 && untouched());    /* one twice */
        fresh(193, 81, 1); group(0)->full[((uintptr_t)key(o) - (uintptr_t)group(0)->o) / 8] = -128; assert(wn_put() == -1 && untouched());   /* one less */
    }
    for (uint64_t a = LIST; a < GROUP + 0x90; a += 4) if (a < LIST + 0x28 || a >= GROUP) { fresh(193, 81, 1); dead = HEAP + a; assert(wn_put() == -1 && !writes); }
    /* a write that fails: the array never leads to a list that is not whole, and the next look ends it */
    for (int w = 1; w < 3; w++) { fresh(193, 81, 1); no_write = w; assert(wn_put() == -1 && in_array() == HEAP + LIST); no_write = 0; assert(wn_put() == 1 && named()); }
    fresh(193, 81, 1); dead = g_base + 0xE818E60; assert(wn_put() == -1 && in_array() == HEAP + LIST); dead = 0;
    fresh(193, 81, 1); lost = 1; assert(wn_put() == -1 && writes == 1); lost = 0;   /* our list is read back before the array leads to it */
    /* the array goes while we look: its pointer is not written any more. Only after our very last read nothing can tell */
    fresh(193, 81, 1); assert(wn_put() == 1); int all_reads = reads, stopped = 0;
    for (how = 0; how < 3; how++) for (int r = 1; r < all_reads - (how ? 0 : 8); r++) { fresh(193, 81, 1); goes_at = r; if (wn_put() < 1) stopped++; }
    assert(stopped);
    fresh(193, 81, 1); root_ptr = 0; for (int i = 0; i < 200; i++) { weather_names(); ms += 1000; }
    assert(logs == 1 && strstr(last, "is not there") && !writes);  /* said once */

    /* the tab: a list row on this list, 0 to 16, and a label of ours for each option: for the ten the game has under its key, for the others under ours */
    uint32_t rec = OWNTOG_TITLE_46 - 0x10; char s[64], all[300] = "";
    assert(tab(rec + 0x10, 4) == joaat_l("vip_weather") && tab(rec + 0x18, 4) == 2 && tab(rec + 0x1C, 4) == WN_LIST);
    assert(!tab(rec + 0x28, 4) && tab(rec + 0x2C, 4) == WN_N - 1 && tab(rec + 0x30, 4) == 1 && !tab(rec + 0x34, 4) && tab(rec + 0x38, 4) == WN_N - 1);
    for (int o = 0; o < WN_N; o++) { label(o < 10 ? games(o) : wn_key(o), s); strcat(strcat(all, s), "|"); }
    assert(!strcmp(all, "Story|Sunny|Clouds|Summer haze|Overcast|Fog|Thick fog|Drizzle|Light rain|Rain|Heavy rain|Rain and thunder|Thunderstorm|Hurricane|"));
    puts("Weather name checks passed");
    return 0;
}
