/* needs: gSQ */
/* Keep Shadow Quality: each changed instruction, run where it stands, loads the normal value whatever the game's own value is, and
   changes nothing else. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#include "patches.h"

#define IMAGE 0xE840000u
static uint8_t *image;
static void put(uint32_t rva, const char *hex, uint32_t n) { for (uint32_t i = 0; i < n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); image[rva + i] = (uint8_t)v; } }
static void run(uint32_t rva, float x[8][4], uint64_t *flags) {     /* the instruction at rva, then ret */
    void *f = image + rva;
    __asm__ volatile("vmovups (%[x]), %%xmm0\n\tvmovups 16(%[x]), %%xmm1\n\tvmovups 32(%[x]), %%xmm2\n\tvmovups 64(%[x]), %%xmm4\n\tlea -128(%%rsp), %%rsp\n\tstc\n\tcall *%[f]\n\t"
                     "pushfq\n\tpopq %[fl]\n\tlea 128(%%rsp), %%rsp\n\tvmovups %%xmm0, (%[x])\n\tvmovups %%xmm1, 16(%[x])\n\tvmovups %%xmm2, 32(%[x])\n\tvmovups %%xmm4, 64(%[x])"
                     : [fl] "=&r" (*flags) : [x] "r" (x), [f] "r" (f) : "xmm0", "xmm1", "xmm2", "xmm4", "memory", "cc");
}
int main(void) {
    static const struct { int reg; float want; } W[] = { { 4, 0 }, { 0, 2 }, { 1, 0 } };
    image = mmap(NULL, IMAGE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(image != MAP_FAILED && N_LINES(gSQ) == 3);
    float two = 2; memcpy(image + SQ_TWO, &two, 4);
    for (int i = 0; i < 3; i++) for (int on = 0; on < 2; on++) {
        const struct pline *l = &gSQ[i];
        float own = 7.5f + (float)i; int32_t d;
        assert(l->n == 8); put(l->rva, l->orig, 8); image[l->rva + 8] = 0xC3;
        memcpy(&d, image + l->rva + 4, 4); memcpy(image + l->rva + 8 + d, &own, 4);     /* the game's value, lowered or not */
        if (on) put(l->rva, l->new_, 8);
        float x[8][4], was[8][4]; uint64_t flags;
        for (int r = 0; r < 8; r++) for (int k = 0; k < 4; k++) x[r][k] = was[r][k] = 100.0f + (float)(r * 4 + k);
        run(l->rva, x, &flags);
        assert(x[W[i].reg][0] == (on ? W[i].want : own) && !x[W[i].reg][1] && !x[W[i].reg][2] && !x[W[i].reg][3] && (flags & 1));   /* a load clears the rest too */
        for (int r = 0; r < 5; r++) assert(r == W[i].reg || !memcmp(x[r], was[r], 16));
    }
    puts("shadow quality: ok");
    return 0;
}
