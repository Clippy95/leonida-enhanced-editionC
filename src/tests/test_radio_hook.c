/* needs: HAS_RADIO */
/* Custom radio's jump in the wave player's function (radio_hook.h): who is there, and what may be written over. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define OWN_RVA 0xE800000u
#define OWN_SZ  0x40000u
static uint8_t *image;
static uint64_t unreadable;
#define BASE 0x400000ull
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    assert(!wr);
    if (va == unreadable) return -1;
    memcpy(b, image + (va - BASE), n);
    return 0;
}
static uint64_t g_base = BASE;
#include "radio_hook.h"

static uint64_t slot;
static enum rh look(uint64_t in_slot) {
    memcpy(image + RI_VT, &in_slot, 8);
    enum rh r = rh_look(BASE, &slot);
    if (r != RH_UNREAD) assert(slot == in_slot);
    return r;
}

int main(void) {
    static const uint64_t others[] = {BASE + 0x10000000 + 0x13F0, 0x14001000, BASE + OWN_RVA + OWN_SZ, BASE - 1, 0x880001000};
    assert((image = calloc(1, OWN_RVA)));
    uint8_t *f = image + RI_GENF, *word = f + RH_WORD;
    memcpy(f, RH_START, sizeof RH_START);
    int32_t rel;
    memcpy(&rel, RH_JUMP + 2, 4);
    assert(RH_JUMP[0] == RH_START[RH_WORD] && RH_JUMP[1] == 0xE9 && RI_GENF + RH_WORD + 6 + (uint32_t)rel == RI_CAVE);
    assert((RI_GENF + RH_WORD) % 8 == 0 && RH_START[RH_WORD + 1] == 0x48 && sizeof RH_START == RH_WORD + 8);

    assert(look(BASE + RI_GENF) == RH_GAME);
    for (size_t i = 0; i < sizeof others / sizeof *others; i++) assert(look(others[i]) == RH_GAME);   /* OpenLeonidaMenu came first */
    assert(guest_in_game());
    assert(look(BASE + RI_CAVE) == RH_OLDER && !guest_in_game());                       /* 3.1.0 has it, and its code is in our block */
    assert(look(0) == RH_CHANGED && !guest_in_game());
    assert(look(BASE + RI_GENF) == RH_GAME && !guest_in_game());
    assert(look(BASE + 0x1000) == RH_CHANGED && look(BASE + OWN_RVA + 0x10) == RH_CHANGED);

    memcpy(word, RH_JUMP, 8);                                       /* Leonida started again, the menu before or after it */
    assert(look(BASE + RI_GENF) == RH_OURS);
    for (size_t i = 0; i < sizeof others / sizeof *others; i++) assert(look(others[i]) == RH_OURS);
    word[2] ^= 1;
    assert(look(BASE + RI_GENF) == RH_CHANGED);                     /* a jump to somewhere else */
    memcpy(f, RH_START, sizeof RH_START);
    for (size_t i = 0; i < sizeof RH_START; i++) {
        f[i] ^= 0x10;
        assert(look(BASE + RI_GENF) == RH_CHANGED && look(others[0]) == RH_CHANGED);
        f[i] ^= 0x10;
    }
    unreadable = BASE + RI_GENF; assert(look(BASE + RI_GENF) == RH_UNREAD);
    unreadable = BASE + RI_VT; assert(look(others[0]) == RH_UNREAD && !guest_in_game());
    free(image);
    puts("Custom radio hook tests passed");
    return 0;
}
