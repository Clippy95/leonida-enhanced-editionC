/* The names on the Weather row. The row is a list row of the game's settings menu (tabrows.py, LISTS): it shows option n of an option
   list, and the list holds the key of that option's text. The list is one of the game's own that no row of the game uses. Its ten keys are
   changed to keys of our own labels, so none of the game's texts is answered by us: one of the ten is in a second list too.
   Heap data of the running game: looked up as the game does it (0x1E158B7, in 01.002.001 0x1F68727: an array sorted by id), all ten or none.
   Included by world_rows.h; tested in tests/test_weather_names.c. */
#ifndef LEONIDA_WEATHER_NAMES_H
#define LEONIDA_WEATHER_NAMES_H

#define WN_LIST 0x6D126853u
#define WN_N    10
static const uint32_t WN_GAME[WN_N] = { 0x3EE7FD18, 0x2C1D9043, 0xE15BD158, 0x3D5DFBCB, 0x1BB37A9B, 0x68292FDC, 0x4A995F1D, 0x7E01B79A,
                                        0x24403D9D, 0xF4C2B832 };   /* the same in both versions */
struct wn_list { uint64_t vt; uint32_t refs; uint8_t has_default, a[3]; uint32_t default_key, b, groups, c; uint64_t at; };
struct wn_group { int8_t full[16]; struct { uint32_t option, key; } o[16]; };   /* full: below 0 = that place is empty */
_Static_assert(sizeof(struct wn_list) == 0x28 && offsetof(struct wn_list, groups) == 0x18 && sizeof(struct wn_group) == 0x90, "the game's option list");

static uint32_t wn_key(int option) {
    char s[24];
    snprintf(s, sizeof s, "vip_weather_%d", option);
    return joaat_l(s);
}
/* The list, 0 = not there (yet). */
static uint64_t wn_find(void) {
    uint64_t root = 0, table = 0;
    uint16_t n = 0;
    if (cf_prd(NULL, g_base + LISTS_ROOT, &root, 8) || !root || cf_prd(NULL, root + 8, &table, 8) || cf_prd(NULL, root + 0x10, &n, 2) || !table) return 0;
    for (uint32_t lo = 0, hi = n; lo < hi; ) {
        struct { uint32_t id, a; uint64_t list; } e;
        uint32_t mid = (lo + hi) / 2;
        if (cf_prd(NULL, table + mid * sizeof e, &e, sizeof e)) return 0;
        if (e.id == WN_LIST) return e.list;
        if (e.id < WN_LIST) lo = mid + 1; else hi = mid;
    }
    return 0;
}
/* 1 = the ten names are in, 0 = the list is not there yet, -1 = it is not the list we know (nothing written) or a write failed. */
static int wn_put(void) {
    struct wn_list l;
    uint64_t list = wn_find(), at[WN_N] = {0};
    if (!list) return 0;
    if (cf_prd(NULL, list, &l, sizeof l) || l.vt != g_base + LISTS_CLASS || l.has_default || !l.groups || l.groups > 8 || !l.at) return -1;
    int n = 0, ours = 0;
    for (uint32_t g = 0; g < l.groups; g++) {
        struct wn_group b;
        uint64_t va = l.at + g * sizeof b;
        if (cf_prd(NULL, va, &b, sizeof b)) return -1;
        for (uint32_t i = 0; i < 16; i++) {
            if (b.full[i] < 0) continue;
            uint32_t o = b.o[i].option;
            if (o >= WN_N || at[o]) return -1;
            if (b.o[i].key == wn_key((int)o)) ours++;
            else if (b.o[i].key != WN_GAME[o]) return -1;
            at[o] = va + offsetof(struct wn_group, o) + i * sizeof b.o[0] + 4;
            n++;
        }
    }
    if (n != WN_N) return -1;
    for (int o = 0; o < WN_N && ours != WN_N; o++) {
        uint32_t k = wn_key(o);
        if (cf_pwr(NULL, at[o], &k, 4)) return -1;
    }
    return 1;
}
static int g_wn_told, g_wn_in;    /* tries without the names; the last look found them in */
static int64_t g_wn_at;           /* the next look */
static void weather_names(void) {
    if (now_ms() < g_wn_at) return;
    int r = wn_put();
    g_wn_at = now_ms() + (r > 0 ? 10000 : 1000);
    if (r > 0 && !g_wn_in) lg("Weather row: its names are in");
    if (r <= 0 && ++g_wn_told == 60) lg("Weather row: no names, the game's list %s", r ? "is not the one we know" : "is not there");
    g_wn_in = r > 0;
}
#endif
