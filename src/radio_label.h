/* Custom's name, song and buttons in the radio wheel, and the redraw of an open wheel. When the text counts as "radio off": radio_display.h.
   Included by radio_runtime.h; tests/test_radio_label.c. */
#ifndef LEONIDA_RADIO_LABEL_H
#define LEONIDA_RADIO_LABEL_H
#include "radio_display.h"
#include "radio/game_data.h"

static int wheel_custom_entry(void);
/* need_tuned: [radio+0xF68] must be Custom too (live label hop only). station_focus: the open wheel a station-only redraw was asked for */
static int wheel_on_custom(int need_tuned, uint32_t station_focus) {
    uint8_t tf[2] = {0}, on = 0; uint64_t ro = 0, cur = 0, em = 0;
    if (!g_ri_st || rc_rd(g_base + UI_TIME_FLAGS, tf, 2) || !(tf[0] & 0x04) || tf[1] || rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro ||
        !radio_wheel_open(ro)) { g_rw_entry = -1; g_rw_cb = 0; g_rw_mm_since = 0; return 0; }
    g_rw_seen = 1;
    int hl = wheel_custom_entry();            /* every poll while open: it follows the wheel's events */
    if (rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0xF90, &em, 8) || rc_rd(ro + 0x1008, &on, 1)) return 0;
    if (!hl) g_rw_custom_veh = 0;
    /* Only the display may request a station-only redraw in the same wheel.
       Controls and the legacy hop always require a playing emitter. */
    if (station_focus) return radio_station_focus(station_focus, g_rw_cb, hl, radio_signal(on, !!em));
    if (!hl || on != 1 || !em) { g_rw_mm_since = 0; return 0; }
    /* the passenger seat: only when the mismatch holds for 150 ms, so a driver scrolling past Custom (the wheel retunes
       a moment after the highlight moves) does not use up the once-per-game line or count as a passenger */
    if (cur == g_ri_st) { g_rw_mm_since = 0; g_rw_custom_veh = 0; }
    else if (!g_rw_mm_since) g_rw_mm_since = now_ms();
    else if (now_ms() - g_rw_mm_since >= 150) {
        if (rc_rd(ro + 0xF98, &g_rw_custom_veh, 8)) g_rw_custom_veh = 0;
        g_rw_custom_cur = cur;
        if (!(g_rw_note & 4)) {
            g_rw_note |= 4;
            lg("Radio: wheel on Custom with the radio tuned to %llx for 150 ms (vehicle %llx; passenger seat?): R2 / L2 still skip",
               (unsigned long long)cur, (unsigned long long)g_rw_custom_veh);
        }
    }
    return !need_tuned || cur == g_ri_st;
}
/* Song in the wheel label (idea and method from lowbit's viradio, PR #122, adapted to the game-audio Custom radio):
   Custom's name on the wheel is the game text object of key 0xFD094486 ({vtable GAME_TEXT_VTABLE, char*}, captured by
   rc_cap_install / rc_cap_poll at CAP_RES). Its string pointer goes to one of two buffers in the own block, used in
   turn so the game never reads a half-written text: "<station>~n~<song>" while the radio is on (~n~ = the game's line
   break), "<station>" when off (the current folder's name, see ri_label). The song name is the staging text vi-radio.elf
   writes (RADIO_SONG). The wheel builds the label when its selection changes, so a new song shows the next time the
   wheel moves onto Custom.
   Only use a station name observed in the running game. The two label
   buffers belong to this build and are large enough for the playlist hint. */
#define RI_LBL_A   0xE810000u
#define RI_LBL_B   0xE810100u
#define RI_LBL_N   0x100u
static void lv_label_changed(const char *text);
static uint64_t g_lbl_obj, g_lbl_orig; static char g_lbl_last[RI_LBL_N];
static struct radio_display g_display;
static int g_lv_req; static int64_t g_lv_req_t; static char g_lv_prev[RI_LBL_N];   /* live label: the text changed (lv_tick) */
static uint32_t g_lv_station_cb;              /* the open wheel the request is for when its new text is the name alone, else 0 */
/* The game rebuilds its text now and then (console 2026-12-07: the captured object's memory held other data after some
   rests, and the wheel showed "Thrillbilly Mud Club Radio" with no song and no hint): the wheel then gets a new object
   for key 0xFD094486. Arm the one-shot capture again, so the next wheel view of Custom finds it and writes "Custom" into
   it, as at the first view. Only when the object stays wrong for 10 s while the game runs: while the console
   sleeps, the object reads wrong for a moment and is fine again after the wake (console 2026-12-07). The game
   runs while the inject cave's call count (RS +0x30) keeps moving; a second without it starts the 10 s again.
   Wrong = gone (empty, unreadable, not the text class, no string), or holding another text after it had worked (the
   game reused it); one that never held Custom's name is left alone as before. Only while the site is the names jump,
   at most every 10 s, 30 times per game. */
static uint64_t g_lbl_good, g_lbl_lost; static uint32_t g_lbl_calls; static int g_lbl_rearms, g_lbl_bad, g_lbl_blips;
static int64_t g_lbl_rearm_t, g_lbl_live_t, g_lbl_ran_t, g_lbl_seen_t;
static void ri_label_lost(uint64_t obj, const char *why) {
    int64_t now = now_ms(); uint32_t calls = 0;
    phys_rw(g_base + RADIO_STATE + 0x30, &calls, 4, 0);
    g_lbl_bad++;
    if (now - g_lbl_seen_t > 1000) g_lbl_live_t = 0;             /* no check for a second: the payload was suspended too */
    g_lbl_seen_t = now;
    if (calls != g_lbl_calls) { g_lbl_calls = calls; g_lbl_ran_t = now; }
    if (now - g_lbl_ran_t > 1000) { g_lbl_live_t = 0; return; }   /* the game has not run for a second */
    if (!g_lbl_live_t) g_lbl_live_t = now;
    if (now - g_lbl_live_t < 10000) return;
    if (obj != g_lbl_lost) { g_lbl_lost = obj; lg("Radio inject: wheel label object %llx %s", (unsigned long long)obj, why); }
    uint8_t site[8];
    if (g_lbl_rearms >= 30 || now - g_lbl_rearm_t < 10000 || phys_rw(g_base + CAP_SITE, site, 8, 0) || memcmp(site, CAP_SITE_PAY, 8)) return;
    g_lbl_rearm_t = now; g_lbl_bad = 0; g_lbl_live_t = 0;
    lg("Radio inject: arming the name capture again (%d of 30)", ++g_lbl_rearms);
    rc_cap_install();
}
static void ri_label_fine(uint64_t obj) {     /* the label works with this object */
    if (g_lbl_bad && g_lbl_blips < 10) {
        g_lbl_blips++; lg("Radio inject: wheel label object %llx read wrong %d time(s), fine again", (unsigned long long)obj, g_lbl_bad);
    }
    g_lbl_bad = 0; g_lbl_live_t = 0; g_lbl_good = obj; g_lbl_lost = 0;
}
/* Station list rebuilt (#269): ri_unlock arms the capture again, and the capture cave writes "Custom" into the string of
   the object the wheel asks for. While that is still the object the label works with, its string is one of our buffers,
   so the first wheel view after the rebuild showed "Custom". Such an object is kept as it is, with no new capture. An
   object that reads wrong (the #215 re-arm) never passes these checks. */
static int rc_cap_reuse(void) {
    uint64_t obj = g_lbl_good, vt = 0, str = 0; uint32_t one = 1;
    if (!obj || obj != g_lbl_obj || rc_rd(obj, &vt, 8) || vt != g_base + GAME_TEXT_VTABLE || rc_rd(obj + 8, &str, 8) ||
        (str != g_base + RI_LBL_A && str != g_base + RI_LBL_B)) return 0;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 1) || phys_rw(g_base + CAP_RES + 8, &one, 4, 1)) return 0;
    g_rc_cap = 2;
    lg("Radio: name object %llx still carries our label: kept, no new capture", (unsigned long long)obj);
    return 1;
}
#include "held_text.h"
static void ri_label(void) {
    if (g_rc_cap != 2) return;   /* folder names: ri_tick loads them once folders.txt is ready; "Custom" until then */
    uint64_t obj = 0, vt = 0, str = 0, a = g_base + RI_LBL_A, b = g_base + RI_LBL_B;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 0)) return;
    if (!obj || rc_rd(obj, &vt, 8)) { ri_label_lost(obj, "is gone (unreadable): the game rebuilt its text"); return; }
    if (vt != g_base + GAME_TEXT_VTABLE || rc_rd(obj + 8, &str, 8) || !str) {
        ri_label_lost(obj, "is no text object any more: the game rebuilt its text"); return;
    }
    int mine = str == a || str == b;
    if (obj != g_lbl_obj) { g_lbl_obj = obj; g_lbl_orig = 0; g_lbl_last[0] = 0; }
    if (!mine) {   /* take the object only while it still holds the hidden station's own name: if the game reused it for
                      another text (mixed wheel names, user 2026-12-03), writing would put "Custom" on that other name */
        static const char want[] = "Thrillbilly Mud Club Radio"; char cur[sizeof want] = {0}; static uint64_t warned;
        int rr = rc_rd(str, cur, sizeof want - 1);   /* its own name, or "Custom" written into it in place (rc_cap_poll) */
        if (rr || !label_text_is_custom(cur, sizeof cur)) {
            if (warned != str) {
                warned = str;
                lg("Radio inject: wheel label object %llx now holds another text (%s; string %llx): not Custom's, not written", (unsigned long long)obj, text_id(cur), (unsigned long long)str);
            }
            if (obj == g_lbl_good) ri_label_lost(obj, "was reused for another text");
            return;
        }
        g_lbl_orig = str; g_lbl_last[0] = 0;
        lg("Radio inject: wheel label object %llx (string %llx)", (unsigned long long)obj, (unsigned long long)str);
    }
    ri_label_fine(obj);
    /* The On flag alone can stay set in a silent car (see radio_stall.h). */
    uint64_t ro = 0, em = 0; uint8_t on = 0; char song[RADIO_SONG_SIZE] = {0}, t[RI_LBL_N], now[RI_LBL_N];
    enum radio_signal signal = RADIO_UNKNOWN; uint8_t tf[2];
    /* Not judged while the game is paused: the pause menu takes the emitter away, and the song would be gone from a wheel opened right after it. */
    if (!rc_rd(g_base + UI_TIME_FLAGS, tf, 2) && !tf[1] && !rc_rd(g_base + RADIO_OBJECT, &ro, 8) && ro && !rc_rd(ro + 0x1008, &on, 1) &&
        (!on || !rc_rd(ro + 0xF90, &em, 8))) signal = radio_signal(on, !!em);
    radio_observe(&g_display, signal, now_ms());
    if (signal == RADIO_UNKNOWN) return;
    /* Keep the old title while an Off is pending, even if the player
       clears its text first. Commit the station-only redraw just once. */
    if (g_display.show_song && signal != RADIO_ACTIVE && g_lbl_last[0]) return;
    if (g_display.show_song && phys_rw(g_base + RADIO_SONG, song, sizeof song - 1, 0)) return;
    /* station name (#269): the current folder's name from folders.txt (station.txt, else the folder's own name), cut as
       the player cuts it (22 bytes, whole UTF-8 characters, no "~", which the game reads as a code); "Custom" if none */
    char name[23]; const char *nm = g_fic_name[g_fold][0] ? g_fic_name[g_fold] : "Custom"; size_t m = strlen(nm);
    if (m > 22) { m = 22; while (m && ((unsigned char)nm[m] & 0xC0) == 0x80) m--; }
    for (size_t i = 0; i < m; i++) name[i] = nm[i] == '~' ? '-' : nm[i];
    name[m] = 0;
    if (g_display.show_song && song[0]) {          /* R2 / L2 hint with the game's own glyphs (lowbit's label) */
        /* With more than one playlist (folders with songs; L3 in the wheel switches, rc_pad) the hint also says so and
           which one plays: "L3 Playlist 2/4" (INPUT_SCRIPT_LS, the L3 glyph, sits in the game's input name table next
           to INPUT_SCRIPT_LT / RT). The station line above already names the playlist. One playlist: no L3 hint. */
        int np = 0, cur = 0;
        for (int k = 0; k < g_fic_n; k++) if (g_fic_songs[k]) { np++; if (k == g_fold) cur = np; }
        char hint[112];
        if (np > 1 && cur) snprintf(hint, sizeof hint, "~n~~n~~INPUT_SCRIPT_LT~ ~INPUT_SCRIPT_RT~ Skip song   ~INPUT_SCRIPT_LS~ Playlist %d/%d", cur, np);
        else snprintf(hint, sizeof hint, "~n~~n~~INPUT_SCRIPT_LT~ ~INPUT_SCRIPT_RT~ Skip song");   /* empty line: buttons apart from the song */
        /* the player writes the lines itself (playlist.h, radio_title): station or folder ~n~ title, on one or two lines [~n~ artist]. With one folder its
           station line is always "Custom", so ours goes there; with several, the player's line stays (it names the folder
           its song is from while a folder switch is under way). An older player wrote one line "Artist - Title" without
           a ~n~: the station goes on top. */
        const char *line = strstr(song, "~n~");
        if (!line || g_fic_n == 1) snprintf(t, sizeof t, "%s~n~%s", name, line ? line + 3 : song);
        else snprintf(t, sizeof t, "%s", song);
        /* never more lines than a short title has: with four above the buttons the empty one goes */
        int breaks = 0;
        for (const char *at = t; (at = strstr(at, "~n~")); at += 3) breaks++;
        if (breaks > 2) memmove(hint, hint + 3, strlen(hint + 3) + 1);
        size_t hl = strlen(hint), room = RI_LBL_N - 1 - hl, n = strlen(t);
        if (n > room) { n = room; while (n && ((unsigned char)t[n] & 0xC0) == 0x80) n--; while (n && t[n - 1] == '~') n--; }
        memcpy(t + n, hint, hl + 1);
    } else snprintf(t, sizeof t, "%s", name);
    size_t l = strlen(g_lbl_last) + 1;                 /* the bss clear or the capture cave wrote over our text: again */
    if (mine && g_lbl_last[0] && (rc_rd(str, now, l) || memcmp(now, g_lbl_last, l))) g_lbl_last[0] = 0;
    if (!strcmp(t, g_lbl_last)) return;
    uint64_t buf = str == a ? b : a;
    if (phys_rw(buf, t, strlen(t) + 1, 1) || rc_wr(obj + 8, &buf, 8)) { lg("Radio inject: wheel label write failed"); return; }
    strcpy(g_lbl_last, t);
    if (mine) phys_rw(str, t, strlen(t) + 1, 1);      /* the old buffer too: a view still holding the old pointer shows the
                                                          new song, not the previous one (flicker, console 2026-12-03) */
    int held = mine ? 0 : held_text_move(RI_HASH, str, buf);   /* a view from before our label holds the game's string */
    if (g_own_gone) return;
    lg("Radio inject: wheel label written (%s)%s", text_id(t), held ? ", in the open wheel too" : "");
    lv_label_changed(t);
    if (held && strstr(t, "~n~")) { g_lv_req = 1; g_lv_req_t = now_ms(); }   /* it is drawn anew only when it is asked for again */
    snprintf(g_lv_prev, sizeof g_lv_prev, "%s", t);
}
/* Station bitmap (own block RI_BM, ri.c v2): every station sound id marked here gets our music in the inject cave, besides
   RS.target. Used by the live label hop (the neighbour plays our song during the hop = no blip of its own music) and by
   the folder stations. A local copy; written whole when it changes and checked again every second (the own block is
   new at every game start). */
#define RI_BM 0xE802C00u
static uint8_t g_rbm[128]; static int g_rbm_dirty = 1; static int64_t g_rbm_chk;
static void rbm_set(uint32_t id, int on) {
    if (id >= 1024) return;
    uint8_t b = g_rbm[id >> 3], m = (uint8_t)(1u << (id & 7)), nb = on ? (uint8_t)(b | m) : (uint8_t)(b & ~m);
    if (nb != b) { g_rbm[id >> 3] = nb; g_rbm_dirty = 1; }
}
static void rbm_sync(void) {
    int64_t now = now_ms();
    if (!g_rbm_dirty && now - g_rbm_chk < 1000) return;
    g_rbm_chk = now;
    uint8_t cur[128];
    if (!g_rbm_dirty && !phys_rw(g_base + RI_BM, cur, sizeof cur, 0) && !memcmp(cur, g_rbm, sizeof cur)) return;
    if (!phys_rw(g_base + RI_BM, g_rbm, sizeof g_rbm, 1)) g_rbm_dirty = 0;
}
static uint32_t g_lv_mute = 0xFFFF; static int64_t g_lv_mute_end; static int g_lv_blankhop;   /* the hop station's sound id while it plays our song */
static void lv_mute(uint64_t st) {
    uint16_t id = 0xFFFF;
    if (g_lv_mute != 0xFFFF) { rbm_set(g_lv_mute, 0); g_lv_mute = 0xFFFF; }
    if (st && !rc_rd(st + 8, &id, 2) && id != 0xFFFF && id != (uint16_t)g_ri_target) { g_lv_mute = id; rbm_set(id, 1); }
    if (g_ri_blank == 1 && st && !phys_rw(g_base + RI_BLANK_HOP, &st, 8, 1)) g_lv_blankhop = 1;   /* no song line for it while the hop runs */
    g_lv_mute_end = 0;
    rbm_sync();
    lg("Radio live label: hop station sound id %u plays our song", g_lv_mute);
}
/* unmute the hop station and clear the blank cave's hop word (its song line back); also when the station list is
   rebuilt */
static void lv_hop_clear(void) {
    if (g_lv_mute != 0xFFFF) { rbm_set(g_lv_mute, 0); g_lv_mute = 0xFFFF; rbm_sync(); }
    if (g_lv_blankhop) { uint64_t z = 0; if (!phys_rw(g_base + RI_BLANK_HOP, &z, 8, 1)) g_lv_blankhop = 0; }
}
static void lv_unmute_tick(void) {      /* 1.5 s after the hop ended; at once when the player is on that station by choice */
    if (g_lv_mute == 0xFFFF) { lv_hop_clear(); return; }   /* only a hop word left whose write failed */
    int64_t now = now_ms();
    if (!g_lv_mute_end) g_lv_mute_end = now + 1500;
    uint64_t ro = 0, c = 0; uint16_t id = 0xFFFF;
    if (!rc_rd(g_base + RADIO_OBJECT, &ro, 8) && ro && !rc_rd(ro + 0xF68, &c, 8) && c && !rc_rd(c + 8, &id, 2) && id == g_lv_mute) g_lv_mute_end = now;
    if (now < g_lv_mute_end) return;
    lv_hop_clear();
    lg("Radio live label: hop station back to its own music");
}
/* Live label (RADIO-INJECT.md sec. 8). Method from lowbit's viradio (PR #122, label.c label_refresh, reused with the
   user's permission): the wheel builds a station's label only on a selection change, which it queues as a script event
   for listener 0x2C790E9C in the queued-script-event manager [RVA 0xE684FF0] (+0x10 lock, +0x30 bucket count low 28 bits,
   +0x38 buckets of 0x210 B: 16 control bytes + 16 entries {u64 key, u32 cap, u32 count, u32 head, u32 pad, u64 ring of
   24-B events}; dispatcher 0x512E740 pops ring[head], head = (head + 1) % cap, count-- under the lock [seen]). Event
   {u32 0x984750E7, u32 index in radio +0x40, u64 list 0x0D2342B225F3C684, u32 0, u32 7}. The script ignores a selection
   of the index it already has, so: select the neighbour, then Custom again (~0.25 s; the neighbour is heard that long).
   Safer than the PR (lowbit's note: a player move during the hop could leave the wheel one selection behind):
   - starts only with the wheel open on Custom for 400 ms, the queue empty with its head unchanged for 400 ms (no wheel
     move), the pad held word unchanged 300 ms, L2 / R2 released, right stick centred (pad +0x40 / +0x44), and the
     wheel's OWN last event (ring[head - 1]) = radio list + Custom's index (= the highlight is on Custom);
   - each write: queue re-read (count 0, same head / cap / ring), slot written, re-read (still count 0) before count = 1,
     then our event checked in its slot; any difference = the wheel pushed: our event is not used / theirs stands;
   - Custom goes back in only when no event of the wheel's own came; a foreign event = the player moved: their choice
     stands (the script follows it; our second event never comes after it). Neighbour event not served in 2 s = taken
     back out of the queue (count 0 again), never left to fire later;
   - verify: radio on the station of the wheel's last own event (W)? If not, ONE heal event for W, checked; still wrong =
     off for this game;
   - at most one hop per label text, 0.7 s apart; 2 failures = off for this game. Any read failing = nothing written.
   v2: the hop station plays OUR song while the hop runs (station bitmap, ri.c v2) and shows no song line (blank2.asm), so
   nothing of that station is heard or seen. Both events go in one write. On by default; radio.txt live_label=0 = off. */
#define LV_LISTEN 0x2C790E9Cull
#define LV_PAD_RX (PAD0 + 0x40u)               /* +0x40 RX, +0x44 RY floats */
#define LV_SELECT 0x984750E7u
#define LV_LIST   0x25F3C684u                    /* low half of the event's list value; the high half changes per launch (console 2026-12-03: 0x282C0DFC / lowbit 0x0D2342B2) */
/* queue slot [seen, runs\lvbug\LVBUG.md]: +0 u32 key (+4 junk), +8 cap, +0xC count, +0x10 head (pop), +0x14 TAIL (push:
   the game's push 0x32643F0 writes ring[tail], tail = (tail + 1) % cap, count + 1). Healthy: (head + count) % cap == tail.
   Before 2026-12-04 our push never moved tail (lowbit's PR the same): head ran ahead of tail for the rest of the game and
   the wheel popped old events = wrong station names (console: head 0 tail 4 count 0; head = tail fixed the names live). */
typedef struct { uint64_t key; uint32_t cap, count, head, tail; uint64_t ring; } lv_q;
typedef struct { uint32_t id, index; uint64_t list; uint32_t zero, arg; } lv_ev;
static int g_lv_cfg = -1, g_lv_off;              /* radio.txt live_label (read once per game); 1 = off for this game */
static struct {
    int stage, fails, heal; int64_t t, open_t, pad_t, q_t, last_hop;
    uint32_t pad_last, q_head, q_cap, head0, idx, other;
    uint64_t entry, ring, neighbour, list; char done_for[RI_LBL_N];   /* list = the wheel's own value, copied */
} g_lv;
static uint64_t g_rw_list;                       /* the list value of the wheel's last station selection, kept when the queue has lost it */
static void lv_reset(void) {
    memset(&g_lv, 0, sizeof g_lv);
    memset(&g_display, 0, sizeof g_display);
    g_lv_cfg = -1; g_lv_off = 0; g_lv_req = 0; g_lv_station_cb = 0; g_lv_prev[0] = 0; g_rw_list = 0;
}
static int lv_cfg(void) {
    if (g_lv_cfg >= 0) return g_lv_cfg;
    /* default 2 (console 2026-12-04: the same-station refresh is smooth, ~65 ms, names stay right with the tail fix);
       radio.txt live_label=0 off, 1 = the old neighbour hop */
    FILE *f = fopen(RADIO_DIR "/radio.txt", "r"); char l[128];
    g_lv_cfg = 2;
    /* 1 = hop via the neighbour station; 2 = one "focus Custom" event for Custom itself (no hop, no flicker; test
       2026-12-04: the game's own list code re-sends focus for the current index to refresh, LVBUG.md) */
    if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "live_label=", 11)) { int v = atoi(l + 11); g_lv_cfg = v == 1 || v == 2 ? v : 0; } fclose(f); }
    lg("Radio live label: %s (radio.txt live_label=%d)", g_lv_cfg == 2 ? "on, same-station refresh" : g_lv_cfg ? "on, hop" : "off", g_lv_cfg);
    return g_lv_cfg;
}
/* The label's text was written. A new song asks for a redraw of the open wheel (from the name alone only in mode 2, else the first song after
   tuning in showed only once the wheel was opened again, #277), and so does the name alone after the radio went off. Do not carry a
   pending title into Off or a pending station redraw into the next wheel. */
static void lv_label_changed(const char *text) {
    enum radio_refresh request = radio_refresh_for(&g_display, lv_cfg(), g_rw_cb, g_lv_prev, text);
    g_lv_station_cb = request == REFRESH_STATION ? g_rw_cb : 0;
    g_lv_req = request != REFRESH_NONE;
    if (!g_lv_req) return;
    if (g_lv_station_cb || !strstr(g_lv_prev, "~n~")) g_lv.done_for[0] = 0;
    g_lv_req_t = now_ms();
}
/* the label listener's queue entry; 0 = not found / not sane */
static uint64_t lv_queue(lv_q *q) {
    uint64_t mgr = 0, tab = 0; uint32_t n = 0;
    if (rc_rd(g_base + LV_EVENTS, &mgr, 8) || !mgr || rc_rd(mgr + 0x38, &tab, 8) || !tab || rc_rd(mgr + 0x30, &n, 4)) return 0;
    n &= 0xFFFFFFF;
    for (uint32_t b = 0; b < n && b < 64; b++) {
        uint8_t bk[0x210];
        if (rc_rd(tab + b * 0x210ull, bk, sizeof bk)) return 0;
        for (int s = 0; s < 16; s++) {
            memcpy(q, bk + 0x10 + s * 0x20, sizeof *q);
            /* console 2026-12-04: only the low 32 bits are the key; the high half held 0x10 this game (0x102c790e9c) */
            if (bk[s] < 0x80 && (uint32_t)q->key == (uint32_t)LV_LISTEN)
                return q->cap && q->cap <= 64 && q->ring && q->head < q->cap && q->count <= q->cap ? tab + b * 0x210ull + 0x10 + s * 0x20ull : 0;
        }
    }
    return 0;
}
/* the wheel's station list; Custom's index or -1 */
static int lv_stations(uint64_t *st, uint32_t *wheel) {
    uint64_t ro = 0; *wheel = 0;
    if (rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro || rc_rd(ro + 0x964, wheel, 4) || *wheel < 2 || *wheel > 64 ||
        rc_rd(ro + 0x40, st, *wheel * 8ull)) { *wheel = 0; return -1; }
    for (uint32_t i = 0; i < *wheel; i++) if (st[i] == g_ri_st) return (int)i;
    return -1;
}
/* #139 (lowbit, PR #174): Custom highlighted in the radio wheel, from the wheel's own events in its queue. Opening the
   wheel queues {tab, entry}, a tab change {tab, entry}, L1 / R1 {entry}: LV_SELECT events with list low half 0x77D5B725
   (tab) or LV_LIST (entry; on the RADIO tab its index in the station list +0x40). The ring keeps only the last cap events,
   and other events (X = radio on / off, the weapon wheel) push ours out, so every poll applies the whole ring oldest to
   newest on top of the last result: a tab event clears the entry, an entry event sets it. Cleared while the wheel is
   closed. */
#define RW_TAB 0x77D5B725u
static int wheel_custom_entry(void) {
    lv_q q; lv_ev ev[64]; uint64_t st[64]; uint32_t wheel = 0;
    if (lv_queue(&q) && !rc_rd(q.ring, ev, q.cap * sizeof ev[0]))
        for (uint32_t k = 0; k < q.cap; k++) {
            const lv_ev *e = &ev[(q.head + q.count + k) % q.cap];
            if (e->id != LV_SELECT) continue;
            if ((uint32_t)e->list == RW_TAB) g_rw_entry = -1;
            else if ((uint32_t)e->list == LV_LIST) { g_rw_entry = (int)e->index; g_rw_list = e->list; }
        }
    int idx = lv_stations(st, &wheel);
    return idx >= 0 && g_rw_entry == idx;
}
/* newest station selection in the ring (an X press queues 0xB841988C after it: lowbit, PR #175); 0 = found */
static int lv_last_sel(const lv_q *q, lv_ev *out) {
    for (uint32_t k = 1; k <= q->cap; k++) {
        lv_ev e; if (rc_rd(q->ring + (uint64_t)((q->tail + q->cap - k) % q->cap) * sizeof e, &e, sizeof e)) return -1;
        if (e.id == LV_SELECT && (uint32_t)e.list == LV_LIST) { *out = e; return 0; }
    }
    return -1;
}
static uint64_t lv_cur(void) { uint64_t ro = 0, c = 0; if (rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro || rc_rd(ro + 0xF68, &c, 8)) return 0; return c; }
/* one event into the EMPTY queue at head: 0 = ours is in (pending or taken), -1 = nothing done, -2 = the wheel pushed too */
static int lv_put(uint32_t index, uint32_t head, uint32_t cap) {
    lv_q q; uint64_t e = lv_queue(&q);
    if (!e || e != g_lv.entry || q.count || q.head != head || q.tail != head || q.cap != cap || q.ring != g_lv.ring) return -1;
    lv_ev ev = { LV_SELECT, index, g_lv.list, 0, 7 }, chk; uint32_t one = 1, nt = (head + 1) % cap;
    uint64_t slot = q.ring + (uint64_t)head * sizeof ev;              /* = ring[tail] (healthy, empty queue) */
    if (rc_wr(slot, &ev, sizeof ev)) return -1;                   /* slot first: the dispatcher reads it only once count = 1 */
    if (lv_queue(&q) != e || q.count || q.head != head || q.tail != head) return -1;   /* the wheel pushed meanwhile */
    if (rc_wr(e + 0x14, &nt, 4) == -1) return -1;                 /* tail + 1, like the game's push */
    if (rc_wr(e + 12, &one, 4) == -1) return -1;                  /* -2 = read back differs (taken already): checked below */
    if (lv_queue(&q) != e || rc_rd(slot, &chk, sizeof chk) || memcmp(&chk, &ev, sizeof ev)) return -2;
    if (!((q.count == 1 && q.head == head) || (!q.count && q.head == (head + 1) % cap))) return -2;
    return 0;
}
/* our pending event out again (count 1 -> 0) while it is still the only one, unserved; 0 = taken out */
static int lv_retract(uint32_t head) {
    lv_q q; lv_ev chk; uint32_t zero = 0;
    if (lv_queue(&q) != g_lv.entry || q.count != 1 || q.head != head ||
        rc_rd(q.ring + (uint64_t)head * sizeof chk, &chk, sizeof chk) || chk.id != LV_SELECT || chk.index != g_lv.other) return -1;
    proc_rw(g_pid, g_lv.entry + 12, &zero, 4, 1);
    proc_rw(g_pid, g_lv.entry + 0x14, &head, 4, 1);   /* tail back too */
    return lv_queue(&q) == g_lv.entry && !q.count && q.head == head && q.tail == head ? 0 : -1;
}
static int lv_input_idle(int64_t now) {
    uint32_t h = 0; float rs[2] = {0};
    if (rc_rd(g_base + PAD0_HELD, &h, 4) || rc_rd(g_base + LV_PAD_RX, rs, 8)) { g_lv.pad_t = now; return 0; }
    (void)rs;   /* v3b: the stick may stay pushed toward Custom (the wheel's own selection; a move of the highlight is
                   caught by the queue / last-event checks); only buttons count, L2 / R2 must be up */
    if (h != g_lv.pad_last || (h & 3)) { g_lv.pad_last = h; g_lv.pad_t = now; }
    return now - g_lv.pad_t >= 150;                 /* v4: no button change for 0.15 s */
}
static void lv_fail(const char *why) {
    lg("Radio live label: %s", why);
    g_lv.stage = 0;
    if (++g_lv.fails >= 2 && !g_lv_off) { g_lv_off = 1; lg("Radio live label: off for this game (2 failures)"); }
}
static void lv_to_verify(int64_t now, const char *why) {
    if (why) lg("Radio live label: %s", why);
    /* mode 2 sent a focus event for Custom itself: no hop to check or heal, and in a passenger seat the radio's station
       pointer is not Custom, so the check would "heal" a selection that is right and then turn the label off (#277) */
    if (g_lv.idx == g_lv.other) { g_lv.stage = 0; return; }
    g_lv.stage = 3; g_lv.t = now;
}
/* every 50 ms (game loop), Custom by radio inject only */
static void lv_tick(void) {
    if (!g_game || g_rc_state != 2 || g_ri != 1 || !g_ri_st) { g_lv_req = 0; g_lv.stage = 0; return; }
    rbm_sync();
    if (!g_lv.stage) lv_unmute_tick();
    if (g_lv_off || !lv_cfg()) { g_lv_req = 0; g_lv.stage = 0; return; }
    int64_t now = now_ms();
    uint32_t station_cb = g_lv_req && lv_cfg() == 2 ? g_lv_station_cb : 0;
    int open = wheel_on_custom(lv_cfg() == 1, station_cb), idle = lv_input_idle(now);   /* mode 2 sends no hop: the highlight is enough (#277) */
    if (station_cb && !open) {               /* on again or unreadable: it waits, off may come back before the song does. Closed or moved on: over */
        if (g_rw_cb == station_cb && wheel_custom_entry()) g_lv_req_t = now;
        else g_lv_req = 0;
    }
    if (!open) g_lv.open_t = now;
    lv_q q; uint64_t e = lv_queue(&q);
    {   /* guard (2026-12-04): empty queue with head != tail = broken by an old push (ours before this fix, or an earlier
           payload in this game): head = tail, only when the same values were seen on the previous tick too (50 ms) */
        static uint64_t ge; static uint32_t gh, gt; static int gseen;
        if (e && !q.count && q.cap && q.cap <= 64 && q.head != q.tail && q.tail < q.cap) {
            if (gseen && ge == e && gh == q.head && gt == q.tail) {
                uint32_t t = q.tail; int r = proc_rw(g_pid, e + 0x10, &t, 4, 1);
                lg("Radio live label: wheel queue repaired (head %u -> tail %u) rc %d", q.head, q.tail, r);
                gseen = 0; e = lv_queue(&q);
            } else { gseen = 1; ge = e; gh = q.head; gt = q.tail; }
        } else gseen = 0;
    }
    if (!e || q.count || q.head != g_lv.q_head || q.cap != g_lv.q_cap) { g_lv.q_t = now; if (e) { g_lv.q_head = q.head; g_lv.q_cap = q.cap; } }
    uint64_t st[64]; uint32_t wheel = 0; lv_ev last;
    if (g_lv.stage == 0) {
        if (!g_lv_req) return;
        if (now - g_lv_req_t > 5000 || (!open && now - g_lv_req_t > 600)) { g_lv_req = 0; return; }   /* not shown now: built fresh on the next view */
        if (!open || now - g_lv.open_t < 150 || !idle || !e || now - g_lv.q_t < 150 || now - g_lv.last_hop < 600) {   /* v4: 0.15 s / 0.15 s / 0.6 s (tail fixed) */
            static int64_t why_for;                   /* once per request, after 1.5 s: which rule holds the hop back */
            if (now - g_lv_req_t > 1500 && why_for != g_lv_req_t) {
                why_for = g_lv_req_t;
                lg("Radio live label: waiting: wheel on Custom %d (%lld ms), buttons quiet %d, queue %d (quiet %lld ms: count %u head %u cap %u), since last hop %lld ms",
                   open, (long long)(now - g_lv.open_t), idle, e != 0, (long long)(now - g_lv.q_t), q.count, q.head, q.cap, (long long)(now - g_lv.last_hop));
            }
            return;
        }
        if (!strcmp(g_lbl_last, g_lv.done_for)) { g_lv_req = 0; return; }
        int idx = lv_stations(st, &wheel);
        if (idx < 0) { g_lv_req = 0; return; }
        if (lv_last_sel(&q, &last)) {             /* X pressed a few times: its events pushed the selection out of the queue. The highlight is known (open) */
            if (lv_cfg() != 2 || !g_rw_list) { g_lv_req = 0; return; }
            last = (lv_ev){ .id = LV_SELECT, .index = (uint32_t)g_rw_entry, .list = g_rw_list };
        }
        if (last.id != LV_SELECT || (uint32_t)last.list != LV_LIST || last.index != (uint32_t)idx) {
            lg("Radio live label: wheel's last event %08x idx %u list %016llx is not Custom (%d): no hop",
               last.id, last.index, (unsigned long long)last.list, idx);
            g_lv_req = 0; return;
        }
        uint32_t other = lv_cfg() == 2 ? (uint32_t)idx : (uint32_t)idx + 1 < wheel ? (uint32_t)idx + 1 : (uint32_t)idx - 1;
        g_lv_req = 0;
        if (!st[other]) return;
        g_lv.list = last.list; g_lv.entry = e; g_lv.ring = q.ring; g_lv.head0 = q.head; g_lv.idx = (uint32_t)idx; g_lv.other = other; g_lv.neighbour = st[other];
        g_lv.heal = 0; g_lv.last_hop = now; snprintf(g_lv.done_for, sizeof g_lv.done_for, "%s", g_lbl_last);
        if (other != (uint32_t)idx) lv_mute(st[other]);   /* before the event: the neighbour never plays its own song */
        int r = lv_put(other, q.head, q.cap);      /* v3: one event at a time again, like the PR (the one-write v2 is
                                                      suspected in the mixed names/icons, console 2026-12-03) */
        if (r == -1) { lg("Radio live label: queue changed before the write: no hop"); g_lv_mute_end = now; return; }
        if (r == -2) { lv_to_verify(now, "the wheel pushed during the write: checking it"); return; }
        g_lv.stage = other == (uint32_t)idx ? 4 : 1; g_lv.t = now;
        if (g_lv.stage == 4) lg("Radio live label: focus event for Custom %u (no hop)%s", (unsigned)idx, station_cb ? " station only" : "");
        else lg("Radio live label: hop to station %u (Custom %u)", other, (unsigned)idx);
        return;
    }
    if (!e || e != g_lv.entry || q.ring != g_lv.ring || q.cap != g_lv.q_cap) { lv_fail("queue moved during the hop: stopped"); return; }
    uint32_t cap = q.cap, h1 = (g_lv.head0 + 1) % cap, h2 = (g_lv.head0 + 2) % cap;
    uint64_t cur = lv_cur();
    if (g_lv.stage == 4) {                        /* mode 2: our one event for Custom pending or taken */
        int pend = q.count == 1 && q.head == g_lv.head0, taken = !q.count && q.head == h1;
        if (taken) { lg("Radio live label: focus event served (%lld ms)", (long long)(now - g_lv.t)); g_lv.stage = 0; g_lv.fails = 0; return; }
        if (!pend) { lv_to_verify(now, "the player moved the wheel: their choice stands"); return; }
        if (now - g_lv.t > 2000) { if (!lv_retract(g_lv.head0)) lv_fail("focus event not served in 2 s: taken back out"); else lv_to_verify(now, "focus event not served in 2 s"); }
        return;
    }
    if (g_lv.stage == 1) {                        /* ours (the neighbour) pending or taken, nothing else may have come */
        int pend = q.count == 1 && q.head == g_lv.head0, taken = !q.count && q.head == h1;
        if (!pend && !taken) { lv_to_verify(now, "the player moved the wheel during the hop: their choice stands"); return; }
        if (pend) {
            if (now - g_lv.t <= 2000) return;
            if (!lv_retract(g_lv.head0)) lv_fail("the neighbour's event was not served in 2 s: taken back out");
            else lv_to_verify(now, "the neighbour's event was not served in 2 s and could not be taken back");
            return;
        }
        if (cur != g_lv.neighbour && now - g_lv.t < 1000) return;      /* wait for the retune (or 1 s) */
        if (!idle && now - g_lv.t < 2000) return;                       /* a quiet moment for the second event */
        if (lv_put(g_lv.idx, h1, cap)) { lv_to_verify(now, "the wheel moved before Custom went back: their choice stands"); return; }
        g_lv.stage = 2; g_lv.t = now;
        return;
    }
    if (g_lv.stage == 2) {                        /* ours (Custom) pending or taken */
        int pend = (q.count == 2 && q.head == g_lv.head0) || (q.count == 1 && q.head == h1), taken = !q.count && q.head == h2;
        if (!pend && !taken) { lv_to_verify(now, NULL); return; }       /* a wheel event after ours: checked */
        if (pend) { if (now - g_lv.t > 2000) lv_to_verify(now, "Custom's event not served in 2 s (it stays, it selects Custom)"); return; }
        if (cur == g_ri_st) { lg("Radio live label: label rebuilt (hop via %u, %lld ms)", g_lv.other, (long long)(now - g_lv.last_hop)); g_lv.stage = 0; g_lv.fails = 0; return; }
        if (now - g_lv.t >= 1000) lv_to_verify(now, NULL);
        return;
    }
    /* stage 3, verify: the wheel's highlight = its last event W (ring[head - 1]); the radio must be on station W */
    if (q.count) { if (now - g_lv.t > 3000) lv_fail("verify: the queue stays busy"); return; }
    if (now - g_lv.t < 300) return;
    lv_stations(st, &wheel);
    if (!wheel || lv_last_sel(&q, &last)) { lv_fail("verify: no radio selection in the queue"); return; }
    if (last.id != LV_SELECT || last.list != g_lv.list || last.index >= wheel) { lv_fail("verify: last event is not a radio selection (no heal)"); return; }
    if (cur == st[last.index]) { lg("Radio live label: verified, radio on the wheel's selection %u", last.index); g_lv.stage = 0; return; }
    if (now - g_lv.t < 1000) return;              /* a retune can take a moment */
    if (g_lv.heal) {
        g_lv_off = 1; g_lv.stage = 0;
        lg("Radio live label: radio %llx is not on the wheel's selection %u after a heal: off for this game", (unsigned long long)cur, last.index);
        return;
    }
    if (!idle) { if (now - g_lv.t > 4000) lv_fail("verify: no quiet moment for the heal"); return; }
    g_lv.heal = 1; g_lv.t = now;
    if (lv_put(last.index, q.head, cap)) { lv_fail("heal: queue changed"); return; }
    lg("Radio live label: heal: event for the wheel's selection %u (radio was %llx)", last.index, (unsigned long long)cur);
}
#endif
