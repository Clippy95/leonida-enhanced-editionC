/* Jason's Look and Lucia's Look: the other person's own hair, beard and hair colour, the payload's side of asm/looks_hair.asm. Included by faces.h.
   A cut in a save is a piece number many people wear, so its record stays as it is. The hook gives the numbers of the drawing to Jason or Lucia
   alone, when the game dresses them. The save and the clothes keep their own piece numbers: with the row off the next load or change of clothes
   brings their own hair back. A cut also paints short hair on the skin; that picture goes with it. Who wears no beard piece gets none, there is
   nothing to draw it for; a shaven Jason may wear one that draws nothing, and then he gets it. */
#ifndef LEONIDA_LOOKS_HAIR_H
#define LEONIDA_LOOKS_HAIR_H

#define LH_BOX   0xE81E200u
#define LH_EACH  8                         /* slots for each of the two */
struct lh_slot { uint64_t hair[4], beard[4]; uint32_t colour, skin[2], none; };           /* model, picture, relief, material; on the skin: hair, beard */
struct lh_box { uint32_t sel[2], done, none; struct lh_slot slot[2 * LH_EACH]; };         /* asm/looks_hair.asm */
_Static_assert(sizeof(struct lh_slot) == 0x50 && offsetof(struct lh_box, slot) == 0x10 && sizeof(struct lh_box) == 0x510, "layout of asm/looks_hair.asm");
_Static_assert(FACE_N(JASON_SETS) - 1 <= LH_EACH && FACE_N(LUCIA_SETS) - 1 <= LH_EACH, "looks_hair.h: more faces than slots");

static char g_hair_why[96];                /* why the last hair_put could not */
static int hair_no(const char *why) { snprintf(g_hair_why, sizeof g_hair_why, "%s", why); return -1; }
static int hair_same(uint32_t at, const void *want, size_t n) {      /* written, and there. The look at the face before it takes a while: is the game still open? */
    static uint8_t back[sizeof(struct lh_box)];
    return !own_gone(g_pid) && !phys_rw(g_base + LH_BOX + at, (void *)want, n, 1) && !phys_rw(g_base + LH_BOX + at, back, n, 0) && !memcmp(back, want, n);
}
/* Gives this player the hair of this set (0 = his or her own): 1 = so it is, 0 = not yet, the own memory block is not in the game, -1 = not
   (g_hair_why). The slots never change while the hook can choose one: they are written before anybody is chosen, and that is one write. */
static int hair_put(int who, int set) {
    static struct lh_box b, w;
    uint32_t sel = set ? (uint32_t)(who * LH_EACH + set) : 0;
    if (!g_own || g_own_gone) return 0;
    int st = live_state(gLH, N_LINES(gLH));
    if (st < 0) return hair_no("another mod or another Leonida version changed that part of the game");
    if (phys_rw(g_base + LH_BOX, &b, sizeof b, 0)) return hair_no("its memory could not be read");
    if (set) {
        memset(&w, 0, sizeof w);
        for (int p = 0; p < FACE_PLAYERS; p++) for (int k = 1; k < FACES[p].sets; k++) {
            const uint64_t *v = FACES[p].set[k].v + FACE_HAIR;
            struct lh_slot *s = &w.slot[p * LH_EACH + k - 1];
            memcpy(s->hair, v, sizeof s->hair);
            memcpy(s->beard, v + 4, sizeof s->beard);
            s->colour = (uint32_t)v[8];
            s->skin[0] = (uint32_t)v[9];
            s->skin[1] = (uint32_t)v[10];
        }
        if (memcmp(b.slot, w.slot, sizeof w.slot)) {
            if ((b.sel[0] || b.sel[1]) && !hair_same(0, w.sel, sizeof w.sel)) return hair_no("its memory could not be written");
            b.sel[0] = b.sel[1] = 0;
            if (!hair_same(offsetof(struct lh_box, slot), w.slot, sizeof w.slot)) return hair_no("its memory could not be written");
        }
        if (!st && live_write(gLH, N_LINES(gLH), 1)) return hair_no("the game's code could not be changed");
    }
    if (b.sel[who] != sel && !hair_same(4 * (uint32_t)who, &sel, 4)) return hair_no("its memory could not be written");
    b.sel[who] = sel;
    if (st && !b.sel[0] && !b.sel[1] && !g_own_gone) live_write(gLH, N_LINES(gLH), 0);      /* no row needs it; not chosen it does nothing */
    return 1;
}
static uint32_t hair_done(void) { uint32_t n = 0; return g_own && !g_own_gone && !phys_rw(g_base + LH_BOX + offsetof(struct lh_box, done), &n, 4, 0) ? n : 0; }
#endif
