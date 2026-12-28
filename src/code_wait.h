/* The start of a game: until its code is in. Included by vipatch.c before patch_game. */
#ifndef LEONIDA_CODE_WAIT_H
#define LEONIDA_CODE_WAIT_H

#define FOREIGN_MS 1000   /* the code of a game that has just started is in after 0.3 s at most (seen on our console) */
struct code_wait {
    int st[N_GROUPS];              /* the state of every option that is on */
    uint32_t taken[N_GROUPS];      /* a cave with another mod's code: it will not change, so nothing waits for it */
    int close, close_rc;           /* Close game fix: its group index once written in here, apply result */
    int64_t close_age;             /* and the game's age then */
};
/* Until every group is either original or already patched (max 60 s). In a game that was already running its code is loaded, so a
   mixed group will stay mixed: 2 s, then on (patch_game skips it).
   The Close game fix is written in here, the moment its byte reads original: it must be in before the
   game's save test mount (about 8 s after launch; console test 1, CE-108255-1 at Close Game), so no other group,
   mixed or not yet loaded, may hold it up.
   When all that is left are groups another mod changed, the others do not wait for them longer than FOREIGN_MS: a group with bytes of its own
   (code_foreign), and one that is half in because the other mod writes some of the same bytes (half_in).
   -1 = the game closed. */
static int code_wait(uint64_t base, int n, struct code_wait *w) {
    int64_t w0 = now_ms(), mixed_since = -1, foreign_since = -1;
    memset(w, 0, sizeof *w);
    w->close = -1;
    while (now_ms() - w0 < 60000) {
        if (proc_cr3(g_pid) != g_cr3) return -1;
        uc_look();                                             /* too late is said now, not after the wait */
        int fail = 0, mixed = 0, foreign = 0;
        for (int i = 0; i < n; i++) {
            const struct pgroup *g = &GROUPS[i];
            if (!g_on[i] || !g->n || g->l == gHZ || g->l == gUC || in_own(g)) continue;
            if (i == rate_chosen() && rate_theirs(0)) continue;
            w->st[i] = group_state(base, g);
            if (g->l == gX && w->st[i] == S_ORIG && w->close < 0) {
                if (proc_cr3(g_pid) != g_cr3) return -1;
                w->close = i; w->close_rc = apply_group(base, g); w->close_age = gta_age_ms();
                if (!w->close_rc) { w->st[i] = S_DONE; lg("%s: applied, first (%lld ms after GTA started)", g->name, (long long)w->close_age); }
            }
            if (w->st[i] == S_MIXED) w->taken[i] = cave_foreign(base, g);
            fail |= w->st[i] == S_FAIL;
            if (w->st[i] == S_MIXED && !w->taken[i]) { mixed++; foreign += code_foreign(base, g) || half_in(g->l, g->n); }
        }
        if (!fail && !mixed) break;
        if (fail || foreign < mixed) foreign_since = -1;
        else if (foreign_since < 0) foreign_since = now_ms();
        else if (now_ms() - foreign_since >= FOREIGN_MS) break;
        if (fail || !mixed) mixed_since = -1;
        else if (mixed_since < 0) mixed_since = now_ms();
        else if (g_late && now_ms() - mixed_since >= 2000) break;
        usleep(20000);
    }
    if (now_ms() - w0 >= 2000) lg("waited %lld ms for the game's code", (long long)(now_ms() - w0));
    return 0;
}
#endif
