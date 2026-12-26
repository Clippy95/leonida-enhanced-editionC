/* A closed sky for the Weather row's storms. The sky of a weather type is a cloud record (struct rf_type, cloud), and that names two pictures,
   CloudMapA and CloudMapB: a map of the clouds, 50 km wide, that moves with the wind. The game's cloud code looks both up by name in every
   frame, for the weather that is there and for the one it changes to (0x247F4B5, in 01.003.001 0x1EE2935). The maps of the game's rain and
   storms have open sky over a third of the land, only the hurricane's covers nearly all of it. So while the row holds such a weather its type
   points to a copy of its own record that names the hurricane's map: light, wind and sea stay its own. A type can get the rain of Rain
   too (its precipitation look). The copies lie in the own block with what the type had before, so a payload started again puts
   it back as well. The game's records are not changed, and only the types the row holds point to a copy.
   Included by weather_runtime.h; world_rows.h says when. Tested in tests/test_world_rows.c and tests/test_weather.c. */
#ifndef LEONIDA_STORM_SKY_H
#define LEONIDA_STORM_SKY_H

#define SK_BOX   0xE81B400u         /* struct sk_slot[SK_N] */
#define SK_N     2                  /* a storm can change to another one: both are in the sky then */
#define SK_MAPS  0x154u             /* CloudMapA and CloudMapB in a record, u32 names */
static const uint32_t SK_MAP[2] = { 0x3A07EB48, 0xC7B2069E };       /* cloudMap_4_HurricaneClouds_A, _B */
#define SK_HURRICANE 0x03653F47u    /* am_hurricane: its record has to name them, or the records are not what we know */
#define SK_RAINS     0x2F55E2BEu    /* am_rain */
enum { SK_SKY = 1, SK_RAIN = 2 };
struct sk_slot { uint8_t sky[0x170]; uint64_t cloud; uint32_t type, rain; };   /* the type's own record and rain; its number + 1, 0 = free */
_Static_assert(sizeof(struct sk_slot) == 0x180, "its place in the own block");
struct sk_table { uint32_t nt, nc; uint64_t types, clouds; };

static uint64_t sk_at(int k) { return g_base + SK_BOX + (uint64_t)k * sizeof(struct sk_slot); }
static int sk_table(struct sk_table *t) {
    return cf_prd(NULL, g_base + WX_TYPES, t, 8) || cf_prd(NULL, g_base + WX_TYPES + 0x38, &t->types, 8) ||
           cf_prd(NULL, g_base + WX_TYPES + 0x18, &t->clouds, 8) || !t->nt || t->nt > 512 || !t->nc || t->nc > 64 || !t->types || !t->clouds ? -1 : 0;
}
static int sk_record(const struct sk_table *t, uint64_t p) { return p >= t->clouds && p - t->clouds < t->nc * 0x170ull && !((p - t->clouds) % 0x170); }
/* What slot k holds, without the copy: 1 = in use, 0 = free, -1 = unreadable. */
static int sk_slot(int k, struct sk_slot *s) {
    return cf_prd(NULL, sk_at(k) + offsetof(struct sk_slot, cloud), &s->cloud, 16) ? -1 : s->type != 0;
}
/* The type as the game made it, for Rain Fix. */
static void sk_own(struct rf_type *t, uint32_t n) {
    for (int k = 0; k < SK_N; k++) {
        struct sk_slot s;
        if (sk_slot(k, &s) != 1 || s.type > n || t[s.type - 1].cloud != sk_at(k)) continue;
        t[s.type - 1].cloud = s.cloud;
        if (s.rain) t[s.type - 1].modifier = s.rain;
    }
}
/* 1 = the type has a closed sky. */
static int sk_has(int type) {
    struct sk_table t;
    uint64_t p = 0;
    if (type < 0 || sk_table(&t) || (uint32_t)type >= t.nt || cf_prd(NULL, t.types + (uint32_t)type * sizeof(struct rf_type) + 0x28, &p, 8)) return 0;
    for (int k = 0; k < SK_N; k++) if (p == sk_at(k)) return 1;
    return 0;
}
/* The slot's type gets its own sky and rain back. A table the game made anew has them already. 0 = done. */
static int sk_off(int k) {
    struct sk_table t;
    struct sk_slot s;
    struct rf_type e;
    uint32_t none = 0;
    int r = sk_slot(k, &s);
    if (r < 1) return r;
    if (sk_table(&t)) return -1;
    if (s.type <= t.nt) {
        uint64_t at = t.types + (s.type - 1) * sizeof e;
        if (cf_prd(NULL, at, &e, sizeof e)) return -1;
        if (e.cloud == sk_at(k)) {
            if (!sk_record(&t, s.cloud)) return -1;
            if (s.rain && cf_pwr(NULL, at + offsetof(struct rf_type, modifier), &s.rain, 4)) return -1;
            if (cf_pwr(NULL, at + offsetof(struct rf_type, cloud), &s.cloud, 8)) return -1;
        }
    }
    return cf_pwr(NULL, sk_at(k) + offsetof(struct sk_slot, type), &none, 4);
}
/* The type gets a closed sky, and with SK_RAIN the rain of Rain. 1 = it has, 0 = not now, -1 = the game's records are not the ones we know. */
static int sk_on(int type, int what) {
    static struct rf_type all[512];
    struct sk_table t;
    struct sk_slot s, is;
    int to = -1;
    if (sk_has(type)) return 1;
    if (sk_table(&t) || (uint32_t)type >= t.nt || cf_prd(NULL, t.types, all, t.nt * sizeof *all)) return 0;
    for (int k = 0; k < SK_N; k++) {                    /* its own slot from before a load, or a free one */
        int r = sk_slot(k, &is);
        if (r < 0) return 0;
        if (!r && to < 0) to = k;
        if (r && is.type == (uint32_t)type + 1) { to = k; break; }
    }
    if (to < 0) return 0;
    const struct rf_type *e = &all[type];
    uint32_t map[2] = {0}, rain = 0;
    for (uint32_t i = 0; i < t.nt; i++) {
        if (all[i].name == SK_HURRICANE && (!sk_record(&t, all[i].cloud) || cf_prd(NULL, all[i].cloud + SK_MAPS, map, sizeof map))) return -1;
        if (all[i].name == SK_RAINS) rain = all[i].modifier;
    }
    if (memcmp(map, SK_MAP, sizeof map) || !sk_record(&t, e->cloud) || !rain) return -1;
    if (cf_prd(NULL, e->cloud, s.sky, sizeof s.sky)) return 0;
    memcpy(s.sky + SK_MAPS, SK_MAP, sizeof SK_MAP);
    s.cloud = e->cloud;
    s.type = (uint32_t)type + 1;
    s.rain = what & SK_RAIN ? e->modifier : 0;
    if (cf_pwr(NULL, sk_at(to), &s, sizeof s) || cf_prd(NULL, sk_at(to), &is, sizeof is) || memcmp(&s, &is, sizeof s)) return 0;
    uint64_t at = t.types + (uint32_t)type * sizeof *e, ours = sk_at(to);      /* the copy is whole: now the type points to it */
    struct rf_type now;
    if (cf_prd(NULL, at, &now, sizeof now) || memcmp(&now, e, sizeof now)) return 0;
    if (cf_pwr(NULL, at + offsetof(struct rf_type, cloud), &ours, 8)) return 0;
    if (s.rain) cf_pwr(NULL, at + offsetof(struct rf_type, modifier), &rain, 4);
    return 1;
}
#endif
