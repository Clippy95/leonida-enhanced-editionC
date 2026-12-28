#include <assert.h>
#include <stdlib.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "colorlooks.h"
#include "patches.h"
#pragma GCC diagnostic pop

/* Small synthetic game tables. Only the ranges used by the filter exist. */
static uint8_t tables[0x30], slot[9], objects[0x200], params[256];
static uint64_t bad;
static unsigned writes, fail_write;
static uint8_t *map(uint64_t a, size_t n) {
    if (bad == a) return NULL;
    const struct { uint64_t at; uint8_t *bytes; size_t size; } regions[] = {
        {CF_MODS_PTR, tables, sizeof tables}, {CF_OV_IDX, slot, sizeof slot},
        {0x1000, objects, sizeof objects}, {0xE801000, params, sizeof params},
    };
    for (unsigned i = 0; i < sizeof regions / sizeof regions[0]; ++i)
        if (n <= regions[i].size && a - regions[i].at <= regions[i].size - n)
            return regions[i].bytes + (a - regions[i].at);
    return NULL;
}
static int rd(void *ctx, uint64_t a, void *v, size_t n) {
    (void)ctx;
    uint8_t *p = map(a, n);
    if (!p) return -1;
    memcpy(v, p, n);
    return 0;
}
static int wr(void *ctx, uint64_t a, const void *v, size_t n) {
    (void)ctx;
    uint8_t *p = map(a, n);
    if (!p || writes + 1 == fail_write) return -1;
    memcpy(p, v, n);
    ++writes;
    return 0;
}
static void put(uint64_t a, uint64_t v) { assert(!wr(NULL, a, &v, 8)); }

/* Optional: with this version's unpacked eboot (0x4000 bytes before the first segment), every field number is that of
   the field with this name hash in the game's own table of definitions: {number, name hash, ...}, 24 bytes each. */
static void check_fields(const char *path) {
    static const struct { uint32_t id, hash; } fields[] = {
        {CF_BLOOM, 0x5023e4b8}, {CF_SATURATION, 0x66c4fcf2}, {CF_TINT_R, 0x74ca0a02}, {CF_TINT_G, 0x78d211b2}, {CF_TINT_B, 0x8ab3b575},
        {CF_SHIFT_R, 0xeb31d648}, {CF_SHIFT_G, 0x933ea663}, {CF_SHIFT_B, 0xd086a0f6},
        {CF_PHOTO_GRADE, 0xa67d2b83}, {CF_PHOTO_SATURATION, 0x616ca4b3}, {CF_PHOTO_CONTRAST, 0x9614c2d5},
    };
    static const struct { uint32_t tail, table, count; } versions[] = {{0x8EC92CC, 0x9da7920, 1412}, {0x8F692DC, 0x9e48870, 1407}};
    static uint32_t def[1412][6];
    int v = versions[0].tail == TEXT_TAIL_LO ? 0 : 1;
    assert(versions[v].tail == TEXT_TAIL_LO);
    FILE *f = fopen(path, "rb");
    assert(f && !fseek(f, 0x4000 + (long)versions[v].table, SEEK_SET) && fread(def, 24, versions[v].count, f) == versions[v].count);
    fclose(f);
    for (size_t k = 0; k < sizeof fields / sizeof fields[0]; k++) {
        unsigned hits = 0;
        for (uint32_t i = 0; i < versions[v].count; i++) hits += def[i][1] == fields[k].hash;
        assert(hits == 1 && fields[k].id < versions[v].count && def[fields[k].id][0] == fields[k].id && def[fields[k].id][1] == fields[k].hash);
    }
    puts("All eleven colour field numbers match the game's definitions");
}

/* The looks: a saved number keeps its look, the row in the tab offers and names exactly these, and every list fits the host. */
static void check_looks(void) {
    static const char *const SAVED[] = { "Off", "Vice Neon", "Miami Pink", "Mexico Filter", "Golden Hour", "Synthwave", "Noir", "Old Film", "Night Vision", "Bleach",
        "Cold Blue", "Matrix", "Vivid", "Deep Black", "Teal and Orange", "Faded 80s", "Sepia", "Clear Day", "San Andreas PS2" };
    static uint8_t tab[0x10000], b[2048];
    uint32_t most = 0;
    assert(CF_N == (int)(sizeof SAVED / sizeof *SAVED));
    for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++) {
        const struct pline *l = &g_names[i];
        if (l->rva < 0xE800000 || l->rva + l->n > 0xE810000) continue;
        for (uint32_t k = 0; k < l->n; k++) { char h[3] = { l->new_[2 * k], l->new_[2 * k + 1], 0 }; b[k] = (uint8_t)strtoul(h, NULL, 16); }
        memcpy(tab + (l->rva - 0xE800000), b, l->n);
    }
    memcpy(&most, tab + (OWNTOG_TITLE_15 - 0xE800000) + 28, 4);
    assert(most == (uint32_t)CF_N - 1);
    const char *text = NULL;
    for (size_t k = 0; k + 16 < sizeof tab; k++) if (!memcmp(tab + k, "0 Off, 1 Vice", 13)) { assert(!text); text = (const char *)tab + k; }
    assert(text);
    for (int i = 0; i < CF_N; i++) {
        const struct cf_preset *p = &CF_PRESETS[i];
        char name[64]; snprintf(name, sizeof name, "%d %s", i, p->name);
        assert(!strcmp(p->name, SAVED[i]) && strstr(text, name) && p->def_strength <= 10);
        assert((p->kind == CF_VARS) == (p->nvars > 0) && (p->kind == CF_VARS || !i) == !p->hash && p->nvars <= CF_HOST_MAX);
        float r = 1, g = 1, blue = 1;                          /* a tint changes the color, not how bright the picture is: 1 is neutral. 3, 10 and 11 are older */
        for (int k = 0; k < p->nvars; k++) if (p->vars[k].var == CF_TINT_R) r = p->vars[k].a; else if (p->vars[k].var == CF_TINT_G) g = p->vars[k].a; else if (p->vars[k].var == CF_TINT_B) blue = p->vars[k].a;
        float light = 0.21f * r + 0.72f * g + 0.07f * blue;
        assert(i < 12 || (light > 0.9f && light < 1.1f));
        for (int k = 0; k < p->nvars; k++) for (int j = 0; j < k; j++) assert(p->vars[k].var != p->vars[j].var);
        /* with No Bloom on no look brings glow of its own, and the rest of it stays; with it off everything goes in */
        int glow = 0, glow_nb = 0, all = cf_nvars(p, 0), nb = cf_nvars(p, 1);
        for (int k = 0; k < p->nvars; k++) { glow += p->vars[k].var == CF_BLOOM; glow_nb += k < nb && p->vars[k].var == CF_BLOOM; }
        for (int k = 0; k < p->nvars; k++) assert(p->vars[k].var != CF_BLOOM || p->vars[k].a < 1);     /* from 1.0 on it is white fog */
        assert(all == p->nvars && !glow_nb && nb == all - glow && glow == (i == 18));
    }
}

int main(int argc, char **argv) {
    if (argc > 1) check_fields(argv[1]);
    check_looks();
    const struct cf_mem m = {rd, wr, NULL, 0};
    const struct cf_prm tint = {CF_TINT_R, 0.4f, 0.8f};
    const struct cf_preset presets[] = {
        {"Off", CF_GAME, 0, 0, NULL, 0}, {"A", CF_GAME, 123, 8, NULL, 0},
        {"B", CF_VARS, 0, 5, &tint, 1}, {"Unknown", CF_GAME, 999, 0, NULL, 0},
    };
    put(CF_MODS_PTR, 0x1000);
    put(CF_MODS_N, 0xffff0002);
    put(CF_DICT_PTR, 0x1040);
    put(CF_DICT_N, 1);
    put(0x1000, 0x1080);
    put(0x1008, 0x1100);
    put(0x1040, 123);
    put(0x1048, 0x1080);
    put(0x1108, 0x1110);
    assert(cf_mods_count(&m) == 2);
    uint64_t obj = 0;
    int32_t host = -1, index[4];
    put(0x1148, 1);
    assert(cf_host_find(&m, &host, &obj) == -1);
    put(0x1148, 0);
    assert(!cf_host_find(&m, &host, &obj) && host == 1 && obj == 0x1100);
    /* A fresh table with the same count may have a different host. */
    put(0x1008, 0x1080);
    writes = 0;
    assert(cf_host_set(&m, host, obj, &tint, 1) && !writes);
    put(0x1008, obj);
    put(0x1120, 1);
    writes = 0;
    assert(cf_host_set(&m, host, obj, &tint, 1) && !writes);
    put(0x1120, 0);
    writes = 0;
    assert(cf_host_set(&m, host, obj, &tint, CF_HOST_MAX + 1) && !writes);
    assert(cf_host_set(&m, 2, obj, &tint, 1) && !writes);
    assert(cf_host_set(&m, -1, obj, &tint, 1) && !writes);
    bad = 0x1008;
    assert(cf_host_set(&m, host, obj, &tint, 1) && !writes);
    bad = 0;
    assert(!cf_host_set(&m, host, obj, &tint, 1) && !memcmp(params, &tint, sizeof tint));
    assert(!cf_host_set(&m, host, obj, &tint, 1)); /* switch between two custom presets */
    assert(cf_resolve(&m, presets, 4, index, host) == 2);
    assert(index[0] == -1 && index[1] == 0 && index[2] == 1 && index[3] == -1);
    assert(cf_strength(presets, 4, 1, 0) == 8 && cf_strength(presets, 4, 2, 17) == 10);

    struct cf_state state = {CF_OFF, -1, -1};
    assert(cf_step(&m, &state, 0, 0.8f) == CF_EV_WROTE);
    state = (struct cf_state){CF_OFF, -1, -1};
    assert(!cf_adopt(&m, &state, -1) && state.mode == CF_OFF);
    assert(!cf_adopt(&m, &state, index[2]) && state.mode == CF_OFF);
    assert(cf_adopt(&m, &state, index[1]) && state.idx == 0 && state.mode == CF_APPLYING);
    assert(!cf_slot_wr(&m, 1, 1, 1.0f));
    writes = 0;
    assert(cf_step(&m, &state, 0, 0.8f) == CF_EV_YIELD && writes == 0);
    assert(cf_step(&m, &state, 0, 0.8f) == CF_EV_NONE && writes == 0);
    assert(!cf_slot_clear(&m));
    assert(cf_step(&m, &state, 0, 0.8f) == CF_EV_RESUME);
    /* A game effect may take the slot just as the player chooses the same preset. */
    assert(!cf_slot_wr(&m, 1, 1, 1.0f));
    writes = 0;
    assert(cf_step(&m, &state, 1, 0.5f) == CF_EV_YIELD && !writes);
    assert(cf_step(&m, &state, -1, 0) == CF_EV_NONE && !writes);
    assert(!cf_slot_clear(&m));
    assert(cf_step(&m, &state, 0, 0.8f) == CF_EV_WROTE);
    writes = 0;
    fail_write = 5; /* new index staged but strength write failed */
    assert(cf_step(&m, &state, 1, 0.5f) == CF_EV_ERR && !slot[8]);
    fail_write = 0;
    assert(cf_step(&m, &state, 1, 0.5f) == CF_EV_WROTE && state.idx == 1);
    assert(cf_step(&m, &state, -1, 0) == CF_EV_CLEARED);
    writes = 0;
    bad = CF_OV_STR;
    assert(cf_step(&m, &state, 0, 0.8f) == CF_EV_ERR && writes == 0);
    bad = CF_MODS_N;
    assert(cf_mods_count(&m) == -1 && cf_find(&m, 123, &host) == -1);

    struct cf_ui ui = {0};
    uint32_t p = 4, strength = 11;
    assert(!cf_ui_update(&ui, &p, &strength, 0, 4) && p == 0 && strength == 10);
    p = 1;
    assert(cf_ui_update(&ui, &p, &strength, 10, 4) == CF_UI_PRESET);
    assert(cf_ui_update(&ui, &p, &strength, 2010, 4) == CF_UI_SAVE);
    char cfg[256];
    assert(cf_cfg_format(cfg, sizeof cfg, 2, 7) > 0);
    assert(!cf_cfg_parse(cfg, &p, &strength) && p == 2 && strength == 7);
    puts("Colour filter table and menu tests passed");
    return 0;
}
