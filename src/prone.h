/* Prone row: the payload's side of asm/prone.asm. Included by vipatch.c. */
#ifndef LEONIDA_PRONE_H
#define LEONIDA_PRONE_H

#define PR_BOX 0xE81B100u
struct pr_box { uint32_t held, first, from, until, calls, downs, ups, pad; };   /* asm/prone.asm */
_Static_assert(sizeof(struct pr_box) == 0x20 && offsetof(struct pr_box, calls) == 0x10, "layout of asm/prone.asm");

/* Switched off while he lies: the game's own Circle gets him up, it needs none of our code for that. */
static int prr_get(void) { return g_own ? live_get("Prone") : -1; }
static int prr_set(int v) { return live_set("Prone", v); }
/* Once a second: how often it ran, for the log. Reads only. */
static void pr_tick(void) {
    int i = cfg_index("Prone");
    struct pr_box b;
    if (!g_own || i < 0 || !g_on[i] || phys_rw(g_base + PR_BOX, &b, sizeof b, 0)) return;
    check_ran("Prone", b.calls);
    check_value("Prone", CHECK_OK, "double tap: %u times to lie down, %u times to get up", b.downs, b.ups);
}
#endif
