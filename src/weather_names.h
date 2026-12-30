/* The names on the Weather row. The row is a list row of the game's settings menu (tabrows.py, LISTS): it shows option n of an option
   list, and the list holds the key of that option's text. The game finds a list by its number in an array sorted by it (0x1E158B7, in
   01.002.001 0x1F68727). We take the number of one of the game's own lists, but that has ten options only: so the array gets a list of ours
   for that number, with as many options as the row has. The game's list stays as it is, nobody comes to it any more.
   The game still asks for that number: it is the colors of the icons in shop lists (issue 46). So options 0 to 9 keep the game's keys, and
   our labels for them have those keys too: asked for a color the key gives the color, asked for a text it gives our name. Only the
   options the game's list does not have get keys of our own.
   Our list lies in the own block and is of a class of our own: the game's nine functions, but the two that take a list down do nothing.
   When the game reads its lists anew it takes every one in the array down first (0x8BB1C40, in 01.002.001 0x8C46930), and ours is none it could free.
   One pointer is written, last, and only over the list we know. Included by world_rows.h; tested in tests/test_weather_names.c. */
#ifndef LEONIDA_WEATHER_NAMES_H
#define LEONIDA_WEATHER_NAMES_H

#define WN_LIST  0x6D126853u
#define WN_N     14                 /* options of the row, as in tabrows.py */
#ifdef LEONIDA_QSSR
#define WN_MAX (WN_N + QS_INPUT_COUNT + QS_OUTPUT_COUNT)
#define WN_OPTIONS (qs_available ? WN_MAX : WN_N)
#else
#define WN_MAX WN_N
#define WN_OPTIONS WN_N
#endif
#define WN_BOX   0xE818E00u         /* struct wn_own */
#define WN_OLD   10
static const uint32_t WN_GAME[WN_OLD] = { 0x3EE7FD18, 0x2C1D9043, 0xE15BD158, 0x3D5DFBCB, 0x1BB37A9B, 0x68292FDC, 0x4A995F1D, 0x7E01B79A,
                                          0x24403D9D, 0xF4C2B832 };   /* the keys of the game's list, the same in both versions: COLOR_SHOP_ICON_DEFAULT, _UNAFFORDABLE, _NEW, _WARNING, _EXCLUSIVE, _PERSONAL, two unknown, COLOR_HEAT, one unknown. tabrows.py has them too */
#define WN_SLOTS 9                  /* functions of the class */
struct wn_list { uint64_t vt; uint32_t refs; uint8_t has_default, a[3]; uint32_t default_key, b, groups, c; uint64_t at; };
/* A hash table: an option's group is in bits 7 up of its hash, full = the low 7 bits; -128 = that place is empty, and the search ends in
   a group that has one. */
struct wn_group { int8_t full[16]; struct { uint32_t option, key; } o[16]; };
struct wn_own { uint64_t vt[WN_SLOTS], pad; struct wn_list list; uint64_t pad2; struct wn_group g[2]; };
_Static_assert(sizeof(struct wn_list) == 0x28 && offsetof(struct wn_list, groups) == 0x18 && sizeof(struct wn_group) == 0x90, "the game's option list");
_Static_assert(sizeof(struct wn_own) == 0x1A0 && WN_MAX <= 28, "its place in the own block, and an empty place in each group");

static uint32_t wn_key(int option) {
    char s[24];
    if (option < WN_OLD) return WN_GAME[option];
#ifdef LEONIDA_QSSR
    if (option >= WN_N) {
        snprintf(s, sizeof s, "vip_qssr_size_%d", option - WN_N);
        return joaat_l(s);
    }
#endif
    snprintf(s, sizeof s, "vip_weather_%d", option);
    return joaat_l(s);
}
static uint32_t wn_hash(uint32_t x) {   /* as the game's lookup works it out (0x51CF92B, 01.002.001 0x52F08AB) */
    x = (x ^ x >> 16) * 0x85EBCA6B;
    x = (x ^ x >> 13) * 0xC2B2AE35;
    return x ^ x >> 16;
}
/* Our list as it has to lie there. 0 = made. */
static int wn_make(struct wn_own *w) {
    memset(w, 0, sizeof *w);
    if (cf_prd(NULL, g_base + LISTS_CLASS, w->vt, sizeof w->vt)) return -1;
    for (int i = 0; i < WN_SLOTS; i++) if (w->vt[i] <= g_base) return -1;
    w->vt[0] = w->vt[1] = w->vt[2];     /* that one only says 1 */
    w->list = (struct wn_list){ .vt = g_base + WN_BOX, .groups = 2, .at = g_base + WN_BOX + offsetof(struct wn_own, g) };
    memset(w->g[0].full, -128, 16);
    memset(w->g[1].full, -128, 16);
    for (int o = 0; o < WN_OPTIONS; o++) {
        uint32_t h = wn_hash((uint32_t)o), g = h >> 7 & 1, i = 0;
        while (w->g[g].full[i] >= 0) if (++i == 16) { i = 0; g ^= 1; }
        w->g[g].full[i] = (int8_t)(h & 0x7F);
        w->g[g].o[i].option = (uint32_t)o;
        w->g[g].o[i].key = wn_key(o);
    }
    return 0;
}
/* The place in the array that points to the list, 0 = not there (yet). */
static uint64_t wn_find(uint64_t *list) {
    uint64_t root = 0, table = 0;
    uint16_t n = 0;
    if (cf_prd(NULL, g_base + LISTS_ROOT, &root, 8) || !root || cf_prd(NULL, root + 8, &table, 8) || cf_prd(NULL, root + 0x10, &n, 2) || !table) return 0;
    for (uint32_t lo = 0, hi = n; lo < hi; ) {
        struct { uint32_t id, a; uint64_t list; } e;
        uint32_t mid = (lo + hi) / 2;
        if (cf_prd(NULL, table + mid * sizeof e, &e, sizeof e)) return 0;
        if (e.id == WN_LIST) { *list = e.list; return e.list ? table + mid * sizeof e + 8 : 0; }
        if (e.id < WN_LIST) lo = mid + 1; else hi = mid;
    }
    return 0;
}
/* The game's own list for that number: its class, and exactly the ten options we know. */
static int wn_known(uint64_t list) {
    struct wn_list l;
    uint32_t seen = 0;
    if (cf_prd(NULL, list, &l, sizeof l) || l.vt != g_base + LISTS_CLASS || l.has_default || !l.groups || l.groups > 8 || !l.at) return 0;
    for (uint32_t g = 0; g < l.groups; g++) {
        struct wn_group b;
        if (cf_prd(NULL, l.at + g * sizeof b, &b, sizeof b)) return 0;
        for (uint32_t i = 0; i < 16; i++) {
            if (b.full[i] < 0) continue;
            uint32_t o = b.o[i].option;
            if (o >= WN_OLD || seen >> o & 1 || b.o[i].key != WN_GAME[o]) return 0;
            seen |= 1u << o;
        }
    }
    return seen == (1u << WN_OLD) - 1;
}
/* 1 = the names are in, 0 = the list is not there yet, -1 = it is not the list we know (nothing written) or a write failed. */
static int wn_put(void) {
    struct wn_own want, is;
    uint64_t list = 0, at = wn_find(&list), ours = g_base + WN_BOX + offsetof(struct wn_own, list);
    if (!at) return 0;
    if ((list != ours && !wn_known(list)) || wn_make(&want)) return -1;
    if (cf_prd(NULL, g_base + WN_BOX, &is, sizeof is)) return -1;
    if (memcmp(&is, &want, sizeof is) &&
        (cf_pwr(NULL, g_base + WN_BOX, &want, sizeof want) || cf_prd(NULL, g_base + WN_BOX, &is, sizeof is) || memcmp(&is, &want, sizeof is))) return -1;
    if (list == ours) return 1;
    uint64_t now = 0;                   /* the array goes with the menu: found once more right before the write, its last read is this very entry */
    if (wn_find(&now) != at || now != list) return 0;
    return cf_pwr(NULL, at, &ours, 8) ? -1 : 1;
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
