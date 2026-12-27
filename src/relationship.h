/* No Relationship Loss row: the payload's side of asm/relationship.asm, and the relationship's changes for the log. Included by vipatch.c. */
#ifndef LEONIDA_RELATIONSHIP_H
#define LEONIDA_RELATIONSHIP_H

#define RL_BOX 0xE81B880u
struct rl_box { uint32_t events, held; int32_t last; uint32_t passed; };   /* asm/relationship.asm */
_Static_assert(sizeof(struct rl_box) == 0x10 && offsetof(struct rl_box, passed) == 12, "layout of asm/relationship.asm");
#define RL_VALUE 0x17Cu            /* in the object at RL_MGR: s32 0 to 100 */
#define RL_LEVEL 0x194u            /* s32 0 to 3, set by the story's scripts */

static int g_rl_value, g_rl_level, g_rl_known;   /* as last seen in this game */
static int rlr_get(void) { return g_own ? live_get("No relationship loss") : -1; }
static int rlr_set(int v) { return live_set("No relationship loss", v); }
static void rl_new_game(void) { g_rl_known = 0; }
static int rl_read(int *value, int *level) {   /* 0 = there, and in the game's own range */
    uint64_t m = 0;
    if (phys_rw(g_base + RL_MGR, &m, 8, 0) || !m || phys_rw(m + RL_VALUE, value, 4, 0) || phys_rw(m + RL_LEVEL, level, 4, 0)) return -1;
    return *value < 0 || *value > 100 || *level < 0 || *level > 3 ? -1 : 0;
}
/* Once a second in the game. Reads only. */
static void rl_tick(void) {
    int i = cfg_index("No relationship loss"), value = 0, level = 0;
    struct rl_box b;
    if (!g_play_s) return;
    int known = !rl_read(&value, &level);
    if (known && (!g_rl_known || value != g_rl_value || level != g_rl_level)) {
        if (g_rl_known) lg("Relationship: %d of 100, level %d, was %d, level %d", value, level, g_rl_value, g_rl_level);
        else lg("Relationship: %d of 100, level %d", value, level);
        g_rl_value = value; g_rl_level = level; g_rl_known = 1;
    }
    if (i < 0 || !g_on[i]) return;
    if (rlr_get() != 1 || phys_rw(g_base + RL_BOX, &b, sizeof b, 0)) { check_none("No relationship loss"); return; }   /* its code is not in: no "ok" from here */
    if (known) check_value("No relationship loss", CHECK_OK, "%d of 100, level %d; %u of %u changes were a loss and held back, the last one %d; %u to a lower level by a script",
                           value, level, b.held, b.events, b.last, b.passed);
    else check_value("No relationship loss", CHECK_WAITS, "the relationship cannot be read now; %u of %u changes were a loss and held back", b.held, b.events);
}
#endif
