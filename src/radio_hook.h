/* Custom radio's way into the game's sound (radioinject/): a jump inside the function that makes a wave player's next 256
   samples. The game holds that function in one place only, the sound slot, and compares the slot with it before every call
   (01.003.001: 0x5CADC0). We leave the slot alone: OpenLeonidaMenu puts its own function there and only does so over the
   game's; it calls the game's function in turn, where our jump is, whichever of the two came first.
   Included by vipatch.c. */
#ifndef LEONIDA_RADIO_HOOK_H
#define LEONIDA_RADIO_HOOK_H
#include "data_radio.h"

#define RI_CAVE  0xE802600u     /* own memory block, radioinject/link.ld */
/* its first 0x18 bytes; entry.asm runs the same instructions in our block. Our jump takes the place of the last one,
   `sub rsp, 0x3C0`: one instruction inside one aligned word, so no thread is ever in the middle of what changes */
static const uint8_t RH_START[0x18] = { 0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xE4,
                                        0xE0, 0x48, 0x81, 0xEC, 0xC0, 0x03, 0x00, 0x00 };
#define RH_WORD  0x10                                   /* the word we change, in RH_START */
static const uint8_t RH_JUMP[8] = { 0xE0, JMP5(RI_GENF + RH_WORD + 1, RI_CAVE), 0x90, 0x90 };

/* The sound slot holds a function outside the game and our block: another mod's, which calls the game's. */
static int rh_guest(uint64_t base, uint64_t slot) { return slot && (slot < base || slot >= base + OWN_RVA + OWN_SZ); }
static int guest_in_game(void) { uint64_t slot; return !phys_rw(g_base + RI_VT, &slot, 8, 0) && rh_guest(g_base, slot); }

enum rh { RH_GAME, RH_OURS, RH_OLDER, RH_CHANGED, RH_UNREAD };
/* Who is in the function: the game alone (RH_GAME), our jump (RH_OURS), or something we do not touch. RH_OLDER: the slot
   leads to our block, as Leonida up to 3.1.0 had it. *slot = what the sound slot holds: the game's function or a guest's,
   anything else is another game build or a mod that knows nothing of us. */
static enum rh rh_look(uint64_t base, uint64_t *slot) {
    uint8_t now[sizeof RH_START];
    if (phys_rw(base + RI_VT, slot, 8, 0) || phys_rw(base + RI_GENF, now, sizeof now, 0)) return RH_UNREAD;
    if (memcmp(now, RH_START, RH_WORD)) return RH_CHANGED;
    if (!memcmp(now + RH_WORD, RH_JUMP, sizeof RH_JUMP)) return RH_OURS;
    if (memcmp(now + RH_WORD, RH_START + RH_WORD, sizeof RH_JUMP)) return RH_CHANGED;
    if (*slot == base + RI_CAVE) return RH_OLDER;
    return *slot == base + RI_GENF || rh_guest(base, *slot) ? RH_GAME : RH_CHANGED;
}
#endif
