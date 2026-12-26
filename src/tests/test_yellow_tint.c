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
static void run(float temp, float tint, float rain, float thunder, float to[2]) {
    float keep[4] = { 0.025f, 1, 2, 3 }, after[4], got[2] = { temp, tint };
    uint32_t at[2] = { 17, 40 };
    uint64_t rdi = 0x1111, rsi = 0x2222, rax = (uint64_t)shaders, rcx = ~0ull, flags = 0;
    void *site = image + gYT[1].rva;
    put(YT_TEMP, &temp, 4); put(YT_TINT, &tint, 4); put(YT_RAIN, &rain, 4); put(YT_THUNDER, &thunder, 4); put(YT_TEMP_AT, &at[0], 4); put(YT_TINT_AT, &at[1], 4);
    for (int i = 0; i < 64; i++) shaders[i] = 100.0f + (float)i;
    __asm__ volatile("vmovss %[k0], %%xmm1\n\tvmovss %[k1], %%xmm2\n\tvmovss %[k2], %%xmm3\n\tlea -128(%%rsp), %%rsp\n\tstc\n\tcall *%[site]\n\t"
                     "pushfq\n\tpopq %[fl]\n\tlea 128(%%rsp), %%rsp\n\tvmovss %%xmm1, %[a0]\n\tvmovss %%xmm2, %[a1]\n\tvmovss %%xmm3, %[a2]"
                     : "+D" (rdi), "+S" (rsi), "+a" (rax), "+c" (rcx), [fl] "=&r" (flags), [a0] "=m" (after[0]), [a1] "=m" (after[1]), [a2] "=m" (after[2])
                     : [k0] "m" (keep[0]), [k1] "m" (keep[1]), [k2] "m" (keep[2]), [site] "r" (site) : "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory", "cc");
    assert(rdi == 0x1111 && rsi == 0x2222 && rax == (uint64_t)shaders && (flags & 1));
    assert(!memcmp(after, keep, 12));
    for (int i = 0; i < 64; i++) assert(i == 17 || i == 40 || shaders[i] == 100.0f + (float)i);
    assert(!memcmp(image + YT_TEMP, &got[0], 4) && !memcmp(image + YT_TINT, &got[1], 4));   /* the game fades from its own values */
    assert(!memcmp(image + YT_RAIN, &rain, 4) && !memcmp(image + YT_THUNDER, &thunder, 4));
    to[0] = shaders[17]; to[1] = shaders[40];
}
static void frame(float temp, float tint, float rain, float thunder, float want_temp, float want_tint) {
    float got[2];
    run(temp, tint, rain, thunder, got);
    assert(isnan(want_temp) ? isnan(got[0]) : fabsf(got[0] - want_temp) < 1e-4f);
    assert(isnan(want_tint) ? isnan(got[1]) : fabsf(got[1] - want_tint) < 1e-4f);
}
static void same(float temp, float tint, float rain, float thunder) { frame(temp, tint, rain, thunder, temp, tint); }

int main(void) {
    image = mmap(NULL, IMAGE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(image != MAP_FAILED);
    assert(N_LINES(gYT) == 2 && gYT[1].n == 8);
    write_line(&gYT[0]); write_line(&gYT[1]);
    image[YT_BACK] = 0xC3;

    /* temperature, tint, rain, thunder: hot, dry, clear or hazy weather gets the limits */
    frame(0.8564f, 0.85f, 0, 0, 0.75f, 0.5f);    /* the summer haze at 15:00, as measured */
    frame(0.8251f, 0.6f, 0, 0, 0.75f, 0.5f);     /* a clear summer day at 13:00 */
    frame(0.99f, 1, 0, 0, 0.75f, 0.5f);          /* the hottest there is */
    frame(0.8f, 1, 0, 0, 0.75f, 0.5f);
    frame(0.79f, 1, 0, 0, 0.79f, 0.75f);         /* half way */
    /* everything else keeps the game's own */
    same(0.7324f, 0.5f, 0, 0);                   /* sunny, 15:00 and 13:00 */
    same(0.7494f, 0.5f, 0, 0);
    same(0.6356f, 0.6f, 0, 0);                   /* overcast */
    same(0.78f, 1, 0, 0);                        /* overcast in summer, the warmest dark sky without thunder */
    same(0.6341f, 0.85f, 1, 0);                  /* rain */
    same(0.8251f, 1, 1, 0.6f);                   /* Thunderstorm at 13:00, and at its warmest */
    same(0.86f, 1, 1, 0.6f);
    same(0.86f, 0.85f, 1, 0);                    /* rain alone is enough */
    same(0.86f, 0.85f, 0, 0.5f);                 /* summer thunder without rain */
    same(0.86f, 0.85f, 0, 1);
    same(0.99f, 1, 1, 0);                        /* were the hottest weather wet */
    same(0.5243f, 0.2927f, 0, 0);                /* indoors: under both */
    same(0, 0, 0, 0);
    same(-0.4f, -1, 0, 0);                       /* an effect that wants it cold or violet */
    same(NAN, NAN, 0, 0);                        /* no number: what the game had */
    same(NAN, 0.85f, 0, 0);
    same(0.86f, 0.85f, NAN, 0);
    same(0.86f, 0.85f, 0, NAN);
    /* the game goes from one weather to another in small steps: ours are small too, never above the game's own, and end where they should */
    static const float W[][4] = { { 0.86f, 0.85f, 0, 0 }, { 0.99f, 1, 0, 0 }, { 0.86f, 1, 1, 0.6f }, { 0.62f, 0.85f, 1, 0 }, { 0.78f, 1, 0, 0 },
                                  { 0.62f, 0.6f, 0, 0 }, { 0.86f, 0.85f, 0, 1 }, { 0.75f, 0.5f, 0, 0 }, { 0.78f, 0.85f, 1, 0 } };
    enum { N = sizeof W / sizeof *W, STEPS = 1000 };
    for (int a = 0; a < N; a++) for (int b = 0; b < N; b++) {
        float before[2] = { 0, 0 };
        for (int i = 0; i <= STEPS; i++) {
            float v[4], got[2];
            for (int k = 0; k < 4; k++) v[k] = W[a][k] + (W[b][k] - W[a][k]) * (float)i / STEPS;
            run(v[0], v[1], v[2], v[3], got);
            assert(got[0] <= v[0] && got[1] <= v[1] && got[0] >= fminf(v[0], 0.7499f) && got[1] >= fminf(v[1], 0.4999f));
            if (i) assert(fabsf(got[0] - before[0]) < 0.005f && fabsf(got[1] - before[1]) < 0.01f);
            before[0] = got[0]; before[1] = got[1];
        }
    }
    puts("yellow tint: ok");
    return 0;
}
