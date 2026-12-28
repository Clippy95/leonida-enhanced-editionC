/* No Workout row: Jason and Lucia keep strength and cardio when they skip the gym. Data only. Included by vipatch.c.
   The way is reallydrained's No-Workout, cut from jamesst20's OpenLeonidaMenu. The game's script keeps a list of timers for each of them. When
   the one of strength or cardio has run out, a training session is lost, and below zero sessions a level. It then sets the timer anew, 48 to 120
   hours ahead. Here the end is moved a year ahead instead: scripts skip hours and days at once, and the script looks only after the skip.
   Only a timer that is in the list is moved. The script takes it out when a level is reached and puts it back after the cooldown. Levels, sessions
   and all other timers stay the game's. Off: any timer that far ahead gets 72 hours from now, whenever one is seen, so that a save made with the row on
   and loaded later loses the pause too. A safe start only reads: every row stands on off there, whatever the player chose. */
#ifndef LEONIDA_WORKOUT_H
#define LEONIDA_WORKOUT_H

#define GYM_HOUR 3600
#define GYM_DAY (24 * GYM_HOUR)
#define GYM_FAR (365 * GYM_DAY)
#define GYM_AGAIN (330 * GYM_DAY)  /* fewer than this left: moved again, about once in 30 hours of play */
#define GYM_OURS (30 * GYM_DAY)    /* the game itself never sets one this far ahead */
#define GYM_BACK (72 * GYM_HOUR)
#define GYM_EVERY 5                /* seconds between two looks */
enum { GYM_CARDIO, GYM_STRENGTH, GYM_BOTH };   /* the ids of the two timers */
#define GYM_IDS 11u                /* ids the script uses, each at most once in the list */

static const struct { const char *name; uint32_t owner; uint64_t save; } GYM_WHO[2] = {   /* save: the name their record has in a save */
    { "Jason", 0x072B3FF4u, 0x9FC29911CF4F0083ull }, { "Lucia", 0xD058819Fu, 0xA941457304A59CCFull },
};
struct gym_timer { int32_t end; uint32_t id; };          /* end: game time in seconds since 1970 */
struct gym {
    int32_t level[GYM_BOTH], sessions[GYM_BOTH];
    uint64_t at[GYM_BOTH];                               /* the timer in the game, 0 = not in the list */
    int32_t end[GYM_BOTH];
};
static struct { int known[2]; struct gym last[2]; long at; } g_gym;   /* this game, for the log; at: g_play_s at the last look */

static int gym_ptr(uint64_t at, uint64_t *p) { return phys_rw(at, p, 8, 0) || *p < 0x10000 || *p >> 47 ? -1 : 0; }
/* A script object by its reference: the pool in bits 0 to 3, the slot in bits 4 to 19. The top byte of a slot counts its users. */
static int gym_object(uint32_t ref, uint64_t *object) {
    uint64_t pools, slots, p = 0;
    uint32_t size = 0;
    if (gym_ptr(g_base + GYM_POOLS, &pools)) return -1;
    pools += 0x15A0 + (ref & 15) * 0x40;
    if (gym_ptr(pools + 8, &slots) || phys_rw(pools + 0x14, &size, 4, 0) || size < 8 || size > 64) return -1;
    if (phys_rw(slots + (uint64_t)(ref >> 4 & 0xFFFF) * size, &p, 8, 0)) return -1;
    *object = p & 0x00FFFFFFFFFFFFFFull;
    return *object < 0x10000 || *object >> 47 ? -1 : 0;
}
/* What saves this person's record is an object of the script that leads to the record (learned from gabeparra's gta6-phone-menu). */
static int gym_record(int who, uint64_t *record) {
    static struct { uint64_t name; uint32_t rest[6], ref, pad; } b[256];
    _Static_assert(sizeof b[0] == 0x28, "the game's list of what goes into a save");
    uint32_t n = 0, owner = 0;
    uint64_t list, p;
    if (phys_rw(g_base + GYM_SAVES, &n, 4, 0) || !n || n > 256 || gym_ptr(g_base + GYM_SAVES + 8, &list) || phys_rw(list, b, n * sizeof b[0], 0)) return -1;
    for (uint32_t i = 0; i < n; i++) {
        if (b[i].name != GYM_WHO[who].save) continue;
        if (gym_object(b[i].ref, &p) || gym_ptr(p + 0x28, &p) || gym_ptr(p + 8, &p) || gym_ptr(p + 0x28, record)) return -1;
        return phys_rw(*record + 8, &owner, 4, 0) || owner != GYM_WHO[who].owner ? -1 : 0;
    }
    return -1;
}
static int gym_read(int who, struct gym *g) {   /* 0 = there, and everything as we know it */
    uint64_t record, list, array;
    int32_t v[6];                               /* strength: level, points, sessions; cardio: the same */
    uint32_t n = 0, room = 0, seen = 0;
    struct gym_timer t[GYM_IDS];
    memset(g, 0, sizeof *g);
    if (gym_record(who, &record) || phys_rw(record + 0x1C, v, sizeof v, 0)) return -1;
    g->level[GYM_STRENGTH] = v[0]; g->sessions[GYM_STRENGTH] = v[2]; g->level[GYM_CARDIO] = v[3]; g->sessions[GYM_CARDIO] = v[5];
    for (int k = 0; k < GYM_BOTH; k++) if (g->level[k] < 0 || g->level[k] > 4 || g->sessions[k] < 0 || g->sessions[k] > 3) return -1;
    if (gym_ptr(record + 0x70, &list) || gym_ptr(list + 8, &array) || phys_rw(list + 0x10, &n, 4, 0) || phys_rw(array + 8, &room, 4, 0)) return -1;
    if (n > GYM_IDS || n > room || (n && phys_rw(array + 0x28, t, n * sizeof t[0], 0))) return -1;
    for (uint32_t i = 0; i < n; i++) {
        if (t[i].id >= GYM_IDS || seen >> t[i].id & 1 || (t[i].id < GYM_BOTH && t[i].end < 0)) return -1;
        seen |= 1u << t[i].id;
        if (t[i].id < GYM_BOTH) { g->at[t[i].id] = array + 0x28 + i * sizeof t[0]; g->end[t[i].id] = t[i].end; }
    }
    return 0;
}
static int gym_now(int32_t *now) {
    struct wf_clock c;
    if (phys_rw(g_base + WF_CLOCK, &c, sizeof c, 0) || c.year < 2000 || c.year > 2030 || c.month < 0 || c.month > 11 || c.day < 1 || c.day > 31) return -1;
    *now = (int32_t)wf_seconds(&c);
    return 0;
}
static int gym_due(const struct gym *g, int k, int32_t now, int on) { return g->at[k] && (on ? g->end[k] - now < GYM_AGAIN : g->end[k] - now > GYM_OURS); }
/* Moves this person's timers that are due. The script takes timers out and moves the others up, so its threads stand still from the look to the
   write: an end in the wrong timer could make a cooldown last a year. */
static int gym_move(int who, int on) {
    struct gym g;
    int32_t now, end;
    int due = 0, r = 0;
    if (gym_now(&now) || gym_read(who, &g)) return -1;
    for (int k = 0; k < GYM_BOTH; k++) due |= gym_due(&g, k, now, on);
    if (!due || g_only_tab) return 0;
    if (game_stop()) return -1;
    if (gym_now(&now) || gym_read(who, &g)) r = -1;
    end = now + (on ? GYM_FAR : GYM_BACK);
    for (int k = 0; !r && k < GYM_BOTH; k++) if (gym_due(&g, k, now, on)) r = phys_rw(g.at[k], &end, 4, 1);
    game_cont();
    if (!r) lg("No Workout: %s's timers moved %d hours ahead", GYM_WHO[who].name, (end - now) / GYM_HOUR);
    return r;
}
static int gmr_get(void) { int i = cfg_index("No workout"); return i < 0 ? -1 : g_on[i]; }
/* The switch is taken in any case. A record that cannot be read now (no save loaded, one of the two not in the story yet) follows in gym_tick. */
static int gmr_set(int v) {
    int i = cfg_index("No workout"), bad = 0;
    if (i < 0) return -1;
    g_on[i] = v;
    for (int who = 0; who < 2; who++) bad += gym_move(who, v) != 0;
    if (g_only_tab) lg("No Workout row: a safe start leaves the training timers as they are, it counts from the next start on");
    else if (bad) lg("No Workout row: the training of %s cannot be read now: looked at again in the game", bad == 2 ? "both" : "one of them");
    return 0;
}
static void gym_new_game(void) { memset(&g_gym, 0, sizeof g_gym); }
static const char *gym_left(const struct gym *g, int k, int32_t now, char *b, size_t n) {
    if (g->at[k]) snprintf(b, n, "%d h left", (g->end[k] - now) / GYM_HOUR); else snprintf(b, n, "no timer");
    return b;
}
/* Every few seconds in the game, not while a save loads: g_play_s stands still then, and the clock and the records come back one after the other.
   What they lost or gained is in the log with the row off too. */
static void gym_tick(void) {
    int32_t now;
    uint64_t ped = 0;
    int on = gmr_get() == 1, bad = 0, held = 0;
    if (g_play_s == g_gym.at || g_play_s % GYM_EVERY) return;
    g_gym.at = g_play_s;
    if (phys_rw(g_base + PLAYER_PED, &ped, 8, 0) || !ped) return;   /* a load began in this very second */
    for (int who = 0; who < 2; who++) {
        struct gym g, *l = &g_gym.last[who];
        char s[24], c[24];
        if (gym_move(who, on) || gym_now(&now) || gym_read(who, &g)) { bad++; continue; }
        if (!g_gym.known[who] || memcmp(g.level, l->level, sizeof g.level) || memcmp(g.sessions, l->sessions, sizeof g.sessions))
            lg("Training: %s strength level %d, session %d, %s; cardio level %d, session %d, %s", GYM_WHO[who].name,
               g.level[GYM_STRENGTH] + 1, g.sessions[GYM_STRENGTH], gym_left(&g, GYM_STRENGTH, now, s, sizeof s),
               g.level[GYM_CARDIO] + 1, g.sessions[GYM_CARDIO], gym_left(&g, GYM_CARDIO, now, c, sizeof c));
        g_gym.known[who] = 1; *l = g;
        for (int k = 0; k < GYM_BOTH; k++) held += g.at[k] && !gym_due(&g, k, now, 1);
    }
    if (!on) return;
    if (g_only_tab) check_value("No workout", CHECK_WAITS, "a safe start leaves the training timers as they are");
    else if (bad) check_value("No workout", CHECK_WAITS, "the training of %s cannot be read: not there yet, or not as we know it", bad == 2 ? "both" : "one of them");
    else check_value("No workout", CHECK_OK, "%d of 4 timers held far ahead, the others are not running", held);
}
#endif
