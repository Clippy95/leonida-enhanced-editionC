/* needs: HAS_WORLD */
/* Lucia's Look: a piece list of the game on the PC, laid out as in both versions, and the game's own way to build her from it. What is seen of
   her with the row off, on and switched, at the first load and later, and what lucia.h does with a list that is not as we know it. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop

/* ---- the game's memory */
static struct { uint64_t at; uint8_t b[0x4000]; } g_mem[4];
static const uint64_t g_base = 0x7000000, LISTS = 0x20000000, TABLE = 0x21000000, RECORDS = 0x22000000;
static int g_writes, g_reads, g_stopped, g_dead, g_fail_at, g_fail_how;
static uint8_t *mem(uint64_t a, size_t n) {
    for (int i = 0; i < 4; i++) if (a >= g_mem[i].at && a + n <= g_mem[i].at + sizeof g_mem[i].b) return g_mem[i].b + (a - g_mem[i].at);
    return NULL;
}
static void put(uint64_t a, uint64_t v, size_t n) { memcpy(mem(a, n), &v, n); }
static uint64_t get(uint64_t a, size_t n) { uint64_t v = 0; memcpy(&v, mem(a, n), n); return v; }

/* ---- vipatch.c, live_code.h and log_check.h on this memory */
static int g_on[2];
static long g_play_s;
static char logged[512], text[192], told[128]; static int verdict, said, notes; static const char *noted;
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    uint8_t *p = mem(a, n);
    g_reads++;
    if (!p || g_dead) return -1;
    if (!w) { memcpy(b, p, n); return 0; }
    assert(g_stopped);
    if (++g_writes == g_fail_at) { if (g_fail_how) memcpy(p, b, n / 2); return g_fail_how ? 0 : -1; }   /* refused, or only half of it arrives */
    memcpy(p, b, n);
    return 0;
}
static int cfg_index(const char *k) { assert(!strcmp(k, "Lucia as Mandy") || !strcmp(k, "Lucia as Vicky")); return !strcmp(k, "Lucia as Vicky"); }
static void (*g_between)(void);           /* what the game does between our look and the stop */
static int g_no_stop;
static int game_stop(void) { if (g_no_stop) return -1; if (g_between) { g_between(); g_between = NULL; } g_stopped = 1; return 0; }
static void game_cont(void) { assert(g_stopped); g_stopped = 0; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); said++; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(told, sizeof told, f, a); va_end(a); notes++; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { noted = n; verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
#include "lucia.h"

/* ---- the game: a list of pieces, and Lucia as she is built from it */
#define GROUPS_N 8
static const uint32_t OTHER[] = { 0x144E6EE3, 0x492EEE75, 0x07D27AF3, 0x5BA5864B, 0xDA41B1AE };   /* pieces the row has nothing to do with */
static uint64_t record_at(int k) { return RECORDS + 0x58 * (uint64_t)k; }
static uint64_t states_at(int k) { return RECORDS + 0x400 + 0x400 * (uint64_t)k; }
static void list_add(uint32_t number, uint32_t index) {
    uint32_t g = number >> 7 & (GROUPS_N - 1);
    for (;; g = (g + 1) & (GROUPS_N - 1)) for (uint32_t i = 0; i < 16; i++) {
        uint64_t at = TABLE + g * 0xD0;
        if (get(at + i, 1) != 0x80) continue;
        put(at + i, number & 0x7F, 1); put(at + 0x10 + 12 * i, number, 4); put(at + 0x14 + 12 * i, index, 4);
        return;
    }
}
static uint64_t number_at(int i) {        /* where the test itself put number i */
    uint64_t s = states_at(LU_PLACE[i].piece);
    if (LU_PLACE[i].kind == LU_FIELD) return s + LU_PLACE[i].key;
    return LU_PLACE[i].kind == LU_PICTURE ? s + 0x308 : s + 0x320 + 8 * (uint64_t)i;
}
static void her_own(void) { for (int i = 0; i < LU_PLACES; i++) put(number_at(i), LU_PLACE[i].v[LU_LUCIA], LU_PLACE[i].size); }
static void read_files(int list) {        /* the game reads its piece file into one of its lists */
    uint64_t l = LISTS + 0x30 * (uint64_t)list;
    put(g_base + LU_LISTS, LISTS, 8); put(g_base + LU_LISTS - 4, (uint64_t)list + 1, 4);
    for (uint32_t g = 0; g < GROUPS_N; g++) memset(mem(TABLE + g * 0xD0, 16), 0x80, 16);
    for (uint32_t i = 0; i < 40; i++) list_add(0x5000u + (i << 10) + (LU_PIECE[LU_EYES] & 0x3FF), 20);   /* her eyes' group is full: they are in a later one */
    for (int k = 0; k < LU_PIECES + 5; k++) {
        uint64_t r = record_at(k), s = states_at(k);
        put(r, k < LU_PIECES ? LU_PIECE[k] : OTHER[k - LU_PIECES], 4); list_add((uint32_t)get(r, 4), (uint32_t)k);
        if (k >= LU_PIECES) continue;
        put(r + 0xC, k == LU_HAIR ? 3 : 1, 4); put(r + 0x10, s, 8);
        put(s + 0x30, s + 0x200, 8); put(s + 0x38, 2, 2); put(s + 0x200, 0x11111111, 4); put(s + 0x208, s + 0x200, 8);
        put(s + 0x210, 0x2633887D, 4); put(s + 0x218, s + 0x300, 8);
    }
    int n[LU_PIECES] = { 0 };
    for (int i = 0; i < LU_PLACES; i++) if (LU_PLACE[i].kind == LU_FILE) {
        int h = LU_PLACE[i].piece;
        uint64_t e = states_at(h) + 0x240 + 0x18 * (uint64_t)++n[h];
        put(record_at(h) + 0x30, states_at(h) + 0x240, 8); put(record_at(h) + 0x38, 6, 2);
        put(e, LU_PLACE[i].key, 4); put(e + 8, 1, 4); put(e + 0x10, number_at(i), 8);
    }
    her_own();
    put(l + 0x10, RECORDS, 8); put(l + 0x18, GROUPS_N, 4); put(l + 0x20, TABLE, 8); put(l + 0x28, 1, 1);
}
static int g_seen;                        /* whose face the player sees; -1 = parts of two women */
static void build_her(void) {             /* a load, a change of clothes */
    assert(!g_stopped);
    g_seen = -1;
    for (int w = 0; w < LU_WOMEN; w++) {
        int i = 0;
        while (i < LU_PLACES && get(number_at(i), LU_PLACE[i].size) == LU_PLACE[i].v[w]) i++;
        if (i == LU_PLACES) g_seen = w;
    }
}
static void new_game(void) {
    memset(g_mem, 0, sizeof g_mem);
    g_mem[0].at = (g_base + LU_LISTS) & ~0xFFFull; g_mem[1].at = LISTS; g_mem[2].at = TABLE; g_mem[3].at = RECORDS;
    g_on[0] = g_on[1] = 0; g_play_s = 0; g_writes = g_reads = said = notes = 0; g_dead = g_fail_at = g_no_stop = 0; text[0] = logged[0] = told[0] = 0; verdict = -1; noted = NULL; g_seen = -1;
    lu_new_game();
}
static void second(int seconds) { while (seconds--) { if (g_mem[0].at && g_play_s) g_play_s++; lu_tick(); for (int i = 0; i < 20; i++) lu_early(); } }
static int row(int v) {                   /* orow_tick: a switch in the tab */
    int r = lur_set(v);
    if (!r) { g_on[0] = v == 1; g_on[1] = v == 2; }
    return r;
}
static uint8_t g_was[sizeof g_mem];
static void keep(void) { memcpy(g_was, g_mem, sizeof g_mem); }
static int changed(void) { return memcmp(g_was, g_mem, sizeof g_mem) != 0; }
static void playing(int list) { new_game(); read_files(list); g_play_s = 1; second(20); build_her(); keep(); g_writes = said = 0; }
static void between_numbers(void) { put(number_at(4), 0x77777777, 4); }

int main(void) {
    /* off by default; an old settings.txt of VI-Patch does not switch it on: its two names are dropped and are none of ours */
    int found = 0;
    for (size_t i = 0; i < sizeof GROUPS / sizeof GROUPS[0]; i++) {
        assert(!strcasestr(GROUPS[i].name, "replaces Lucia"));
        for (int k = 0; k < 2; k++) if (!strcmp(GROUPS[i].name, LU_CFG[k])) { assert(!GROUPS[i].def && supported_setting(&GROUPS[i])); found++; }
    }
    assert(found == 2);
    char line[4096]; int dropped = 0;
    FILE *f = fopen("main.c", "r"); assert(f);
    while (fgets(line, sizeof line, f)) if (strstr(line, "DROPPED[] =")) dropped = strstr(line, "\"Mandy replaces Lucia\"") && strstr(line, "\"Vicky replaces Lucia\"") && !strstr(line, "Lucia as");
    fclose(f); assert(dropped);

    /* the numbers themselves: compared with the piece files of both versions, so a slip of the finger shows here */
    uint64_t sum = 0xcbf29ce484222325ull;
    for (int i = 0; i < LU_PLACES; i++) for (int w = 0; w < LU_WOMEN; w++) for (int b = 0; b < 64; b += 8) sum = (sum ^ (LU_PLACE[i].v[w] >> b & 0xFF)) * 0x100000001b3ull;
    assert(sum == 0x75ff8a0a8062fcbaull);

    /* she has two head pieces, one for a set of clothes of its own: whichever she wears, it is the same woman's */
    int heads = 0;
    for (int i = 0; i < LU_PLACES; i++) for (int k = 0; k < LU_PLACES; k++)
        if (LU_PLACE[i].piece == LU_HEAD && LU_PLACE[k].piece == LU_HEAD2 && LU_PLACE[i].kind == LU_PLACE[k].kind && LU_PLACE[i].key == LU_PLACE[k].key) { heads++; assert(!memcmp(LU_PLACE[i].v, LU_PLACE[k].v, sizeof LU_PLACE[i].v)); }
    assert(heads == 8);
    /* off: nothing is written, and after one look nothing is read either */
    new_game(); second(5); assert(!said); read_files(0); keep(); second(1); g_play_s = 1; build_her(); assert(g_seen == LU_LUCIA && !changed() && !g_writes);
    g_reads = 0; second(100); assert(!g_reads && !notes && !text[0]);

    for (int w = LU_MANDY; w < LU_WOMEN; w++) {
        /* on before the start: in before she is built the first time, less than a second after the list is there, and quiet until then */
        new_game(); g_on[w - 1] = 1; second(30); assert(!said && !notes && !g_writes);
        read_files(0); lu_early(); build_her(); assert(g_seen == w && g_writes == LU_PLACES && said == 1);
        /* the game reads her own file over it while it loads her */
        her_own(); lu_early(); build_her(); assert(g_seen == w); g_play_s = 1; second(1);
        assert(verdict == CHECK_OK && !strcmp(noted, LU_CFG[w - 1]) && strstr(text, LU_NAME[w]));
        g_writes = said = 0; second(300); assert(!g_writes && !said && !notes);
        /* and later in the game */
        her_own(); second(1); build_her(); assert(g_seen == w && strstr(logged, "after a load"));

        /* switched live: seen when the game builds her again; the other woman; off is byte for byte the game's */
        playing(0); assert(g_seen == LU_LUCIA && lur_get() == 0 && !row(w) && lur_get() == w && g_writes == LU_PLACES); second(2); assert(g_seen == LU_LUCIA);
        build_her(); assert(g_seen == w && g_writes == LU_PLACES);
        assert(!row(3 - w)); build_her(); assert(g_seen == 3 - w); assert(!row(0)); assert(!changed()); build_her(); assert(g_seen == LU_LUCIA);
        g_reads = 0; second(1); g_reads = 0; second(50); assert(!g_reads && !changed());

        /* Leonida is started again in a running game: hers when the row is off now, the other one's when it changed */
        playing(0); row(w); lu_new_game(); g_on[0] = g_on[1] = 0; second(1); assert(!changed());
        row(w); lu_new_game(); g_on[0] = w == 2; g_on[1] = w == 1; second(1); build_her(); assert(g_seen == 3 - w);

        /* a write that fails, or arrives by half: everything goes back, the row too, and the next second it works */
        for (int how = 0; how < 2; how++) for (int n = 1; n <= LU_PLACES; n++) {
            playing(0); g_fail_at = n; g_fail_how = how; assert(row(w) == -1 && lur_get() == 0 && !changed() && !g_stopped); assert(!row(w)); build_her(); assert(g_seen == w);
        }
        /* a number that is not hers, each of them: nothing written, said once, and the row goes back */
        for (int i = 0; i < LU_PLACES; i++) {
            playing(0); put(number_at(i), 0x0123456789ABCDEFull, LU_PLACE[i].size); keep();
            assert(row(w) == -1 && lur_get() == 0 && !changed() && !g_writes && strstr(logged, LU_PLACE[i].what));
            lu_new_game(); g_on[w - 1] = 1; second(30); assert(!changed() && notes == 1 && verdict == CHECK_WRONG && strstr(text, LU_PLACE[i].what));
            /* off is taken all the same, also when the row is switched to the other woman first: nothing written, and the log says why */
            assert(row(3 - w) == -1 && lur_get() == w); logged[0] = 0; assert(!row(0) && lur_get() == 0 && !changed() && !g_writes && strstr(logged, "off, but nothing") && strstr(logged, LU_PLACE[i].what));
            second(30); assert(!changed() && notes == 1);
            /* Leonida was ended after i of the writes, and the next one starts: it leaves the mix alone, on or off, until the row is switched */
            for (int off = 0; off < 2 && i; off++) {
                playing(0); keep(); for (int k = 0; k < LU_PLACES; k++) put(number_at(k), LU_PLACE[k].v[(k < i) != off ? w : LU_LUCIA], LU_PLACE[k].size);
                static uint8_t mixed[sizeof g_mem]; memcpy(mixed, g_mem, sizeof g_mem);
                g_on[w - 1] = 1; second(30); assert(!memcmp(mixed, g_mem, sizeof g_mem) && verdict == CHECK_WRONG && strstr(text, "mix"));
                lu_new_game(); g_on[w - 1] = 0; second(30); assert(!memcmp(mixed, g_mem, sizeof g_mem) && !g_writes);
                /* a write that fails puts the mix back as it was */
                g_fail_at = off ? 1 : i + 1; g_fail_how = off; assert(row(w) == -1 && !memcmp(mixed, g_mem, sizeof g_mem)); g_fail_at = 0;
                if (off) { assert(!row(w)); build_her(); assert(g_seen == w); }
                g_on[w - 1] = 1; assert(!row(0) && !changed()); build_her(); assert(g_seen == LU_LUCIA);
            }
        }
        /* it changes between our look and the stop; the game cannot be stopped */
        playing(0); g_between = between_numbers; assert(row(w) == -1 && !g_writes && get(number_at(4), 4) == 0x77777777 && !g_stopped);
        playing(0); g_no_stop = 1; assert(row(w) == -1 && !changed());
        /* the second list; a list that is gone for a moment */
        playing(1); assert(!row(w)); build_her(); assert(g_seen == w);
        put(LISTS + 0x30 + 0x28, 0, 1); g_writes = 0; second(1); assert(!g_writes); put(LISTS + 0x30 + 0x28, 1, 1); second(1); assert(verdict == CHECK_OK);
        /* in the main menu, before the list is there: the row keeps the choice */
        new_game(); assert(!row(w)); read_files(0); second(1); build_her(); assert(g_seen == w);
    }

    /* broken lists: nothing written, no endless search */
    for (int bad = 0; bad < 13; bad++) {
        playing(0);
        uint64_t head = record_at(LU_HEAD), s = states_at(LU_HEAD);
        switch (bad) {
        case 0: put(g_base + LU_LISTS, 0x123, 8); break;
        case 1: put(g_base + LU_LISTS - 4, 0, 4); break;
        case 2: put(g_base + LU_LISTS - 4, 0xFFFFFFFF, 4); break;
        case 3: put(LISTS + 0x18, 7, 4); break;
        case 4: put(LISTS + 0x18, 0x80000000u, 4); break;
        case 5: put(LISTS + 0x20, 0x900000000ull, 8); break;
        case 6: put(head, 5, 4); break;                              /* the record is another piece's */
        case 7: put(head + 0xC, 0, 4); break;
        case 8: put(head + 0x10, ~0ull, 8); break;
        case 9: put(s + 0x210, 5, 4); break;                         /* no wrinkle picture */
        case 10: put(s + 0x240 + 0x18 + 8, 2, 4); break;             /* two files where one was */
        case 11: put(head + 0x38, 0xFFFF, 2); break;
        case 12: for (uint32_t g = 0; g < GROUPS_N; g++) memset(mem(TABLE + g * 0xD0, 16), 1, 16); break;   /* no free place: the search has to end */
        }
        keep(); g_reads = 0;
        assert(row(1) == -1 && !changed() && !g_writes && !g_stopped && g_reads < 200);
    }
    playing(0); g_dead = 1; assert(row(2) == -1);
    puts("Lucia's Look tests passed");
    return 0;
}
