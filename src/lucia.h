/* Lucia's Look row: she is drawn with the face of Mandy or Vicky, two grown-up characters of the story. Data only. Included by vipatch.c.
   The game keeps lists of body pieces. A record says what a piece number draws: model, skin picture, head file. The six records here are
   Lucia's own, no other person uses them, and all three women share one body model, skeleton and way to walk. Two of them hold the same head: one
   set of her clothes has a head piece of its own. So 21 numbers in her records give her the other head, eyes, brows, lashes and first hair. She stays Lucia for the story and in a save, which holds piece numbers only. The skin
   of her body stays hers too: with Vicky's there was a hard edge at the neck.
   The game reads a record when it builds her: at a load and at a change of clothes. Nothing is written unless all 21 numbers are known. */
#ifndef LEONIDA_LUCIA_H
#define LEONIDA_LUCIA_H

enum { LU_LUCIA, LU_MANDY, LU_VICKY, LU_WOMEN, LU_MIX = LU_WOMEN };
enum { LU_HEAD, LU_EYES, LU_BROWS, LU_LASHES, LU_HAIR, LU_HEAD2, LU_PIECES };
static const uint32_t LU_PIECE[LU_PIECES] = { 0x202CC73Fu, 0xDDE93772u, 0xAACA11B0u, 0xD76E68C3u, 0xA0A8A4CAu, 0xB6693D58u };
/* Where a number is: a field of the record's first state (key = offset), a picture named in that state, or a file named in the record. */
enum { LU_FIELD, LU_PICTURE, LU_FILE };
static const struct { const char *what; int piece, kind; uint32_t size, key; uint64_t v[LU_WOMEN]; } LU_PLACE[] = {
    { "head skin", LU_HEAD, LU_FIELD, 8, 0x10, { 0x8EDB5664DA38C47Eull, 0xDD22D536FB38B8A8ull, 0xE492269A9EAF77A6ull } },
    { "head relief", LU_HEAD, LU_FIELD, 8, 0x18, { 0x953715153D75447Cull, 0x1E15A50629E7A7FEull, 0x59A5B5C1DE3AF095ull } },
    { "head wrinkles", LU_HEAD, LU_PICTURE, 8, 0x2633887Du, { 0x444C7C993F38AFF7ull, 0x7CD6EBC45CFB1011ull, 0x7CD6EBC45CFB1011ull } },
    { "head file 1", LU_HEAD, LU_FILE, 4, 0x1C114E61u, { 0x1A0130E1u, 0x66306975u, 0x4AEFA54Eu } },
    { "head file 2", LU_HEAD, LU_FILE, 4, 0x4BFD27DDu, { 0x1A0130E1u, 0x66306975u, 0x4AEFA54Eu } },
    { "head file 3", LU_HEAD, LU_FILE, 4, 0xFCB53480u, { 0x1D663ABFu, 0xE89DFD0Fu, 0x27E02802u } },
    { "head file 4", LU_HEAD, LU_FILE, 4, 0xEFE31ADCu, { 0x6A88BE19u, 0x19FF0220u, 0xCE6C00B8u } },
    { "head file 5", LU_HEAD, LU_FILE, 4, 0x2138FD87u, { 0x58D61AB4u, 0x635D14DBu, 0xE112A605u } },
    { "eyes", LU_EYES, LU_FIELD, 8, 0x08, { 0x8B77064D77DAEEDCull, 0x7C7874C4C84D6015ull, 0xD7DD122A1C5336C9ull } },
    { "eye picture", LU_EYES, LU_FIELD, 8, 0x10, { 0x429453B7A2EB9980ull, 0x307EEDD0F1687FBCull, 0x39E23C8D94A8E2A1ull } },
    { "brows", LU_BROWS, LU_FIELD, 8, 0x08, { 0x45F1A7AE9D081E38ull, 0x0FFD8813C681BE6Full, 0x6CD98656B784E365ull } },
    { "lashes", LU_LASHES, LU_FIELD, 8, 0x08, { 0x8EDB7A29D80DED8Dull, 0x05A873DCFDED0933ull, 0xC332E51A103F0EBCull } },
    { "first hair", LU_HAIR, LU_FIELD, 8, 0x08, { 0x4D1F941085B0AA10ull, 0x88198C2F2F8F3A56ull, 0xC250B72AD48DB665ull } },
    { "second head skin", LU_HEAD2, LU_FIELD, 8, 0x10, { 0x8EDB5664DA38C47Eull, 0xDD22D536FB38B8A8ull, 0xE492269A9EAF77A6ull } },
    { "second head relief", LU_HEAD2, LU_FIELD, 8, 0x18, { 0x953715153D75447Cull, 0x1E15A50629E7A7FEull, 0x59A5B5C1DE3AF095ull } },
    { "second head wrinkles", LU_HEAD2, LU_PICTURE, 8, 0x2633887Du, { 0x444C7C993F38AFF7ull, 0x7CD6EBC45CFB1011ull, 0x7CD6EBC45CFB1011ull } },
    { "second head file 1", LU_HEAD2, LU_FILE, 4, 0x1C114E61u, { 0x1A0130E1u, 0x66306975u, 0x4AEFA54Eu } },
    { "second head file 2", LU_HEAD2, LU_FILE, 4, 0x4BFD27DDu, { 0x1A0130E1u, 0x66306975u, 0x4AEFA54Eu } },
    { "second head file 3", LU_HEAD2, LU_FILE, 4, 0xFCB53480u, { 0x1D663ABFu, 0xE89DFD0Fu, 0x27E02802u } },
    { "second head file 4", LU_HEAD2, LU_FILE, 4, 0xEFE31ADCu, { 0x6A88BE19u, 0x19FF0220u, 0xCE6C00B8u } },
    { "second head file 5", LU_HEAD2, LU_FILE, 4, 0x2138FD87u, { 0x58D61AB4u, 0x635D14DBu, 0xE112A605u } },
};
#define LU_PLACES (int)(sizeof LU_PLACE / sizeof LU_PLACE[0])
#define LU_PLAY_S 10                       /* so long in the game her records have to be there: from then on it is said when they are not */
static const char *const LU_CFG[] = { "Lucia as Mandy", "Lucia as Vicky" };       /* in settings.txt */
static const char *const LU_NAME[LU_WOMEN + 1] = { "Lucia", "Mandy", "Vicky", "more than one woman" };
#define LU_WHEN ", seen after a load or a change of clothes"
static const char *const OR_LUCIA[LU_WOMEN] = { "off" LU_WHEN, "Mandy" LU_WHEN, "Vicky" LU_WHEN };   /* the row's values in messages */
struct lu_seen { int who; uint64_t at[sizeof LU_PLACE / sizeof LU_PLACE[0]], now[sizeof LU_PLACE / sizeof LU_PLACE[0]]; };  /* whose numbers stand there, where, and the numbers */
static struct { int off, told; } g_lu;     /* this game: off and nothing of ours in it; a fault was said */
static char g_lu_why[160];                 /* why the last look found no known set */

__attribute__((format(printf, 1, 2))) static int lu_no(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vsnprintf(g_lu_why, sizeof g_lu_why, fmt, ap); va_end(ap);
    return -1;
}
static int lu_ptr(uint64_t at, uint64_t *p) { return phys_rw(at, p, 8, 0) || *p < 0x10000 || *p >> 47 || *p & 3 ? -1 : 0; }
/* The record of a piece number in one list, as the game looks it up: groups of 16 with a mark for each entry. 0 = not in it. */
static uint64_t lu_record(uint64_t list, uint32_t number) {
    struct { uint64_t records; uint32_t groups, used; uint64_t table; uint8_t ready; } h;
    struct { uint8_t mark[16]; struct { uint32_t number, index, next; } e[16]; } g;
    _Static_assert(sizeof g == 0xD0, "a group of the game's piece table");
    if (phys_rw(list + 0x10, &h, 0x19, 0) || h.ready != 1 || !h.groups || h.groups > 1u << 20 || h.groups & (h.groups - 1)) return 0;
    for (uint32_t k = 0, at = number >> 7; k < h.groups && k < 64; k++, at++) {
        int last = 0;
        if (phys_rw(h.table + (uint64_t)(at & (h.groups - 1)) * sizeof g, &g, sizeof g, 0)) return 0;
        for (int i = 0; i < 16; i++) {
            uint64_t r = h.records + (uint64_t)g.e[i].index * 0x58;
            uint32_t own = 0;
            if (g.mark[i] == (number & 0x7F) && g.e[i].number == number) return !phys_rw(r, &own, 4, 0) && own == number ? r : 0;
            last |= g.mark[i] == 0x80;
        }
        if (last) return 0;
    }
    return 0;
}
/* The entry with this key in the small table a record or a state has at +0x30. 0 = none. */
static uint64_t lu_entry(uint64_t holder, uint32_t size, uint32_t key) {
    uint64_t table;
    uint16_t n = 0;
    uint32_t k = 0;
    if (lu_ptr(holder + 0x30, &table) || phys_rw(holder + 0x38, &n, 2, 0) || n > 256) return 0;
    for (uint32_t i = 0; i < n; i++) if (!phys_rw(table + i * size, &k, 4, 0) && k == key) return table + i * size;
    return 0;
}
static uint64_t lu_place(uint64_t record, int i) {
    struct { uint32_t n, pad; uint64_t at; } names;
    uint64_t state, e;
    uint32_t states = 0;
    if (LU_PLACE[i].kind == LU_FILE)
        return (e = lu_entry(record, 0x18, LU_PLACE[i].key)) && !phys_rw(e + 8, &names, sizeof names, 0) && names.n == 1 ? names.at : 0;
    if (phys_rw(record + 0xC, &states, 4, 0) || !states || states > 64 || lu_ptr(record + 0x10, &state)) return 0;
    if (LU_PLACE[i].kind == LU_FIELD) return state + LU_PLACE[i].key;
    return (e = lu_entry(state, 0x10, LU_PLACE[i].key)) && !lu_ptr(e + 8, &e) ? e + 8 : 0;
}
/* 0 = all 21 numbers are one woman's, or with mix each is one of the three. The addresses are looked up at every call: the game may build its
   lists anew. */
static int lu_look(struct lu_seen *s, int mix) {
    uint64_t lists, record[LU_PIECES] = { 0 }, *now = s->now;
    uint32_t n = 0;
    if (phys_rw(g_base + LU_LISTS - 4, &n, 4, 0) || !n || n > 16 || lu_ptr(g_base + LU_LISTS, &lists)) return lu_no("the game has no piece list yet");
    for (uint32_t i = 0; i < n && !record[LU_HEAD]; i++)
        for (int k = 0; k < LU_PIECES; k++) if (!(record[k] = lu_record(lists + i * 0x30, LU_PIECE[k]))) break;
    for (int k = 0; k < LU_PIECES; k++) if (!record[k]) return lu_no("her piece %08X is not in the game's list", LU_PIECE[k]);
    for (int i = 0; i < LU_PLACES; i++) {
        now[i] = 0;
        s->at[i] = lu_place(record[LU_PLACE[i].piece], i);
        if (!s->at[i] || s->at[i] & 3 || phys_rw(s->at[i], &now[i], LU_PLACE[i].size, 0)) return lu_no("%s: not where it should be", LU_PLACE[i].what);
    }
    for (s->who = 0; s->who < LU_WOMEN; s->who++) {
        int i = 0;
        while (i < LU_PLACES && now[i] == LU_PLACE[i].v[s->who]) i++;
        if (i == LU_PLACES) return 0;
    }
    for (int i = 0; i < LU_PLACES; i++) {
        int k = 0;
        while (k < LU_WOMEN && now[i] != LU_PLACE[i].v[k]) k++;
        if (k == LU_WOMEN) return lu_no("%s is %llX, not hers and not ours: another mod or another version of the game", LU_PLACE[i].what, (unsigned long long)now[i]);
    }
    return mix ? 0 : lu_no("her 21 numbers are a mix of two women");      /* s->who is LU_MIX here */
}
static int lu_write(const struct lu_seen *s, int i, uint64_t v) {
    uint64_t back = 0;
    return phys_rw(s->at[i], &v, LU_PLACE[i].size, 1) || phys_rw(s->at[i], &back, LU_PLACE[i].size, 0) || back != v ? -1 : 0;
}
/* Gives her this woman's numbers: 0 = she has them already, 1 = written, -1 = not (g_lu_why). The game stands still meanwhile, so that it never
   builds her from half a set. mix: also when they are a mix, which a Leonida that was ended between two of the 21 writes leaves. */
static int lu_put(int who, int mix) {
    struct lu_seen s;
    int r, n = 0;
    if (lu_look(&s, mix)) return -1;
    if (s.who == who) return 0;
    if (game_stop()) return lu_no("the game could not be stopped for the write");
    r = lu_look(&s, mix);
    for (; !r && n < LU_PLACES; n++) if (lu_write(&s, n, LU_PLACE[n].v[who])) r = lu_no("%s could not be written", LU_PLACE[n].what);
    if (r) for (int bad = 0; n--;) if (lu_write(&s, n, s.now[n]) && !bad++) lg("Lucia's look: %s NOT put back", LU_PLACE[n].what);
    game_cont();
    if (r) return -1;
    lg("Lucia's look: she has the numbers of %s, before of %s%s", LU_NAME[who], LU_NAME[s.who], g_play_s ? LU_WHEN : "");
    return 1;
}
static int lur_get(void) {
    int m = cfg_index(LU_CFG[0]), v = cfg_index(LU_CFG[1]);
    return m < 0 || v < 0 ? -1 : g_on[m] ? LU_MANDY : g_on[v] ? LU_VICKY : LU_LUCIA;
}
static int lur_set(int v) {
    g_lu.off = g_lu.told = 0;                              /* lu_tick does it later when the list is not there yet */
    if (lu_put(v, 1) >= 0 || !g_play_s) return 0;          /* a mix is mended only here, when the player switches: it could be another mod's */
    lg("Lucia's look row: %s%s", v ? "" : "off, but nothing of her was changed: ", g_lu_why);
    return v ? -1 : 0;                                     /* off is taken in any case: else the row could never leave a look that does not go in */
}
static void lu_new_game(void) { memset(&g_lu, 0, sizeof g_lu); }
/* Once a second. The game may read its files again and with them her own numbers, so with the row on it is looked at every time. With the row off
   once: an earlier run of Leonida may have left another woman's. */
static void lu_tick(void) {
    int want = lur_get();
    if (want < 0 || (!want && g_lu.off)) return;
    int r = lu_put(want, 0);
    if (!want) { g_lu.off = r >= 0 || g_play_s >= LU_PLAY_S; return; }
    if (r >= 0) { check_value(LU_CFG[want - 1], CHECK_OK, "her %d numbers are those of %s", LU_PLACES, LU_NAME[want]); return; }
    if (g_play_s < LU_PLAY_S) return;
    check_value(LU_CFG[want - 1], CHECK_WRONG, "not in: %s", g_lu_why);
    if (g_lu.told) return;
    g_lu.told = 1;
    lg("Lucia's look: %s not in: %s", LU_NAME[want], g_lu_why);
    notify("Lucia's look: not switched on (see payload.log)");
}
/* Every 50 ms until there is a player: the numbers have to be in before the game builds her for the first time. */
static void lu_early(void) { if (!g_play_s && lur_get() > 0) lu_tick(); }
#endif
