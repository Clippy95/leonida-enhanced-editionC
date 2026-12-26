/* needs: gYT */
/* No Yellow Tint: the real hook and cave (the bytes in game/<version>/) between the game's own values and the shaders'. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#include "patches.h"

#define IMAGE 0xE840000u
static uint8_t *image;
static float shaders[64];

static void put(uint32_t rva, const void *p, size_t n) { memcpy(image + rva, p, n); }
static void write_line(const struct pline *l) {
    for (uint32_t i = 0; i < l->n; i++) {
        unsigned v;
        assert(sscanf(l->new_ + 2 * i, "%2x", &v) == 1);
        image[l->rva + i] = (uint8_t)v;
    }
}

/* one frame: what the shaders get, and that nothing the game still needs has changed */
static void frame(float temp, float tint, float want_temp, float want_tint) {
    float keep[4] = { 0.025f, 1, 2, 3 }, after[4], got[2] = { temp, tint };
    uint32_t at[2] = { 17, 40 };
    uint64_t rdi = 0x1111, rsi = 0x2222, rax = (uint64_t)shaders, rcx = ~0ull, flags = 0;
    void *site = image + gYT[1].rva;
    put(YT_TEMP, &temp, 4); put(YT_TINT, &tint, 4); put(YT_TEMP_AT, &at[0], 4); put(YT_TINT_AT, &at[1], 4);
    for (int i = 0; i < 64; i++) shaders[i] = 100.0f + (float)i;
    __asm__ volatile("vmovss %[k0], %%xmm1\n\tvmovss %[k1], %%xmm2\n\tvmovss %[k2], %%xmm3\n\tlea -128(%%rsp), %%rsp\n\tstc\n\tcall *%[site]\n\t"
                     "pushfq\n\tpopq %[fl]\n\tlea 128(%%rsp), %%rsp\n\tvmovss %%xmm1, %[a0]\n\tvmovss %%xmm2, %[a1]\n\tvmovss %%xmm3, %[a2]"
                     : "+D" (rdi), "+S" (rsi), "+a" (rax), "+c" (rcx), [fl] "=&r" (flags), [a0] "=m" (after[0]), [a1] "=m" (after[1]), [a2] "=m" (after[2])
                     : [k0] "m" (keep[0]), [k1] "m" (keep[1]), [k2] "m" (keep[2]), [site] "r" (site) : "xmm0", "xmm1", "xmm2", "xmm3", "memory", "cc");
    assert(rdi == 0x1111 && rsi == 0x2222 && rax == (uint64_t)shaders && (flags & 1));
    assert(!memcmp(after, keep, 12));
    for (int i = 0; i < 64; i++) {
        float want = i == 17 ? want_temp : i == 40 ? want_tint : 100.0f + (float)i;
        assert(isnan(want) ? isnan(shaders[i]) : fabsf(shaders[i] - want) < 1e-5f);
    }
    assert(!memcmp(image + YT_TEMP, &got[0], 4) && !memcmp(image + YT_TINT, &got[1], 4));   /* the game fades from its own values */
}

int main(void) {
    image = mmap(NULL, IMAGE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(image != MAP_FAILED);
    assert(N_LINES(gYT) == 2 && gYT[1].n == 8);
    write_line(&gYT[0]); write_line(&gYT[1]);
    image[YT_BACK] = 0xC3;

    frame(0.8564f, 0.85f, 0.75f, 0.5f);          /* the summer haze at 15:00, as measured */
    frame(0.8251f, 0.6f, 0.75f, 0.5f);           /* the same at 13:00 */
    frame(0.7324f, 0.5f, 0.7324f, 0.5f);         /* sunny, 15:00 and 13:00: as it is */
    frame(0.7494f, 0.5f, 0.7494f, 0.5f);
    frame(0.6356f, 0.6f, 0.6356f, 0.6f);         /* overcast, rain, mist, a spring day: as they are */
    frame(0.6341f, 0.85f, 0.6341f, 0.85f);
    frame(0.7324f, 0.6f, 0.7324f, 0.6f);
    frame(0.702f, 0.545f, 0.702f, 0.545f);
    frame(0.75f, 1, 0.75f, 1);                   /* the most green there is, up to the limit of the temperature */
    frame(0.8f, 1, 0.75f, 0.5f);
    frame(0.5243f, 0.2927f, 0.5243f, 0.2927f);   /* indoors: under both */
    frame(0, 0, 0, 0);
    frame(-0.4f, -1, -0.4f, -1);                 /* an effect that wants it cold or violet */
    frame(NAN, NAN, NAN, NAN);                   /* what the game had */
    /* on the way between two weathers no jump: a small step of the game's is never more than ten times that for the shaders */
    for (int k = 0; k <= 10; k++) {
        float tint = (float)k / 10, before = tint;
        for (int i = 0; i <= 1000; i++) {
            float t = (float)i / 1000, limit = 0.5f + (0.8f - t) * 10, want = limit < 0.5f ? 0.5f : limit;
            frame(t, tint, t < 0.75f ? t : 0.75f, want < tint ? want : tint);
            assert(fabsf(shaders[40] - before) < 0.0101f && shaders[40] <= tint);
            before = shaders[40];
        }
    }
    puts("yellow tint: ok");
    return 0;
}
