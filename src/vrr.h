/* Is the output to the TV variable (VRR) or fixed, and the VRR Low FPS row. Included by vipatch.c.
   The game notes for each of its last 16 pictures when it went on the screen. At a fixed 120 Hz every gap between two is a whole number of
   refreshes; with VRR a picture that is ready in between is shown at once. A frame lock of n shows a picture for n refreshes at least and,
   with VRR, (n - 1) refreshes + 20.8 ms at most: 2, the one of 60 FPS, takes 34 to 60 FPS without a wait, 3 takes 27 to 40. The row moves the lock
   between these two by the frame rate, one byte of data that the game reads for itself. On a fixed output 3 would only hold the game at 40. */
#ifndef LEONIDA_VRR_H
#define LEONIDA_VRR_H
#define VRR_LOW      "VRR low FPS"     /* in settings.txt */
#define VRR_LOOK_MS  250               /* the 16 pictures are 0.27 s at 60 FPS */
#define VRR_SETTLE   80                /* looks (20 s) with a player before anything counts: the game catches up after a load */
#define VRR_GAPS     120               /* one measurement: so many pictures at least, */
#define VRR_USED     40                /* and so many of them that tell. At the game's limit, or far below 34 FPS at lock 2, that takes long */
#define VRR_REFRESH  (1001.0f / 120)   /* ms */
#define VRR_SLOW     (1000.0f / 36)    /* ms: most pictures longer than this: lock 3 */
#define VRR_FAST     (1000.0f / 38)    /* ms: most pictures shorter than this at lock 3, which shows 40 at most: lock 2 again */
#define VRR_LONG     38.0f             /* ms: most pictures longer than this while 3 is ours: too slow for it, or the output went to 60 Hz, where 3 shows 20 */
#ifndef VRR_TICKS
#define VRR_TICKS()  __builtin_ia32_rdtsc()   /* the game's times are in it */
#endif
enum { VRR_UNKNOWN, VRR_FIXED, VRR_VARIABLE };
static struct {
    int64_t at, ms, changed; uint64_t ticks; float per_ms; int per_ok;   /* the next look; the last change of the lock; ticks in a ms */
    int looks, lock, seen; int64_t last;                                 /* looks with a player; the newest picture that was counted, 0 = none */
    int gaps, used, even, was, screen, lines;                            /* this measurement, what the last one said, what two in a row said */
    int64_t taken; int on, in, late;                                     /* our 3 was taken back; the row at the last look; vrr_60; looks in a row with VRR_LONG */
    int ours, slow, fast, changes, back;                                 /* lock 3 is ours; looks in a row, 2 and 4 change it; how often it was taken back at once, each within a minute of the one before */
} g_vrr;
static void vrr_new_game(void) { memset(&g_vrr, 0, sizeof g_vrr); }
static void vrr_again(void) { g_vrr.last = g_vrr.gaps = g_vrr.used = g_vrr.even = g_vrr.slow = g_vrr.fast = g_vrr.late = 0; }
static void vrr_forget(void) { g_vrr.screen = g_vrr.was = 0; vrr_again(); }   /* what the screen is has to be measured anew */
static int vrr_get(void) { int i = cfg_index(VRR_LOW); return i < 0 ? -1 : g_on[i]; }
static int vrr_set(int v) { g_on[cfg_index(VRR_LOW)] = v; return 0; }   /* vrr_tick follows */

/* Ticks in a ms, over 4 s each. Good when two in a row agree: not at first, and not over a rest. */
static void vrr_clock(void) {
    int64_t t = now_ms();
    uint64_t now = VRR_TICKS();
    if (g_vrr.ms && t - g_vrr.ms < 4000) return;
    if (g_vrr.ms) {
        float p = (float)(now - g_vrr.ticks) / (float)(t - g_vrr.ms), r = p / (g_vrr.per_ms > 0 ? g_vrr.per_ms : 1);
        g_vrr.per_ok = r > 0.998f && r < 1.002f;
        g_vrr.per_ms = p;
        if (!g_vrr.per_ok) { vrr_again(); g_vrr.was = 0; }
    }
    g_vrr.ms = t; g_vrr.ticks = now;
}
static void vrr_measured(void) {
    int v = g_vrr.even * 10 > g_vrr.used * 9 ? VRR_FIXED : g_vrr.even * 20 < g_vrr.used * 7 ? VRR_VARIABLE : 0;
    if (v && v == g_vrr.was && v != g_vrr.screen) {
        g_vrr.screen = v;
        if (++g_vrr.lines <= 10) lg("Screen: %s (%d of %d pictures came on a whole refresh, frame lock %d)", v == VRR_FIXED ? "fixed" : "variable", g_vrr.even, g_vrr.used, g_vrr.lock);
    }
    g_vrr.was = v;
    g_vrr.gaps = g_vrr.used = g_vrr.even = 0;
}
/* The pictures since the last look. A picture has its number first and its time when it is on the screen: until then the time is 0, or that of 16 before. */
static void vrr_pictures(void) {
    static uint8_t b[16 * 0x90];
    int64_t n[16]; uint64_t at[16];
    int slow = 0, fast = 0, late = 0, all = 0;
    float least = (float)g_vrr.lock * VRR_REFRESH + 1, most = (float)(g_vrr.lock - 1) * VRR_REFRESH + 20.8f;   /* only these gaps tell */
    if (phys_rw(g_base + FLIP_TIMES, b, sizeof b, 0)) { vrr_again(); return; }
    for (int i = 0; i < 16; i++) { memcpy(&n[i], b + i * 0x90, 8); memcpy(&at[i], b + i * 0x90 + 0x78, 8); }
    if (!g_vrr.last || n[g_vrr.last & 15] != g_vrr.last) {              /* the first look, or a late one: from the oldest on */
        g_vrr.last = 0;
        for (int i = 0; i < 16; i++) if (n[i] > 0 && (n[i] & 15) == i && (!g_vrr.last || n[i] < g_vrr.last)) g_vrr.last = n[i];
        if (!g_vrr.last) return;
    }
    for (int k; k = (int)((g_vrr.last + 1) & 15), n[k] == g_vrr.last + 1 && at[k] > at[g_vrr.last & 15]; g_vrr.last++) {
        float ms = (float)(at[k] - at[g_vrr.last & 15]) / g_vrr.per_ms, parts = ms / VRR_REFRESH, off = (parts - (float)(int)(parts + 0.5f)) * VRR_REFRESH;
        if (ms > 100) { vrr_again(); return; }                          /* a pause, a load */
        all++; slow += ms > VRR_SLOW; fast += ms < VRR_FAST; late += ms > VRR_LONG;
        g_vrr.gaps++;
        if (ms > least && ms < most) { g_vrr.used++; g_vrr.even += off < 0.4f && off > -0.4f; }
    }
    g_vrr.slow = all >= 4 && slow * 2 > all ? g_vrr.slow + 1 : 0;
    g_vrr.fast = all >= 4 && fast * 4 >= all * 3 ? g_vrr.fast + 1 : 0;
    g_vrr.late = g_vrr.ours && all && late * 2 > all ? g_vrr.late + 1 : 0;
    if (g_vrr.late >= 4) { vrr_forget(); return; }                      /* vrr_tick writes 2 */
    if (g_vrr.gaps >= VRR_GAPS && g_vrr.used >= VRR_USED) vrr_measured();
}
/* 60 FPS and its pacing are in as we wrote them: 1; another mod has changed them: 0; not known now: -1 */
static int vrr_60(int i) {
    if (i < 0 || GROUPS[i].l != g0 || g_hz_off == HZ_THEIRS) return 0;
    int a = group_state(g_base, &GROUPS[i]), b = lines_state(gHZK, N_LINES(gHZK));
    return proc_cr3(g_pid) != g_cr3 || a == S_FAIL || b == S_FAIL ? -1 : a == S_DONE && b == S_DONE;
}
static void vrr_lock(int i, uint8_t to, int64_t t) {
    int in = g_vrr.in = vrr_60(i);
    if (!in) g_vrr.ours = 0;                                            /* the frame rate is another mod's now, and so is the lock */
    if (in != 1 || phys_rw(g_base + FRAMELOCK, &to, 1, 1)) return;
    g_vrr.ours = to == 3; g_vrr.changed = t; g_vrr.slow = g_vrr.fast = 0;
    if (++g_vrr.changes <= 10) lg("VRR Low FPS: frame lock %d (%s)", to, to == 3 ? "under 36 FPS" : vrr_get() != 1 ? "switched off" :
                                       g_vrr.screen == VRR_VARIABLE ? "38 FPS or more again" : g_vrr.screen ? "the screen is fixed" : "the screen is measured anew");
}
static void vrr_tick(void) {                           /* from the 50 ms rounds */
    int64_t t = now_ms();
    if (t < g_vrr.at) return;
    g_vrr.at = t + VRR_LOOK_MS;
    int i = rate_chosen(), want = vrr_get() == 1;
    uint64_t ped = 0; uint8_t lock = 0;
    if (!hz_on()) { check_value(VRR_LOW, CHECK_WAITS, "it does nothing: 120 Hz is not on"); return; }
    vrr_clock();
    if (want && !g_vrr.on) { vrr_forget(); g_vrr.in = vrr_60(i); }   /* switched on: the last answer may be old */
    g_vrr.on = want;
    if (phys_rw(g_base + PLAYER_PED, &ped, 8, 0) || phys_rw(g_base + FRAMELOCK, &lock, 1, 0)) return;
    if (!ped) { g_vrr.looks = 0; vrr_again(); return; }
    if (!g_vrr.seen++) g_vrr.ours = g_again && lock == 3 && vrr_60(i) == 1;   /* left by the Leonida before this one */
    if (g_vrr.ours && lock != 3) {                     /* the game's own settings do that, and so may another mod */
        g_vrr.ours = 0;
        g_vrr.back = t - g_vrr.changed >= 5000 ? 0 : g_vrr.taken && t - g_vrr.taken < 60000 ? g_vrr.back + 1 : 1;
        g_vrr.taken = t;
        if (g_vrr.back == 3) lg("VRR Low FPS: something else sets the frame lock (now %d): left to it in this game", lock);
    }
    if (lock != g_vrr.lock) { g_vrr.lock = lock; vrr_again(); }
    if (++g_vrr.looks > VRR_SETTLE && g_vrr.per_ok && lock >= 1 && lock <= 3 && (want || !g_vrr.screen)) vrr_pictures();
    int act = want && g_vrr.screen == VRR_VARIABLE && g_vrr.back < 3;
    if (g_vrr.ours && (!act || g_vrr.fast >= 4)) vrr_lock(i, 2, t);
    else if (act && lock == 2 && g_vrr.slow >= 2) vrr_lock(i, 3, t);
    if (want && g_vrr.looks % 20 == 1) g_vrr.in = vrr_60(i);                /* for the log, every 5 s */
    if (i < 0 || GROUPS[i].l != g0) check_value(VRR_LOW, CHECK_WAITS, "it does nothing: it is only for 60 FPS");
    else if (g_vrr.back >= 3) check_value(VRR_LOW, CHECK_WAITS, "it does nothing: something else sets the frame lock");
    else if (!g_vrr.in) check_value(VRR_LOW, CHECK_WAITS, "it does nothing: another mod changed the code of 60 FPS");
    else if (!act) check_value(VRR_LOW, CHECK_WAITS, "it does nothing: the screen is %s", g_vrr.screen ? "fixed, the PS5 gives no VRR" : "not measured yet");
    else check_value(VRR_LOW, CHECK_OK, "the screen is variable, frame lock %d, changed %d time(s)", g_vrr.ours ? 3 : lock, g_vrr.changes);
}
#endif
