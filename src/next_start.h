/* Leonida loaded again into a game that has been running. The rows that count from the next start of GTA VI stay as this game has them:
   settings.txt may say something else since, and that waits, as the row says. What a row turns on is code, some of it several instructions in a
   row, and a console went off a second or two after a load that would have written such a change (2026-12-28, cause not known). Rows that are
   switched live, a first load into a running game and a load in the first seconds of a game are as ever. Included by vipatch.c behind the rows. */
#ifndef LEONIDA_NEXT_START_H
#define LEONIDA_NEXT_START_H

static int g_waits;                                    /* a row waits: patch_game says it once, for all of them */
/* The row of this setting when it counts from the next start; *other = the setting of its other choice, -1 = none. */
static int next_row(const char *name, int *other) {
    *other = -1;
    for (int i = 0; i < NTOG; i++) if (TOG[i].cfg && !strcmp(TOG[i].name, name)) return 1;
    for (int i = 0; i < NOR; i++) for (int k = 0; !OROWS[i].get && k < 2 && OROWS[i].cfg[k]; k++) {
        if (strcmp(OROWS[i].cfg[k], name)) continue;
        if (OROWS[i].cfg[!k]) *other = cfg_index(OROWS[i].cfg[!k]);
        return 1;
    }
    return 0;
}
/* An earlier Leonida shows by its proven own block, its screen hook or one of its caves (FOV's is there unless it was switched off). */
static int here_before(uint64_t base) {
    uint64_t v = 0;
    if (!phys_rw(base + OWN_MARK, &v, 8, 0) && v == OWN_MAGIC) return 1;
    if (!phys_rw(base + HZ_GOT, &v, 8, 0) && v == base + HZ_CAVE) return 1;
    for (int i = 0; i < N_GROUPS; i++) for (int k = 0; supported_setting(&GROUPS[i]) && k < GROUPS[i].n; k++) {
        const struct pline *l = &GROUPS[i].l[k];
        if (in_tail(l->rva) && line_is_cave(l) && line_group_state(base, l) == S_DONE) return 1;
    }
    return 0;
}
/* Before anything is written or stopped. 120 Hz, and 40 FPS that is only missing, need no change of g_on: neither is written into a game that has
   been running (hz_install, patch_game). A choice another mod's bytes are in the place of keeps its own message, and an own block that is not made
   yet gets its tab and radio as after a start. */
static void next_start(uint64_t base) {
    static uint8_t in[N_GROUPS];
    g_again = g_waits = 0;
    if (!g_late || g_only_tab || !here_before(base)) return;
    g_again = 1;
    g_base = base;                                     /* for half_in */
    for (int i = 0; i < N_GROUPS; i++) in[i] = supported_setting(&GROUPS[i]) && GROUPS[i].n && group_state(base, &GROUPS[i]) == S_DONE;
    for (int i = 0; i < N_GROUPS; i++) {                   /* the preset with TAA has all of the one with PSSR and more: it is the larger one */
        int o;
        if (in[i] && next_row(GROUPS[i].name, &o) && o >= 0 && in[o] && GROUPS[o].n > GROUPS[i].n) in[i] = 0;
    }
    for (int i = 0; i < N_GROUPS; i++) {
        const struct pgroup *g = &GROUPS[i];
        int o;
        if (!g->n || !supported_setting(g) || g->l == gHZ || g->l == gUC || in[i] == !!g_on[i] || !next_row(g->name, &o)) continue;
        if (!in[i]) {
            int st = group_state(base, g), swapped = o >= 0 && in[o];
            if (swapped && g_cfg[o]) continue;         /* both choices are on in settings.txt, and the one that counts is in */
            if (!swapped && (st == S_ORIG ? g->l == g40 : in_own(g) || !half_in(g->l, g->n))) continue;
        }
        lg("%s: %s in this running game, settings.txt says %s since: that waits for the next start", g->name, in[i] ? "on" : "off", g_on[i] ? "on" : "off");
        /* 30 FPS chosen and all of 60 or 40 in the game can be another mod's work, as README advises beside ViceTuner: no message */
        if (g_on[i] || (g->l != g0 && g->l != g40)) g_waits = 1;
        g_on[i] = in[i];
    }
}
#endif
