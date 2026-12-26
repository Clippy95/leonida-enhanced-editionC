/* FPS counter row: the payload's side of asm/fps_counter.asm. Included by vipatch.c. */
#ifndef LEONIDA_FPS_COUNTER_H
#define LEONIDA_FPS_COUNTER_H

/* The game shows its hidden counter while FP_ON is 1. That byte is set only with our code behind it (gFP): without it the numbers
   are wrong and nothing could take the screen down again. The code reads `want`; at 0 the game's own thread takes the screen
   down and sets FP_ON back, and only then the site goes back to the game's bytes. */
#define FP_BOX 0xE818C80u
struct fp_box {                     /* asm/fps_counter.asm */
    uint32_t want, frame0;
    uint64_t time0;
    struct { float sum; uint32_t n; } cpu, gpu;
    double fps, cpu_fps, gpu_fps;   /* as shown */
    uint32_t shown, pad;            /* half seconds done */
};
_Static_assert(sizeof(struct fp_box) == 0x40 && offsetof(struct fp_box, fps) == 0x20 && offsetof(struct fp_box, shown) == 0x38, "layout of asm/fps_counter.asm");

static uint32_t g_fp_shown;         /* half seconds at the last tick */
static int g_fp_still;              /* ticks in a row without a new one */

static int fp_code(void) { return live_state(gFP, N_LINES(gFP)); }
static int fp_flags(uint8_t f[3]) {   /* on, asked, made; 0 = read, and they are what the game keeps there */
    return phys_rw(g_base + FP_ON, f, 3, 0) || f[0] > 1 || f[1] > 1 || f[2] > 1 ? -1 : 0;
}
static int fp_want(uint32_t want) {
    uint32_t now = 0;
    if (phys_rw(g_base + FP_BOX, &now, 4, 0)) return -1;
    return now == want ? 0 : phys_rw(g_base + FP_BOX, &want, 4, 1);
}
static int fp_show(void) {          /* with our code in: ask for it, then the game's byte ("asked" too, or the game asks for its start option first) */
    uint8_t f[3], on[2] = { 1, 1 };
    if (fp_flags(f) || fp_want(1)) return -1;
    return f[0] && f[1] ? 0 : phys_rw(g_base + FP_ON, on, sizeof on, 1);
}
static int fpr_get(void) {
    int s = g_own ? fp_code() : -1;
    return s == 1 ? g_on[cfg_index("FPS counter")] : s;    /* switched off, our code stays until the game has taken the screen down */
}
static int fpr_set(int v) {
    uint8_t f[3];
    if (!v) return fp_want(0);
    if (fp_flags(f) || (fp_code() != 1 && live_set("FPS counter", 1))) return -1;
    g_fp_still = 0;
    return fp_show();
}
/* Once a second: puts it on the screen after a game start with the option on, and takes our code out once the game has taken it down. */
static void fp_tick(void) {
    int i = cfg_index("FPS counter");
    uint8_t f[3];
    struct fp_box b;
    if (!g_own || i < 0 || fp_code() != 1) return;
    if (!g_on[i]) {
        check_none("FPS counter");
        if (!fp_want(0) && !fp_flags(f) && !f[0]) live_write(gFP, N_LINES(gFP), 0);
        return;
    }
    if (fp_show()) { check_value("FPS counter", CHECK_WRONG, "the game's switch for it cannot be read or written, or holds something else"); return; }
    if (phys_rw(g_base + FP_BOX, &b, sizeof b, 0)) return;
    g_fp_still = b.shown == g_fp_shown ? g_fp_still + 1 : 0;
    g_fp_shown = b.shown;
    if (g_fp_still > 3) check_value("FPS counter", CHECK_WAITS, "the game does not draw it now (a menu, a loading screen?), %u half seconds so far", b.shown);
    else check_value("FPS counter", CHECK_OK, "%.1f FPS, CPU %.1f, GPU %.1f", b.fps, b.cpu_fps, b.gpu_fps);
}
#endif
