/* First Person Sights row: the payload's side of asm/sights.asm. Included by vipatch.c. */
#ifndef LEONIDA_SIGHTS_H
#define LEONIDA_SIGHTS_H

#define SI_BOX 0xE81BC00u
struct si_box { uint32_t frame, want, flip, done, r3, combo, aims, raised, press, left, next, switched; };   /* asm/sights.asm */
_Static_assert(sizeof(struct si_box) == 0x30 && offsetof(struct si_box, switched) == 0x2C, "layout of asm/sights.asm");

static int sir_get(void) { return g_own ? live_get("First person sights") : -1; }
static int sir_set(int v) { return live_set("First person sights", v); }
/* Once a second in the game: what it did, for the log. Reads only. */
static void si_tick(void) {
    int i = cfg_index("First person sights");
    struct si_box b;
    if (!g_play_s || i < 0 || !g_on[i] || sir_get() != 1 || phys_rw(g_base + SI_BOX, &b, sizeof b, 0)) return;
    if (!b.aims) { check_value("First person sights", CHECK_WAITS, "not aimed in first person yet"); return; }
    check_value("First person sights", CHECK_OK, "%u aims in first person, %u with the sights wanted; R3 changed it %u times (%u not remembered, another button came with it), now %s",
                b.aims, b.raised, b.press, b.left, b.want ? "with sights" : "without");
}
#endif
