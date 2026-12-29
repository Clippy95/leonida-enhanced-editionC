/* The walk and the idle of the person that Jason's Look or Lucia's Look shows. Included by faces.h, the numbers are in walk_numbers.h, with a switch for each person and one line
   that takes all of it out. Data only, nothing in the save.
   The game has a list of motions, each names a set of clips and the clip in it. Written are the lead's everyday walk and idle; run, sprint, start, stop, stairs, aiming, crouch,
   stealth, injured and fighting are motions of their own and stay.
   When: for a motion that is used the game keeps a loading list. It is filled with the sets that stand there when somebody first asks for its clips, and stays filled until the end of
   a session (a load), or until nobody has used it for 10 seconds and it is thrown away. A set written meanwhile would be played while only the clips of the old one are known to be
   loaded. So nothing is written while there is a filled list for one of these motions, or one that is just being filled. Without one the game reads our numbers the next time and
   waits for those clips itself. That holds at the start of the game, before there is a lead, and during a load. It is looked at with every look at the face, and every 50 ms while
   there is no player.
   Passers-by without a walk or an idle of their own in some state (low stamina and a few without a name yet) take the lead's, and with them that of the look. */
#ifndef LEONIDA_LOOKS_WALK_H
#define LEONIDA_LOOKS_WALK_H
#include "walk_numbers.h"

static char g_walk_why[160];               /* why the last walk_put could not */
#define WALK_LATER (-3)                    /* the motions are in use */
#if LOOKS_WALK
enum { WALK_OWN, WALK_FOOT, WALK_MIX, WALK_SPOTS = 8, WALK_CHUNK = 256 };
static const struct walk { const char *name; int on; uint32_t of[2][2]; } WALKS[] = {      /* of: walk, idle; set, clip */
#define WALK_LINE(name, on, walk, walk_clip, idle, idle_clip) { name, on, { { walk, walk_clip }, { idle, idle_clip } } },
    WALK_JASON(WALK_LINE) WALK_LUCIA(WALK_LINE)
};
struct walk_spot { uint32_t collection, motion; int idle, where, foot; uint32_t own[2]; };
static const struct walk_spot JASON_WALK[] = { JASON_WALK_SPOTS }, LUCIA_WALK[] = { LUCIA_WALK_SPOTS };
static const struct { const struct walk_spot *spot; int n; } WALK_LEAD[FACE_PLAYERS] = { { JASON_WALK, FACE_N(JASON_WALK) }, { LUCIA_WALK, FACE_N(LUCIA_WALK) } };
_Static_assert(FACE_N(JASON_WALK) <= WALK_SPOTS && FACE_N(LUCIA_WALK) <= WALK_SPOTS, "looks_walk.h: more places than there is room for");
/* where the numbers are and what they are; the motions they belong to, and the small movements of an idle, which have loading lists of their own */
struct walk_seen { int n, motions; uint64_t at[2 * WALK_SPOTS], motion[WALK_SPOTS], moves[WALK_SPOTS], moves_end[WALK_SPOTS]; uint32_t now[2 * WALK_SPOTS]; };

__attribute__((format(printf, 1, 2))) static int walk_no(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vsnprintf(g_walk_why, sizeof g_walk_why, fmt, ap); va_end(ap);
    return -1;
}
/* The walk that comes with this set of numbers. NULL = the lead's own. */
static const struct walk *walk_of(int who, int set) {
    for (size_t i = 0; set && i < sizeof WALKS / sizeof *WALKS; i++) if (!strcmp(WALKS[i].name, FACES[who].set[set].name)) return WALKS[i].on ? &WALKS[i] : NULL;
    return NULL;
}
static uint32_t walk_number(int who, const struct walk *w, int i) {      /* set and clip of the places, one after the other */
    const struct walk_spot *p = &WALK_LEAD[who].spot[i / 2];
    return w && w->of[p->idle][0] ? w->of[p->idle][i % 2] : p->own[i % 2];
}
/* The entry of a key in one of the lists of the movement files: {u32 room, u32 count, pointer}, looked up as the game does. e = the entry's first 0x20 or 0x10 bytes */
static int walk_find(const uint8_t table[16], uint32_t key, void *e, size_t size) {
    struct { uint32_t room, used; uint64_t at; } t;
    uint32_t own;
    memcpy(&t, table, sizeof t);
    if (!t.room || t.room > 1u << 16 || t.room & (t.room - 1) || !body_ptr(t.at)) return -1;
    for (uint32_t k = 0; k < t.room && k < 256; k++) {
        if (phys_rw(t.at + (uint64_t)((key + k) & (t.room - 1)) * size, e, size, 0)) return -1;
        memcpy(&own, e, 4);
        if (own == key) return 0;
        if (!own) return -1;
    }
    return -1;
}
static int walk_look(int who, struct walk_seen *s) {
    static uint8_t m[0x90], feet[6 * 0x30];
    uint64_t object, list, at = 0, p, moves;
    uint8_t loaded = 0, table[16], c[0x20], e[0x10];
    s->n = s->motions = 0;
    if (face_ptr(g_base + WALK_MOTIONS, &object) || phys_rw(object + 0x88, &loaded, 1, 0) || !loaded || face_ptr(object + 0x10, &list) || phys_rw(list, table, sizeof table, 0))
        return walk_no("the game has not loaded its movement files yet");
    for (int i = 0; i < WALK_LEAD[who].n; i++) {
        const struct walk_spot *w = &WALK_LEAD[who].spot[i];
        const uint32_t name[2] = { w->motion, w->collection };
        uint32_t now[2];
        if (!i || w->motion != w[-1].motion || w->collection != w[-1].collection) {      /* the places of one motion follow each other */
            struct { uint64_t at; uint16_t n; } small = { 0 };
            if (walk_find(table, w->collection, c, sizeof c) || walk_find(c + 0x10, w->motion, e, sizeof e)) return walk_no("the motion %08X/%08X is not in the game's list", w->collection, w->motion);
            memcpy(&at, e + 8, 8);
            if (!body_ptr(at) || phys_rw(at, m, sizeof m, 0) || memcmp(m + 8, name, 8)) return walk_no("the motion %08X/%08X is not as it should be", w->collection, w->motion);
            memcpy(&p, m + 0x60, 8); memcpy(&moves, m + 0x88, 8);
            if ((p && (!body_ptr(p) || phys_rw(p, feet, sizeof feet, 0))) || (moves && (!body_ptr(moves) || phys_rw(moves, &small, 10, 0) || (small.n && !body_ptr(small.at)))))
                return walk_no("the motion %08X/%08X is not as it should be", w->collection, w->motion);
            s->motion[s->motions] = at; s->moves[s->motions] = small.at; s->moves_end[s->motions++] = small.at + 0x50u * small.n;
        }
        uint64_t spot = at + 0x58;
        if (w->where == WALK_OWN) memcpy(now, m + 0x58, 8);
        else if (!p) return walk_no("the motion %08X/%08X has no foot positions", w->collection, w->motion);
        else if (w->where == WALK_FOOT) { spot = p + 0x30u * (unsigned)w->foot + 4; memcpy(now, feet + 0x30 * w->foot + 4, 8); }
        else {                                               /* there the clip comes first */
            memcpy(&spot, feet + 0x30 * w->foot + 0x20, 8);
            if (!body_ptr(spot) || face_ptr(spot + 0x20, &spot) || phys_rw(spot += 8, now, 8, 0)) return walk_no("foot position %d of the motion %08X/%08X is not as it should be", w->foot, w->collection, w->motion);
        }
        const int swap = w->where == WALK_MIX;
        for (int k = 0; k < 2; k++) { s->at[s->n] = spot + 4u * (unsigned)(k ^ swap); s->now[s->n++] = now[k ^ swap]; }
    }
    /* each number has to be one of those we know for its place; a mix of two walks is mended */
    for (int i = 0; i < s->n; i++) {
        int k = 0;
        while (k < FACES[who].sets && s->now[i] != walk_number(who, walk_of(who, k), i)) k++;
        if (k == FACES[who].sets) return walk_no("number %d of %d is %08X, not %s's own and not ours: another mod or another version of the game", i, s->n, s->now[i], FACES[who].who);
    }
    return 0;
}
/* Is loading list number i filled, or can it be just now? It is empty when all of its parts are (their byte at +0x30, set behind the last read of a set, and "are the clips loaded"
   says no without it). Only two fill it: who asks for the clips at once, and has counted himself in before (8 counts at +8), and the game's upkeep, for the numbers in its own list.
   So empty, nobody counted in and not in that list: whoever fills it next reads what stands there then. 0 = empty, 1 = not, -1 = not known. */
static int walk_filled(uint64_t lists, uint32_t i) {
    static uint16_t busy[WALK_CHUNK];
    struct { uint64_t at; uint32_t size, n; } pool;
    struct { uint64_t kind; uint16_t users[8]; uint32_t most, n; uint64_t part; } l;
    struct { uint64_t at; uint16_t n; } work;
    uint64_t p, part[8];
    if (face_ptr(g_base + WALK_POOL, &p) || phys_rw(p, &pool, sizeof pool, 0) || !body_ptr(pool.at) || pool.size < sizeof l || pool.size > 0x1000 || i >= pool.n
        || phys_rw(pool.at + (uint64_t)i * pool.size, &l, sizeof l, 0) || !l.n || l.n > 8 || !body_ptr(l.part) || phys_rw(l.part, part, 8u * l.n, 0) || phys_rw(lists + 0x70, &work, 10, 0) || (work.n && !body_ptr(work.at)))
        return walk_no("a loading list of the game is not as it should be");
    for (int k = 0; k < 8; k++) if (l.users[k]) return 1;
    for (uint32_t k = 0; k < l.n; k++) {
        uint8_t filled = 1;
        if (!body_ptr(part[k]) || phys_rw(part[k] + 0x30, &filled, 1, 0)) return walk_no("a loading list of the game is not as it should be");
        if (filled) return 1;
    }
    for (uint32_t at = 0; at < work.n; at += WALK_CHUNK) {
        const uint32_t n = work.n - at < WALK_CHUNK ? work.n - at : WALK_CHUNK;
        if (phys_rw(work.at + 2 * at, busy, 2 * n, 0)) return walk_no("the game's loading lists could not be read");
        for (uint32_t k = 0; k < n; k++) if (busy[k] == i) return 1;
    }
    return 0;
}
/* Is there such a list for one of these motions? They all stand in one array: entries of 0x20 bytes that begin with the motion they are for, 0 = free.
   0 = none, 1 = yes, or the game is just making or deleting one, -1 = not known. */
static int walk_used(const struct walk_seen *s) {
    static uint64_t e[WALK_CHUNK][4];
    uint64_t lists;
    struct { uint32_t most, n; uint64_t at; uint32_t lock; } a;
    if (face_ptr(g_base + WALK_LISTS, &lists) || phys_rw(lists + 0x48, &a, 20, 0) || !a.n || a.n > 0xFFFE || !body_ptr(a.at)) return walk_no("the game's loading lists are not where they should be");
    if (a.lock & 0x1000000) return 1;
    for (uint32_t i = 0; i < a.n; i += WALK_CHUNK) {
        const uint32_t n = a.n - i < WALK_CHUNK ? a.n - i : WALK_CHUNK;
        if (phys_rw(a.at + (uint64_t)i * sizeof *e, e, n * sizeof *e, 0)) return walk_no("the game's loading lists could not be read");
        for (uint32_t k = 0; k < n; k++) for (int m = 0; e[k][0] && m < s->motions; m++) if (e[k][0] == s->motion[m] || (e[k][0] >= s->moves[m] && e[k][0] < s->moves_end[m])) {
            const int r = walk_filled(lists, i + k);
            if (r) return r;
            break;
        }
    }
    return 0;
}
/* Gives Jason or Lucia the walk of this set: 0 = it is there already, 1 = written, WALK_LATER = not while it is in use, -1 = not (g_walk_why), FACE_REFUSED = not this time. As body_put. */
static int walk_put(int who, int set) {
    const struct walk *w = walk_of(who, set);
    static struct walk_seen s;
    int r = 0, k = 0, wrote = 0;
    if (own_gone(g_pid)) { walk_no("the game has closed"); return FACE_REFUSED; }
    if (walk_look(who, &s)) return -1;
    while (k < s.n && s.now[k] == walk_number(who, w, k)) k++;
    if (k == s.n) return 0;
    if (!(r = walk_used(&s))) {
        if (game_stop()) { walk_no("the game could not be stopped for the write"); return FACE_REFUSED; }
        if (!(r = walk_look(who, &s))) r = walk_used(&s);
        for (k = 0; !r && k < s.n; k++) {
            const uint32_t want = walk_number(who, w, k);
            if (s.now[k] == want) continue;
            if (face_gone(wrote)) { walk_no("the game has closed"); r = FACE_REFUSED; break; }
            if (body_write(s.at[k], want)) { walk_no("number %d of %d could not be written", k, s.n); r = FACE_REFUSED; }
            else wrote++;
        }
        if (r == FACE_REFUSED && !own_gone(g_pid)) for (int bad = 0; k-- && !face_gone(k);) {      /* back, the last one first, with the one that was refused */
            uint32_t is;
            if (s.now[k] == walk_number(who, w, k) || !body_write(s.at[k], s.now[k]) || (!phys_rw(s.at[k], &is, 4, 0) && is == s.now[k])) continue;      /* or it never got there */
            if (!bad++) lg("%s's walk: number %d of %d NOT put back", FACES[who].who, k, s.n);
        }
        game_cont();
    }
    if (r > 0) { walk_no("the game holds the clips of the one now until a load"); return WALK_LATER; }
    if (r) return r;
    lg("%s: walk of %s, %d numbers written", FACES[who].who, w ? w->name : FACES[who].who, wrote);
    return 1;
}
#else
static const void *walk_of(int who, int set) { (void)who; (void)set; return NULL; }
static int walk_put(int who, int set) { (void)who; (void)set; return 0; }
#endif
#endif
