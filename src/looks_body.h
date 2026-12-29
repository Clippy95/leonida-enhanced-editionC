/* The body of the person that Jason's Look or Lucia's Look shows: build, muscles on the skin and height. Included by faces.h, the numbers are in
   body_numbers.h, with a switch for the build and one for the height of each person. Data only, nothing in the save.
   All these people have one body model; fat and thin ones differ by sliders. The training of Jason and Lucia puts one of 9 or 12 pieces on them that draws nothing and
   says two names: a ready set of sliders (a preset), and a set of muscle pictures for the skin. While a look is on all these pieces say the same: one
   preset that only the lead has, with the sliders of the look's person in it, and no muscle pictures, as everybody else has. For Jason the relief below
   them becomes that man's too. The pieces, the training and its levels stay as they are.
   A preset has each value twice: in a list of sliders, and in one of bones, where a slider has one name for more and another one for less.
   The height is a number in the lead's own sets of clothes, which wins over the one of the person.
   Four of the pieces are worn by other persons too, who have the look's body while it is on: AC77002E (FA341614, 042B63DD), 154286CD (16BE7F95), 01B58F25
   (Liquid Wilson) and for Lucia 29A6278B (E4C558F1). Without these four the look had no body at that level of the training.
   As in faces.h: read when the game builds somebody, and nothing is written unless every number is known. */
#ifndef LEONIDA_LOOKS_BODY_H
#define LEONIDA_LOOKS_BODY_H
#include "body_numbers.h"

#define BODY_ONE(...) + 1
enum { BODY_BY = 0 BODY_SLIDERS(BODY_ONE), BODY_SLOTS = 27, BODY_STATES = 12, BODY_SETS = 16, BODY_RELIEFS = 3, BODY_NUMBERS = 4 * BODY_SLOTS + BODY_SETS + 4 * BODY_RELIEFS + 2 * BODY_STATES };
static const struct { uint32_t name, bone[2]; } BODY_SLIDER[BODY_BY] = {      /* bone: for more, for less */
#define BODY_SLIDER_LINE(name, more, less) { name, { more, less } },
    BODY_SLIDERS(BODY_SLIDER_LINE)
};
static const struct body { const char *name; uint8_t build, tall; uint16_t height; uint64_t relief[4]; int8_t by[BODY_BY]; } BODIES[] = {
#define BODY_LINE(...) BODY_FIELDS(__VA_ARGS__)
#define BODY_FIELDS(name, build, tall, height, upper, upper_material, lower, lower_material, ...) { name, build, tall, height, { upper, upper_material, lower, lower_material }, { __VA_ARGS__ } },
    BODY_JASON(BODY_LINE) BODY_LUCIA(BODY_LINE)
};
static const struct body_lead {
    uint32_t preset; uint8_t slots, states, sets; uint16_t height;
    uint32_t state[BODY_STATES][3];                          /* the piece, its own preset, its own muscle pictures */
    struct { uint8_t slider; int8_t by; } slot[BODY_SLOTS];
    struct { uint8_t slider, less; } bone[BODY_SLOTS];
    uint32_t set[BODY_SETS];
} BODY_LEAD[FACE_PLAYERS] = {
    { JASON_PRESET, JASON_COUNTS, JASON_SETS_HEIGHT, { JASON_STATES }, { JASON_SLIDERS }, { JASON_BONES }, { JASON_HEIGHT_SETS } },
    { LUCIA_PRESET, LUCIA_COUNTS, LUCIA_SETS_HEIGHT, { LUCIA_STATES }, { LUCIA_SLIDERS }, { LUCIA_BONES }, { LUCIA_HEIGHT_SETS } },
};
/* relief and material of Jason's upper body, lower body and hands: his own, and for the hands the plain ones instead, no man has others */
static const struct { uint32_t piece; uint64_t own[2], plain[2]; } BODY_RELIEF[BODY_RELIEFS] = {
    { 0xB9BAB173u, { 0x88A88606C04F6280ull, 0x69BBB9961B04B406ull }, { 0 } },
    { 0x25789079u, { 0xB8AEE022A6131F2Dull, 0x7EFDC5E403360931ull }, { 0 } },
    { 0x6F26D753u, { 0x6C7640AF8A859A85ull, 0x24B895B455395F0Bull }, { 0xE0E63C7CD3E74D27ull, 0x538AD83EE2323D04ull } },
};
#define BODY_PRESET_KEY   0x36313CC7u      /* the two entries of a training piece */
#define BODY_MUSCLES_KEY  0xFB2426FCu
#define BODY_SPACE        0x833288FBu      /* the kind of a slider of the body, and of a bone's value that is a plain number */
#define BODY_PLAIN_NUMBER 0x1856A200u
static char g_body_why[160];               /* why the last body_put could not */

__attribute__((format(printf, 1, 2))) static int body_no(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vsnprintf(g_body_why, sizeof g_body_why, fmt, ap); va_end(ap);
    return -1;
}
/* The body that comes with this set of numbers. NULL = the lead's own. */
static const struct body *body_of(int who, int set) {
    for (size_t i = 0; set && i < sizeof BODIES / sizeof *BODIES; i++) if (!strcmp(BODIES[i].name, FACES[who].set[set].name)) return BODIES[i].build || BODIES[i].tall ? &BODIES[i] : NULL;
    return NULL;
}
static uint32_t body_float(int n, int of) { float f = (float)n / (float)of; uint32_t v; memcpy(&v, &f, 4); return v; }
/* All numbers as they are with this body, in the order they are written when it goes in: first the preset, which nobody has on yet but at one level of the training. Out: from the end. */
static int body_image(int who, const struct body *b, uint32_t *v) {
    const struct body_lead *l = &BODY_LEAD[who];
    const int height = b && b->tall ? b->height : l->height;
    uint8_t slider[BODY_SLOTS];
    int n = 0, more = 0;
    if (b && !b->build) b = NULL;
    for (int i = 0; i < l->slots; i++) slider[i] = l->slot[i].slider;
    for (int i = 0; b && i < l->slots; i++) {                /* a slider the preset has no place for takes that of one that is 0 */
        if (b->by[slider[i]]) continue;
        for (int k = 0; more < BODY_BY && k < l->slots; ) if (!b->by[more] || l->slot[k].slider == more) { more++; k = 0; } else k++;
        if (more < BODY_BY) slider[i] = (uint8_t)more++;
    }
    for (int i = 0; i < l->slots; i++) { v[n++] = BODY_SLIDER[slider[i]].name; v[n++] = body_float(b ? b->by[slider[i]] : l->slot[i].by, 100); }
    for (int i = 0; i < l->slots; i++) {
        int by = 0, less = b ? b->by[slider[i]] < 0 : l->bone[i].less, k = b ? slider[i] : l->bone[i].slider;
        if (b) by = b->by[k];
        else for (int j = 0; j < l->slots; j++) if (l->slot[j].slider == k) by = l->slot[j].by;
        v[n++] = BODY_SLIDER[k].bone[less]; v[n++] = body_float(abs(by), 100);
    }
    for (int i = 0; i < l->sets; i++) v[n++] = body_float(height, 1000);
    for (int i = 0; who == FACE_OF_JASON && i < BODY_RELIEFS; i++) {
        memcpy(&v[n], !b ? BODY_RELIEF[i].own : i < 2 ? &b->relief[2 * i] : BODY_RELIEF[i].plain, 16);
        n += 4;
    }
    for (int i = 0; i < l->states; i++) { v[n++] = b ? l->preset : l->state[i][1]; v[n++] = b ? 0 : l->state[i][2]; }
    return n;
}
struct body_seen { int n; uint64_t at[BODY_NUMBERS]; uint32_t now[BODY_NUMBERS]; };
static void body_saw(struct body_seen *s, uint64_t at, const void *now) { s->at[s->n] = at; memcpy(&s->now[s->n++], now, 4); }
static int body_ptr(uint64_t p) { return p >= 0x10000 && !(p >> 47) && !(p & 3); }      /* as face_ptr, of one already read */
/* A preset in the game's table, as the game looks it up: groups of 16 with a mark for each. 0 = not in it. */
static uint64_t body_preset(uint32_t number) {
    struct { uint32_t groups, pad; uint64_t at; } h;
    uint64_t head;
    uint8_t mark[16];
    if (face_ptr(g_base + BODY_PRESETS, &head) || phys_rw(head, &h, sizeof h, 0) || !h.groups || h.groups > 1u << 16 || h.groups & (h.groups - 1) || !body_ptr(h.at)) return 0;
    for (uint32_t k = 0, g = number >> 7; k < h.groups && k < 64; k++, g++) {
        uint64_t at = h.at + (uint64_t)(g & (h.groups - 1)) * 0x310;
        int last = 0;
        if (phys_rw(at, mark, sizeof mark, 0)) return 0;
        for (uint32_t i = 0, own = 0; i < 16; i++) {
            if (mark[i] == (number & 0x7F) && !phys_rw(at + 0x10 + 0x30 * i, &own, 4, 0) && own == number) return at + 0x10 + 0x30 * i;
            last |= mark[i] >> 7;
        }
        if (last) return 0;
    }
    return 0;
}
static int body_look_preset(const struct body_lead *l, struct body_seen *s) {
    static struct { uint32_t head[2], kind, name, value, tail; } slider[BODY_SLOTS];
    static struct { uint32_t name, kind, pad[2], value[4]; } bone[BODY_SLOTS];
    _Static_assert(sizeof *slider == 0x18 && sizeof *bone == 0x20, "a slider and a bone in the game's file");
    struct { uint32_t number, pad, ident, pad2, pad3, sliders; uint64_t slider; uint32_t pad4, bones; uint64_t bone; } p;
    _Static_assert(sizeof p == 0x30, "a preset in the game's table");
    uint64_t item = body_preset(l->preset), at[BODY_SLOTS];
    if (!item) return body_no("the body preset %08X is not in the game's list", l->preset);
    if (phys_rw(item, &p, sizeof p, 0) || p.ident != l->preset || p.sliders != l->slots || p.bones != l->slots || !body_ptr(p.slider) || !body_ptr(p.bone) || phys_rw(p.slider, at, 8u * l->slots, 0) || phys_rw(p.bone, bone, 0x20u * l->slots, 0))
        return body_no("the body preset %08X is not as it should be", l->preset);
    for (int i = 0, n; i < l->slots; i += n) {               /* they lie one behind the other in the game's file: one read */
        for (n = 1; i + n < l->slots && at[i + n] == at[i] + 0x18u * (unsigned)n;) n++;
        if (!body_ptr(at[i]) || phys_rw(at[i], &slider[i], 0x18u * (unsigned)n, 0)) return body_no("slider %d of the body preset %08X could not be read", i, l->preset);
    }
    for (int i = 0; i < l->slots; i++) {
        if (slider[i].kind != BODY_SPACE || bone[i].kind != BODY_PLAIN_NUMBER) return body_no("place %d of the body preset %08X is not one of a body", i, l->preset);
        body_saw(s, at[i] + 0xC, &slider[i].name); body_saw(s, at[i] + 0x10, &slider[i].value);
    }
    for (int i = 0; i < l->slots; i++) { body_saw(s, p.bone + 0x20u * (unsigned)i, &bone[i].name); body_saw(s, p.bone + 0x20u * (unsigned)i + 0x10, &bone[i].value[0]); }
    return 0;
}
/* The one value of each of the two entries of a training piece */
static int body_look_state(uint64_t record, struct body_seen *s) {
    static struct { uint32_t key, pad, n, pad2; uint64_t at; } e[64];
    struct { uint64_t at; uint16_t n; } t;
    _Static_assert(sizeof *e == 0x18, "an entry of a record");
    const uint32_t key[2] = { BODY_PRESET_KEY, BODY_MUSCLES_KEY };
    if (phys_rw(record + 0x30, &t, 10, 0) || !t.n || t.n > 64 || !body_ptr(t.at) || phys_rw(t.at, e, t.n * sizeof *e, 0)) return -1;
    for (int k = 0; k < 2; k++) {
        uint32_t now;
        int i = 0;
        while (i < t.n && e[i].key != key[k]) i++;
        if (i == t.n || e[i].n != 1 || !body_ptr(e[i].at) || phys_rw(e[i].at, &now, 4, 0)) return -1;
        body_saw(s, e[i].at, &now);
    }
    return 0;
}
/* Where all numbers are and what they are now. The addresses are looked up at every call, as in face_look. */
static int body_look(int who, struct body_seen *s) {
    const struct body_lead *l = &BODY_LEAD[who];
    uint64_t lists, list = 0, record[BODY_STATES] = { 0 }, at;
    uint32_t n = 0, now;
    s->n = 0;
    if (phys_rw(g_base + FACE_LISTS - 4, &n, 4, 0) || !n || n > 16 || face_ptr(g_base + FACE_LISTS, &lists)) return body_no("the game has no piece list yet");
    for (uint32_t i = 0; i < n && !record[0]; i++) record[0] = face_record(list = lists + i * 0x30, l->state[0][0], 0x58);
    for (int i = 0; i < l->states; i++) if (!record[i] && !(record[i] = face_record(list, l->state[i][0], 0x58))) return body_no("the training piece %08X is not in the game's list", l->state[i][0]);
    if (body_look_preset(l, s)) return -1;
    if (face_ptr(g_base + BODY_CLOTHES, &lists)) return body_no("the game has no list of sets of clothes yet");
    for (int i = 0; i < l->sets; i++) {                      /* three lists like those of the pieces */
        at = 0;
        for (int k = 0; !at && k < 3; k++) at = face_record(lists + 0x30u * (unsigned)k, l->set[i], 0x50);
        if (!at || phys_rw(at += 0x4C, &now, 4, 0)) return body_no("the set of clothes %08X is not in the game's list", l->set[i]);
        body_saw(s, at, &now);
    }
    for (int i = 0; who == FACE_OF_JASON && i < BODY_RELIEFS; i++) {
        struct { uint32_t states, pad; uint64_t at; } r;
        uint32_t v[4];
        if (!(at = face_record(list, BODY_RELIEF[i].piece, 0x58)) || phys_rw(at + 0xC, &r.states, 4, 0) || r.states != 1 || face_ptr(at + 0x10, &r.at) || phys_rw(r.at + 0x18, v, 16, 0))
            return body_no("the relief of piece %08X is not where it should be", BODY_RELIEF[i].piece);
        for (uint32_t k = 0; k < 4; k++) body_saw(s, r.at + 0x18 + 4 * k, &v[k]);
    }
    for (int i = 0; i < l->states; i++) if (body_look_state(record[i], s)) return body_no("the training piece %08X is not as it should be", l->state[i][0]);
    /* each number has to be one of those we know for its place; a mix of two bodies is mended */
    static uint32_t v[BODY_NUMBERS];
    static uint8_t known[BODY_NUMBERS];
    memset(known, 0, sizeof known);
    for (int k = 0; k < FACES[who].sets; k++) { body_image(who, body_of(who, k), v); for (int i = 0; i < s->n; i++) known[i] |= s->now[i] == v[i]; }
    for (int i = 0; i < s->n; i++) if (!known[i]) return body_no("number %d of %d is %08X, not %s's own and not ours: another mod or another version of the game", i, s->n, s->now[i], FACES[who].who);
    return 0;
}
static int body_write(uint64_t at, uint32_t v) {             /* 4 bytes, aligned: there or not, never half */
    uint32_t back = ~v;
    return phys_rw(at, &v, 4, 1) || phys_rw(at, &back, 4, 0) || back != v ? -1 : 0;
}
/* Gives Jason or Lucia the body of this set: 0 = it is there already, 1 = written, -1 = not (g_body_why), FACE_REFUSED = not this time. As face_put. */
static int body_put(int who, int set) {
    const struct body *b = body_of(who, set);
    static uint32_t want[BODY_NUMBERS];
    static struct body_seen s;
    int r, k = 0, wrote = 0;
    if (own_gone(g_pid)) { body_no("the game has closed"); return FACE_REFUSED; }      /* the look at the face before it takes a while */
    if (body_look(who, &s)) return -1;
    body_image(who, b, want);
    if (!memcmp(s.now, want, 4u * (unsigned)s.n)) return 0;
    if (game_stop()) { body_no("the game could not be stopped for the write"); return FACE_REFUSED; }
    r = body_look(who, &s);
    for (; !r && k < s.n; k++) {
        int i = b ? k : s.n - 1 - k;
        if (s.now[i] == want[i]) continue;
        if (face_gone(wrote)) { body_no("the game has closed"); r = FACE_REFUSED; break; }
        if (body_write(s.at[i], want[i])) { body_no("number %d of %d could not be written", i, s.n); r = FACE_REFUSED; }
        else wrote++;
    }
    if (r == FACE_REFUSED && !own_gone(g_pid)) for (int bad = 0; k-- && !face_gone(k);) {      /* back, the last one first, with the one that was refused */
        int i = b ? k : s.n - 1 - k;
        uint32_t is;
        if (s.now[i] == want[i] || !body_write(s.at[i], s.now[i]) || (!phys_rw(s.at[i], &is, 4, 0) && is == s.now[i])) continue;      /* or it never got there */
        if (!bad++) lg("%s's body: number %d of %d NOT put back", FACES[who].who, i, s.n);
    }
    game_cont();
    if (r) return r;
    lg("%s: body of %s, %d numbers written%s", FACES[who].who, b ? b->name : FACES[who].who, wrote, g_play_s ? FACE_WHEN : "");
    return 1;
}
#endif
