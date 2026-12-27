/* needs: gHZ gHZ1 gHZK */
/* 120 Hz: the hook's own code (hz120/hzopen.asm and hzkeep.asm, the bytes of gHZ and gHZ1) runs here behind the game's calls, on a console that counts how
   often the output changes its mode. The game's way: open the screen, ask what the TV can do, close it, open it for good. */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#pragma GCC diagnostic pop

static uint8_t *image;
static int mhz, changes, isopen[8], opens, closes, takes, config_fails, open_fails;   /* takes = the TV takes 120 Hz */
static void mode(int m) { changes += m != mhz; mhz = m; }
static int v_open(int user, int bus, int index, const void *p) {
    assert(user == 0xff && !index && !p);
    if (open_fails) { open_fails--; return -2144796662; }
    if (!bus) for (int i = 0; i < 8; i++) assert(!isopen[i] || (i & 1));   /* the console has one main screen */
    int h = opens++ * 2 + bus; assert(h < 8); isopen[h] = 1;
    return 0x4e100100 + h;
}
static int v_close(int h) { h -= 0x4e100100; assert(h >= 0 && h < 8 && isopen[h]); isopen[h] = 0; closes++; if (!(h & 1)) mode(60); return 0; }
static int v_supported(int h, int m, const void *a, const void *b, uint64_t c) { assert(isopen[h - 0x4e100100] && m == 15 && !a && !b && !c); return takes; }
static int v_configure(int h, int m, const void *a, const void *b, uint64_t c) {
    assert(isopen[h - 0x4e100100] && m == 15 && !a && !b && !c);
    if (config_fails) { config_fails--; return -1; }
    mode(120); return 0;
}
static void put(uint32_t rva, const void *b, size_t n) { memcpy(image + rva, b, n); }
static void put_hex(const struct pline *l, const char *h) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(h + 2 * i, "%2x", &v) == 1); image[l->rva + i] = (uint8_t)v; } }
static uint32_t word(uint32_t at) { uint32_t v; memcpy(&v, image + HZ_S + at, 4); return v; }

static uint32_t plt_of(const struct pline *l) { unsigned b[4]; assert(sscanf(l->orig, "e8%2x%2x%2x%2x", &b[0], &b[1], &b[2], &b[3]) == 4); return l->rva + 5 + (b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24); }
/* around one of the game's calls: a function that only makes it; and what the game's own call leads to, the jump through its slot */
static void around(const struct pline *l, uint32_t slot) {
    put(l->rva - 4, "\x48\x83\xec\x08", 4); put(l->rva + 5, "\x48\x83\xc4\x08\xc3", 5);
    uint32_t plt = plt_of(l), to = slot - (plt + 6); put(plt, "\xff\x25", 2); put(plt + 2, &to, 4);
}
static void console(int hook, int site) {
    void *o = (void *)v_open, *c = (void *)v_close, *f[3] = { (void *)v_open, (void *)v_supported, (void *)v_configure }, *cave = image + HZ_CAVE;
    mhz = 60; changes = opens = closes = config_fails = open_fails = 0; takes = 1; memset(isopen, 0, sizeof isopen); memset(image + HZ_S, 0, 0x30);
    put_hex(&gHZ[0], hook ? gHZ[0].new_ : gHZ[0].orig); for (int k = 0; k < 3; k++) put_hex(&gHZ1[k], site ? gHZ1[k].new_ : gHZ1[k].orig);
    put(HZ_GOT, hook ? &cave : &o, 8); put(HZ_GOT + 0x18, &c, 8); if (hook) put(HZ_S, f, 24);
    around(&gHZ1[1], HZ_GOT); around(&gHZ1[2], HZ_GOT + 0x18);
}
static int game_open(int bus) { int (*f)(int, int, int, const void *); memcpy(&f, image + HZ_GOT, 8); return f(0xff, bus, 0, 0); }
static int game_close(int h) { int (*f)(int); memcpy(&f, image + HZ_GOT + 0x18, 8); return f(h); }
static int first_close(int h) { int (*f)(int); void *at = image + gHZ1[2].rva - 4; memcpy(&f, &at, 8); return f(h); }
static int second_open(void) { int (*f)(int, int, int, const void *); void *at = image + gHZ1[1].rva - 4; memcpy(&f, &at, 8); return f(0xff, 0, 0, 0); }
static int seen;                                                /* what the TV did when the game asked */
static int starts(void) { int h = game_open(0); if (h >= 0) { seen = mhz; assert(!first_close(h)); } return second_open(); }

int main(void) {
    image = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(image != MAP_FAILED);
    console(0, 0); int h = starts(); assert(h == 0x4e100102 && opens == 2 && closes == 1 && !changes && mhz == 60);   /* the game by itself */
    console(1, 0); starts(); assert(changes == 3 && mhz == 120);                                                    /* 3.1.0: 120, 60, 120 */

    console(1, 1); h = starts();                                /* now: one change, and what the game sees and gets is the same */
    assert(changes == 1 && mhz == 120 && seen == 120 && h == 0x4e100100 && isopen[0] && opens == 1 && !closes);
    assert(word(0x18) == 1 && word(0x24) == (uint32_t)h && word(0x28) == 2 && word(0x2c) == ~0u);                   /* stat, handle, opens, kept */
    int ui = game_open(1); assert(ui == 0x4e100103 && isopen[3] && changes == 1);   /* the second plane of the picture is a screen of its own */
    assert(!game_close(ui) && !isopen[3] && mhz == 120);
    assert(!first_close(h) && closes == 2 && !isopen[0] && mhz == 60);              /* the same code later: a real close */
    h = game_open(0); assert(h == 0x4e100104 && mhz == 120 && word(0x28) == 4);     /* and a real open, at 120 Hz */

    console(1, 1); int first = game_open(0); assert(!first_close(first) && word(0x2c) == (uint32_t)first);
    ui = game_open(1); assert(ui != first && word(0x2c) == (uint32_t)first && word(0x28) == 2);                     /* another plane first: it does not get the main screen */
    assert(second_open() == first && word(0x2c) == ~0u && changes == 1);
    console(1, 1); first = game_open(0); isopen[2] = 1; assert(!first_close(0x4e100102) && closes == 1 && !isopen[2] && isopen[0] && !word(0x2c));   /* a close of some other screen there: a real one */
    /* another tool puts its own way to open into the slot between the two, or takes ours out: the second opening still gets the screen */
    console(1, 1); first = game_open(0); assert(!first_close(first)); void *other = (void *)v_open; put(HZ_GOT, &other, 8); assert(second_open() == first && changes == 1 && mhz == 120);
    assert(!first_close(first) && second_open() == 0x4e100102 && mhz == 60);      /* and once only */

    console(1, 1); takes = 0; h = starts(); assert(h == 0x4e100102 && opens == 2 && closes == 1 && !changes && word(0x18) == 2 && !word(0x2c));   /* a TV without 120 Hz: the game's way */
    console(1, 1); config_fails = 9; h = starts(); assert(h == 0x4e100102 && closes == 1 && !changes && word(0x18) == 2);
    console(1, 1); config_fails = 1; h = starts(); assert(h == 0x4e100102 && closes == 1 && changes == 1 && mhz == 120 && word(0x18) == 1);       /* refused once, then taken */
    console(1, 1); open_fails = 1; h = starts(); assert(h == 0x4e100100 && mhz == 120 && changes == 1 && isopen[0] && !word(0x2c));
    console(1, 1); h = game_open(0); assert(!first_close(h)); assert(second_open() == h && game_open(1) >= 0 && !game_close(h) && mhz == 60);    /* closing the screen it got twice is a real close */
    puts("120 Hz: the hook's code run as the game calls it: one change of the output instead of three, everything else the game's way");
    return 0;
}
