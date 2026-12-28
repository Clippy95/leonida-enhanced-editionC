/* The pictures beside rows of ours in Settings: what the chosen setting looks like (row_pics.h has them). The menu's place for a picture beside a row is
   the game's own; it asks the row for a picture's name, and the row gives a name of ours (asm/row_field.asm, port/tabrows.py PICTURES). asm/row_pic.asm
   hands over our texture for that name. One texture for each row, made by own_pic.h the first time the game asks that row; until then the menu is told
   that the picture is still loading. Another setting: its pixels are written into the same texture, which nobody but us writes or frees.
   Whatever fails, the row is as it was without a picture, and the log says why, once. rowpic_tick is called every 50 ms.
   Included by vipatch.c after the radio, which has own_pic.h; tested in tests/test_rowpic.c.
   One more row: its key in tabrows.py PICTURES, its line in RP_ROWS, its pictures in rowpics/ (0.jpg and 1.jpg for a row that is on or off). */
#ifndef LEONIDA_ROWPIC_H
#define LEONIDA_ROWPIC_H
#include "data_rowpic.h"
#include "row_pics.h"

static const struct { uint32_t val; const char *name; } RP_ROWS[] = {   /* in the order of tabrows.py PICTURES */
    { OWNTOG_VAL_15, "Color Filter" }, { OWNTOG_VAL_48, "Jason's Look" }, { OWNTOG_VAL_57, "Lucia's Look" },
};
enum { RP_N = sizeof RP_ROWS / sizeof RP_ROWS[0], RP_BYTES = RP_W * RP_H * 4, RP_PIECE = RP_W * 4 * IC_ROWS, RP_TRIES = 5 };
_Static_assert(PIC_ROWS + (int)RP_N <= PIC_N && RP_BYTES % RP_PIECE == 0, "own_pic.h PIC_N, whole pieces");
enum { RP_NONE, RP_LOADS, RP_READY };              /* bp_shown.on, for asm/row_pic.asm: no picture; it is being made; it can be shown */
#define RP_NAME "Pictures in Settings"
static struct {                                    /* the game this belongs to */
    pid_t pid; int in;                             /* in: 1 = our code is in, -1 = not possible (told) */
    struct { int64_t next; int tries, shows, bare; const char *off; } of[RP_N];   /* shows: setting + 1 whose pixels are in; bare: told that a setting has no picture */
} g_rp;
static uint8_t g_rp_px[RP_BYTES];

static int rp_on(int i, uint32_t on) { return BP_PUT_OF(PIC_ROWS + i, on, on); }
static void rp_off(int i, const char *why) {       /* for the rest of this game */
    rp_on(i, RP_NONE);
    g_rp.of[i].off = why;
    lg("%s: none at %s: %s", RP_NAME, RP_ROWS[i].name, why);
}
/* not this time: again in a second, around a rest the game's memory reads wrong for a moment. After five in a row no more */
static void rp_later(int i, const char *why) {
    g_rp.of[i].next = now_ms() + 1000;
    if (++g_rp.of[i].tries == RP_TRIES) rp_off(i, why);
}
static int rp_in(void) {
    const char *why = pic_code();
    int was = why ? 0 : live_state(gRP, N_LINES(gRP));
    if (!why) why = was < 0 ? "other code is in the menu's way to its pictures, another mod's or another Leonida build's" : !was && live_write(gRP, N_LINES(gRP), 1) ? "their code could not be written" : NULL;
    if (own_gone(g_pid)) return 0;
    g_rp.in = why ? -1 : 1;
    if (why) { lg("%s: none: %s", RP_NAME, why); check_value(RP_NAME, CHECK_WRONG, "none: %s", why); return 0; }
    lg("%s: their code is %s", RP_NAME, was ? "still in" : "in");
    return 1;
}
/* The pixels of a setting into g_rp_px; nothing to see for one without a picture */
static void rp_pixels(int i, uint32_t setting) {
    if (row_pic((uint32_t)i, setting, g_rp_px)) return;
    memset(g_rp_px, 0, sizeof g_rp_px);
    if (!g_rp.of[i].bare++) lg("%s: %s has none for %u", RP_NAME, RP_ROWS[i].name, setting);
}
/* Where the game keeps the pixels of row i's texture, 0 = not known. The first time only if it is a plain copy of our image, row behind row */
static uint64_t rp_memory(const struct bp_shown *t, int i) {
    static uint8_t a[RP_W * 4], b[RP_W * 4];
    struct { uint32_t w, h; uint64_t pitch, size, data; } d;
    uint16_t owners; uint64_t mem, plane;
    if (ic_check_tex_of(RP_ROWS[i].name, t->image, t->ui, RP_W, RP_H) != t->texture || rc_rd(t->texture + 0x46, &owners, 2) || owners < 2 ||
        rc_rd(t->texture + 0x18, &mem, 8) || mem < 0x100000000ull || mem & 0xFF) return 0;
    if (t->game[0]) return t->game[0] == mem ? mem : 0;
    if (rc_rd(t->image + 0x38, &plane, 8) || !plane || rc_rd(plane, &d, sizeof d) || !d.data || d.w != RP_W || d.h != RP_H) return 0;
    for (int y = 0; y < RP_H; y++)
        if ((!(y % IC_ROWS) && own_gone(g_pid)) || rc_rd(d.data + (uint64_t)y * d.pitch, a, sizeof a) || rc_rd(mem + (uint64_t)y * sizeof b, b, sizeof b) || memcmp(a, b, sizeof a)) return 0;
    return BP_PUT_OF(PIC_ROWS + i, game[0], mem) ? 0 : mem;
}
/* g_rp_px into the texture's memory, asking for the closing game before each piece (ic_fill_with). 0 = all of it is in */
static int rp_write(uint64_t mem) {
    for (uint32_t at = 0; at < RP_BYTES; at += RP_PIECE)
        if (own_gone(g_pid) || phys_rw(mem + at, g_rp_px + at, RP_PIECE, 1)) return -1;   /* a page each: not kernel_proc_copyin (ic_fill_with) */
    return 0;
}
static void rowpic_tick(void) {
    static struct bp_state s;
    uint32_t v; int asked = 0, ready = 0, off = 0; uint32_t handed = 0, refused = 0;
    if (g_rp.pid != g_pid) { memset(&g_rp, 0, sizeof g_rp); g_rp.pid = g_pid; }
    if (g_rp.in < 0 || !g_own || !g_tab_ready || g_only_tab || (!g_rp.in && !rp_in()) || bp_rd(g_base + BP_S, &s, sizeof s)) return;
    for (int i = 0; i < RP_N; i++) {
        const struct bp_shown *t = &s.item[PIC_ROWS + i];
        asked += t->asked != 0; ready += t->on == RP_READY; off += g_rp.of[i].off != NULL; handed += t->handed; refused += t->refused;
        if (own_gone(g_pid)) return;
        if (g_rp.of[i].off) continue;
        if (t->refused) { rp_off(i, "OUR TEXTURE IS GONE"); continue; }
        if (t->on == RP_NONE) { rp_on(i, RP_LOADS); continue; }
        if (!t->asked || now_ms() < g_rp.of[i].next || phys_rw(g_base + RP_ROWS[i].val, &v, 4, 0)) continue;
        if (!t->texture) {                         /* one after another. Its first pixels are only there for rp_memory to compare; the right ones go in before it is shown */
            if (!g_pic.step || g_pic.which != PIC_ROWS + i) rp_pixels(i, v);
            if (pic_make(&s, PIC_ROWS + i, RP_ROWS[i].name, g_rp_px, RP_W, RP_H) < 0) rp_off(i, "the game made no texture for it");
            break;
        }
        if (t->on == RP_READY && g_rp.of[i].shows == (int)v + 1) continue;
        uint64_t mem = rp_memory(t, i);
        if (own_gone(g_pid)) return;
        if (!mem) { rp_later(i, "the game keeps its pixels in a way we do not know"); continue; }
        rp_pixels(i, v);
        g_rp.of[i].shows = 0;                      /* a write that ends half way leaves pixels of two settings */
        if (rp_write(mem)) {
            if (own_gone(g_pid)) return;
            rp_later(i, "its pixels could not be written");
            continue;
        }
        g_rp.of[i].shows = (int)v + 1; g_rp.of[i].tries = 0;
        if (t->on != RP_READY && !rp_on(i, RP_READY)) lg("%s: %s has its own", RP_NAME, RP_ROWS[i].name);
    }
    check_value(RP_NAME, off || refused ? CHECK_WRONG : handed ? CHECK_OK : CHECK_WAITS, "%d of %d rows asked for one, %d ready, %d impossible; handed over %u times, refused %u times",
                asked, (int)RP_N, ready, off, handed, refused);
}
#endif
