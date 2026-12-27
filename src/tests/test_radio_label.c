/* needs: HAS_RADIO */
/* radio_label.h on a made-up game: what the open radio wheel shows on Custom when the radio goes off and on, loses its sound, or the game is paused.
   The game here draws a station's text when the wheel opens and when it is asked to focus the entry again, as the real one does. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include "shared.h"
#include "data_radio.h"
#define RI_HASH 0xFD094486u
#define RADIO_DIR "/nowhere"
#define PAD0_HELD (PAD0 + 0x30u)
#define RI_BLANK_HOP 0xE802438u
static const uint8_t CAP_SITE_PAY[8];
#define FIC_MAX 8
enum { STATIONS = 5, CUSTOM = 2, CAP = 8 };
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000;
static int g_game = 1, g_rc_state = 2, g_ri = 1, g_own_gone, g_rc_cap = 2, g_ri_blank, g_fic_n = 1, g_fic_songs[FIC_MAX] = { 1 }, g_fold;
static uint32_t g_ri_target = 77, g_rw_cb; static uint64_t g_ri_st, g_rw_custom_veh, g_rw_custom_cur; static int64_t g_rw_mm_since;
static int g_rw_seen, g_rw_note, g_rw_entry = -1; static char g_fic_name[FIC_MAX][64];

static struct { uint64_t vt, str; } text; static char orig[64];            /* the game's text object of the station's name */
static struct { uint8_t a[8]; uint16_t id; uint8_t b[6]; } station[STATIONS];
static uint8_t radio[0x1100], flags[2], pad[0x60], own[0x40000], mgr[0x40], bucket[0x210], cap[16], state[0x60], ring[CAP][24]; static char song[192];
static uint64_t radio_at, mgr_at, pool_at;
static struct { uint64_t at; uint32_t size, count; uint64_t used[2]; } pool; static uint8_t held[0x30];
static int64_t clock_ms = 1000; static int wheel_id, focus, focused, hl, writes, locked; static char drawn[256], logged[8192];
static uint32_t *q_u32(int o) { return (uint32_t *)(bucket + 0x10 + o); }  /* the queue's cap 8, count 12, head 16, tail 20 */

static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); if (n > 6000) n = 0; vsnprintf(logged + n, 1024, f, v); va_end(v); strcat(logged, "\n"); }
static const char *text_id(const char *s) { return s; }
static int64_t now_ms(void) { return clock_ms; }
static int own_gone(pid_t p) { (void)p; return 0; }
static int game_stop(void) { return 0; }
static void game_cont(void) { }
static void rc_cap_install(void) { assert(0); }
static int radio_wheel_open(uint64_t ro) { assert(ro == (uint64_t)radio); if (wheel_id) g_rw_cb = (uint32_t)wheel_id; return wheel_id != 0; }
static void *place(uint64_t a, size_t n) {                               /* an address of the game: one of its variables, or an object of ours */
    static const struct { uint32_t rva; void *p; size_t n; } R[] = {
        { UI_TIME_FLAGS, flags, sizeof flags }, { RADIO_OBJECT, &radio_at, 8 }, { PAD0, pad, sizeof pad }, { LV_EVENTS, &mgr_at, 8 }, { CAP_RES, cap, sizeof cap },
        { RADIO_SONG, song, sizeof song }, { RADIO_STATE, state, sizeof state }, { HELD_TEXTS, &pool_at, 8 }, { 0xE800000, own, sizeof own } };
    for (size_t i = 0; i < sizeof R / sizeof *R; i++) if (a >= g_base + R[i].rva && a + n <= g_base + R[i].rva + R[i].n) return (uint8_t *)R[i].p + (a - g_base - R[i].rva);
    assert(a > 0x10000000000ull || (a < g_base && a > 0x100000)); return (void *)a;
}
static int rw(uint64_t a, void *v, size_t n, int w) {
    void *p = place(a, n);
    if (w) {                                                             /* only our two texts, the pointer to them, the held text's, and the queue */
        uint8_t *b = p; writes++;
        assert(!locked);
        assert((b >= own + 0x10000 && b < own + 0x10200) || (b >= own + 0x2C00 && b < own + 0x2C80) || p == &text.str || p == held + 0x10 ||
               (b >= (uint8_t *)ring && b < (uint8_t *)ring + sizeof ring) || p == q_u32(12) || p == q_u32(20));
        memcpy(p, v, n);
    } else memcpy(v, p, n);
    return 0;
}
static int phys_rw(uint64_t a, void *v, size_t n, int w) { return rw(a, v, n, w); }
static int proc_rw(pid_t pid, uint64_t a, void *v, size_t n, int w) { (void)pid; return rw(a, v, n, w); }
static int rc_rd(uint64_t a, void *v, size_t n) { return rw(a, v, n, 0); }
static int rc_wr(uint64_t a, const void *v, size_t n) { return rw(a, (void *)v, n, 1); }
#include "label_text.h"
#include "radio_label.h"

static void draw(void) { focused++; snprintf(drawn, sizeof drawn, "%s", hl == CUSTOM ? (char *)(text.str == (uint64_t)orig ? orig : place(text.str, 1)) : "another"); }
#define X_PRESS 0xFFFFu                                                  /* the event of a press of X instead */
static void push(uint32_t index) {                                       /* the wheel's own event */
    lv_ev e = { LV_SELECT, index, 0x1234567800000000ull | LV_LIST, 0, 7 };
    if (index == X_PRESS) e.id = 0xB841988Cu;
    memcpy(ring[*q_u32(20)], &e, sizeof e); *q_u32(20) = (*q_u32(20) + 1) % CAP; ++*q_u32(12);
}
static void serve(void) {
    while (*q_u32(12)) {
        lv_ev e; memcpy(&e, ring[*q_u32(16)], sizeof e); *q_u32(16) = (*q_u32(16) + 1) % CAP; --*q_u32(12);
        if (e.id != LV_SELECT) continue;
        assert(e.index < STATIONS); hl = (int)e.index; focus++; draw();
    }
}
static void run(int ms) { for (; ms > 0; ms -= 50) { clock_ms += 50; wheel_on_custom(0, 0); ri_label(); lv_tick(); serve(); } }   /* rc_pad looks at the wheel first */
static void power(int on, int emitter) { uint64_t e = emitter ? 0x4444440000ull : 0; radio[0x1008] = (uint8_t)on; memcpy(radio + 0xF90, &e, 8); }
static void open_wheel(int at) { static int id = 100; wheel_id = ++id; flags[0] = 4; push((uint32_t)at); serve(); }
static void close_wheel(void) { wheel_id = 0; flags[0] = 0; drawn[0] = 0; }
static void player_sings(const char *t) { snprintf(song, sizeof song, "Custom~n~%s", t); }
static void fresh(void) {
    memset(radio, 0, sizeof radio); memset(flags, 0, 2); memset(own, 0, sizeof own); memset(bucket, 0xFF, sizeof bucket); memset(ring, 0, sizeof ring); logged[0] = 0; locked = 0;
    radio_at = (uint64_t)radio; mgr_at = (uint64_t)mgr; uint32_t one = 1, n = STATIONS; uint64_t p = (uint64_t)bucket, key = LV_LISTEN;
    memcpy(mgr + 0x30, &one, 4); memcpy(mgr + 0x38, &p, 8); bucket[0] = 1; memcpy(bucket + 0x10, &key, 8); *q_u32(8) = CAP; *q_u32(12) = *q_u32(16) = *q_u32(20) = 0;
    p = (uint64_t)ring; memcpy(bucket + 0x10 + 0x18, &p, 8);
    for (int i = 0; i < STATIONS; i++) { p = (uint64_t)&station[i]; memcpy(radio + 0x40 + 8 * i, &p, 8); station[i].id = (uint16_t)(70 + i); }
    memcpy(radio + 0x964, &n, 4); g_ri_st = (uint64_t)&station[CUSTOM]; memcpy(radio + 0xF68, &g_ri_st, 8);
    text.vt = g_base + GAME_TEXT_VTABLE; strcpy(orig, "Custom"); text.str = (uint64_t)orig; p = (uint64_t)&text; memcpy(cap, &p, 8);
    pool_at = (uint64_t)&pool; pool.at = (uint64_t)held; pool.size = 0x30; pool.count = 1; memset(held, 0, sizeof held);
    lv_reset(); g_lbl_obj = g_lbl_orig = g_lbl_good = 0; g_lbl_last[0] = 0; g_rw_entry = -1; g_rw_cb = 0; close_wheel();
    clock_ms += 100000; player_sings("Song A~n~Artist"); power(1, 1); open_wheel(CUSTOM); run(2000); focus = 0;
}
#define SHOWS(t) (strstr(drawn, t) && strstr(drawn, "Skip song"))
#define NAME_ONLY (!strcmp(drawn, "Custom"))

int main(void) {
    (void)rc_cap_reuse;
    fresh(); assert(SHOWS("Song A~n~Artist"));
    for (int i = 0; i < 5; i++) {                                        /* X off, X on, five times: one redraw each, within a second */
        power(0, 0); run(1000); assert(NAME_ONLY && focus == 1 && !wheel_on_custom(0, 0)); run(10000); assert(NAME_ONLY && focus == 1);
        power(1, 1); run(1000); assert(SHOWS("Song A") && focus == 2 && wheel_on_custom(0, 0)); focus = 0;
    }
    assert(strstr(logged, "(no hop) station only"));
    player_sings("Song B"); run(1000); assert(SHOWS("Song B") && focus == 1);   /* the next song, as before */
    /* a title on two lines: the empty line above the buttons goes, five lines in all as before; the longest text the player writes fits whole */
    player_sings("Song A~n~Artist"); run(1000); assert(strstr(drawn, "Artist~n~~n~~INPUT"));
    player_sings("A long title on~n~two lines"); run(1000); assert(strstr(drawn, "two lines~n~~n~~INPUT"));
    player_sings("A long title on~n~two lines~n~Artist"); run(1000); assert(strstr(drawn, "Artist~n~~INPUT") && strstr(drawn, "Skip song"));
    g_fic_n = 3; for (int k = 0; k < 3; k++) g_fic_songs[k] = 5;
    memset(song, 'x', sizeof song); song[22 + 9 + 88 + 40] = 0; memcpy(song + 22, "~n~", 3); memcpy(song + 60, "~n~", 3); memcpy(song + 116, "~n~", 3);
    run(1000); assert(!strncmp(drawn, song, strlen(song)) && SHOWS("Playlist 1/3"));
    g_fic_n = 0; memset(g_fic_songs, 0, sizeof g_fic_songs);

    /* X many times in a row: its events push the wheel's last choice out of the queue. What the wheel shows in the end is what the radio does. */
    for (int first = 0; first < 2; first++) for (int presses = 1; presses <= 9; presses++) for (int gap = 50; gap <= 700; gap += 50) {
        fresh(); if (!first) { power(0, 0); run(1000); assert(NAME_ONLY); }
        int on = first; focus = 0;
        for (int i = 0; i < presses; i++) { on = !on; power(on, on); push(X_PRESS); push(X_PRESS); serve(); run(gap); }
        run(1500); assert(on ? SHOWS("Song A") : NAME_ONLY); int had = focus; run(5000); assert(focus == had);
        push(CUSTOM + 1); serve(); power(!on, !on); push(X_PRESS); serve(); run(3000); assert(hl == CUSTOM + 1 && focus == had + 1);   /* moved on: never pulled back */
    }

    /* a car whose radio is silent: its On byte stays, the sound source is gone */
    fresh(); power(1, 0); run(1500); assert(NAME_ONLY && focus == 1); close_wheel(); run(500); open_wheel(CUSTOM); assert(NAME_ONLY); run(3000); assert(NAME_ONLY && focus == 2);
    fresh(); power(1, 0); run(300); power(1, 1); run(3000); assert(SHOWS("Song A") && !focus);   /* a short gap of the sound is none */
    fresh(); power(0, 0); song[0] = 0; run(100); assert(SHOWS("Song A")); run(1000); assert(NAME_ONLY && focus == 1);   /* the player's text went first */

    /* the pause menu takes the sound source away: nothing is judged and nothing is written, and the wheel opened right after it has the song */
    for (int before = 0; before <= 450; before += 150) for (int after = 0; after <= 400; after += 200) {
        fresh(); close_wheel(); if (before) { power(1, 0); run(before); }
        power(1, 0); flags[1] = 1; writes = 0; locked = 1; run(5000); assert(!writes); locked = 0;
        flags[1] = 0; run(after); power(1, 1); open_wheel(CUSTOM); assert(SHOWS("Song A")); run(2000); assert(SHOWS("Song A") && focus == 1);
    }
    fresh(); close_wheel(); flags[1] = 1; power(1, 0); run(5000); player_sings("Song B"); flags[1] = 0; power(1, 1); run(50); open_wheel(CUSTOM); assert(SHOWS("Song B"));   /* the next song came in the pause */
    fresh(); close_wheel(); flags[1] = 1; power(0, 0); run(5000); flags[1] = 0; run(300); open_wheel(CUSTOM); assert(NAME_ONLY);   /* off after it: off */

    /* the wheel moves on, closes or opens again while the redraw waits: Custom is never put back under the player's thumb */
    for (int at = 0; at <= 400; at += 50) for (int how = 0; how < 3; how++) {
        fresh(); power(0, 0); run(at);
        if (!how) push(CUSTOM + 1); else close_wheel();
        serve(); int had = focus; if (how == 2) { run(50); open_wheel(CUSTOM); had = focus; }
        run(3000);
        if (!how) assert(hl == CUSTOM + 1 && focus == had && !strcmp(drawn, "another"));
        else if (how == 1) assert(focus == had);
        else assert(NAME_ONLY && focus <= had + 1);
    }

    /* off, on again behind a closed wheel, off in the next one: that one is drawn anew too */
    fresh(); power(0, 0); run(1000); assert(NAME_ONLY); close_wheel(); power(1, 1); run(3000); open_wheel(CUSTOM); assert(SHOWS("Song A")); run(1000); focus = 0;
    power(0, 0); run(1000); assert(NAME_ONLY && focus == 1);

    /* our text was written over in the moment the song changes: the wheel is still asked for the new one */
    fresh(); player_sings("Song B"); snprintf(place(text.str, 1), 8, "gone"); run(1000); assert(SHOWS("Song B") && focus == 1);
    /* the first look at Custom in a game: the wheel holds the game's own string, gets ours and is drawn anew once (held_text.h) */
    fresh(); { uint64_t vt = g_base + HELD_TEXT_VT, s = (uint64_t)orig; uint16_t o = 1; uint32_t k = RI_HASH;
        lv_reset(); g_lbl_obj = 0; g_lbl_last[0] = 0; text.str = s; memcpy(held, &vt, 8); memcpy(held + 8, &o, 2); memcpy(held + 0x10, &s, 8); memcpy(held + 0x28, &k, 4); held[0x2F] = 4; }
    g_display.show_song = 1; draw(); assert(NAME_ONLY); run(1000); assert(SHOWS("Song A") && focus == 1);

    /* radio.txt live_label: 1 and 0 never redraw the name alone */
    fresh(); g_lv_cfg = 1; power(0, 0); run(3000); assert(!focus && strstr(drawn, "Song A")); close_wheel(); open_wheel(CUSTOM); assert(NAME_ONLY);
    fresh(); g_lv_cfg = 0; power(0, 0); run(3000); assert(!focus); power(1, 1); run(3000); assert(!focus);
    puts("the wheel shows the song while Custom plays and the name alone while it does not, through pauses and moves: ok");
    return 0;
}
