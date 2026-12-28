/* needs: HAS_WORLD */
/* asm/looks_hair.asm run as the game runs it: its own call, a made-up job, and what the lookup behind it gets. Every list ends at a page nobody may
   read. The game's whole dressing step was run with it outside of these tests (both versions, real piece file). */
#define _GNU_SOURCE
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop
#define BOX 0xE81E100u
#define HAIR 0x864B03AEu
#define BEARD 0x44D2709Fu
#define USUAL 0x44E21C90u
#define JASON 0x1FFA54DCu
#define LUCIA 0x144E6EE3u
struct piece { uint32_t number, a, form, kind, b, c; };
struct slot { uint64_t hair[4], beard[4]; uint32_t colour, none; };
struct box { uint32_t sel[2], done, none; struct slot slot[16]; };

static uint8_t *B; static uint64_t asked[2]; static int finds;
static void *find(uint64_t list, uint64_t number) { assert(!((uintptr_t)__builtin_frame_address(0) & 15)); asked[0] = list; asked[1] = number; finds++; return (void *)0x1234; }
static uint64_t kept[7];
__asm__(".text\nstep: push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15; push %r9; push %r9;\n"   /* site, job, piece, result, list, kept */
        "mov %rdi,%rax; mov %rsi,%r11; mov %rcx,%r15; mov %r8,%rdi; mov (%rdx),%esi;\n"
        "mov $0x1111,%ebx; mov $0x2222,%ebp; mov $0x3333,%r12d; mov $0x4444,%r13d; mov $0x5555,%r14d; call *%rax;\n"
        "pop %r9; pop %r9; mov %rbx,(%r9); mov %rbp,8(%r9); mov %r12,16(%r9); mov %r13,24(%r9); mov %r14,32(%r9); mov %r15,40(%r9); mov %rax,48(%r9);\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
void step(void *site, void *job, const void *piece, void *result, uint64_t list, uint64_t *kept);
static void put(uint32_t rva, const char *h, uint32_t n) { for (uint32_t i = 0; i < n; i++) { unsigned v; assert(sscanf(h + 2 * i, "%2x", &v) == 1); B[rva + i] = (uint8_t)v; } }

static uint8_t *g_edge[2];                 /* two rooms, each with a forbidden page behind it */
static void *room(int i, size_t n) { return g_edge[i] - n; }
static uint8_t job[0x400], was_job[sizeof job], res[0x80];
static struct box *box;
static uint64_t num(int slot, int i) { return (uint64_t)slot << 32 | 0xA000u | (uint32_t)i; }
static void slots(void) { memset(box, 0, sizeof *box); for (int s = 1; s <= 16; s++) { for (int i = 0; i < 4; i++) { box->slot[s - 1].hair[i] = num(s, i); box->slot[s - 1].beard[i] = num(s, 4 + i); } box->slot[s - 1].colour = 0xC0000u + (uint32_t)s; } }
/* one result: which slot's numbers it has now (+ 100 = the beard's), 0 = nothing was put in */
static int run(struct piece *p, uint32_t n, uint32_t at, uint32_t *lines, uint32_t nlines) {
    memset(job, 0xEE, sizeof job); memset(res, 0, sizeof res); finds = 0;
    memcpy(job + 0x114, &n, 4); memcpy(job + 0x118, &p, 8); memcpy(job + 0x2AC, &nlines, 4); memcpy(job + 0x2B0, &lines, 8); memcpy(was_job, job, sizeof job);
    uint32_t done = box->done; struct piece one = p ? p[at] : (struct piece){ 7, 0, USUAL, HAIR, 0, 0 }, before = one;
    step(B + LH_SITE, job, &one, res, 0x99, kept);
    assert(finds == 1 && asked[0] == 0x99 && (uint32_t)asked[1] == one.number && kept[6] == 0x1234 && !memcmp(job, was_job, sizeof job) && !memcmp(&one, &before, sizeof one));
    assert(kept[0] == 0x1111 && kept[1] == 0x2222 && kept[2] == 0x3333 && kept[3] == 0x4444 && kept[4] == 0x5555 && kept[5] == (uintptr_t)res);
    uint64_t v[16]; memcpy(v, res, sizeof v);
    for (int i = 0; i < 16; i++) if (i < 2 || i > 5) assert(!v[i]);
    int s = (int)(v[2] >> 32), k = (int)(v[2] & 7);
    for (int i = 0; i < 4; i++) assert(v[2 + i] == (s ? num(s, k + i) : 0));
    assert(box->done == done + !!s);
    return s + (k ? 100 : 0);
}
static struct piece P(uint32_t number, uint32_t kind, uint32_t form) { return (struct piece){ number, 0, form, kind, 0, 0 }; }

int main(void) {
    B = mmap(NULL, 0xE820000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); assert(B != MAP_FAILED);
    for (int i = 0; i < 2; i++) { uint8_t *m = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); assert(m != MAP_FAILED && !mprotect(m + 0x3000, 0x1000, PROT_NONE)); g_edge[i] = m + 0x3000; }
    for (int i = 0; i < N_LINES(gLH); i++) put(gLH[i].rva, gLH[i].new_, gLH[i].n);
    assert(gLH[1].rva == LH_SITE && gLH[0].n <= 0x100);
    B[LH_SITE + 5] = 0xC3;
    uint8_t to[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; void *f = (void *)find; memcpy(to + 2, &f, 8); memcpy(B + LH_FIND, to, 12);
    box = (struct box *)(B + BOX); slots();

    enum { N = 6, CUT = 2, STUBBLE = 3, CLOTHES = 4 };
    struct piece *p = room(0, N * sizeof *p); uint32_t *c = room(1, 6 * 4);
#define FILL(head) do { p[0] = P(1, 0x1D4C528A, USUAL); p[1] = P(2, 0xD7C6BADD, USUAL); p[CUT] = P(0xA187DEC1, HAIR, USUAL); p[STUBBLE] = P(0x6CE0DDAA, BEARD, USUAL); p[CLOTHES] = P(3, 0xB7174333, USUAL); p[5] = P(head, 0x378AD10C, USUAL); } while (0)
#define LINES3() do { c[0] = 5; c[1] = 6; c[2] = HAIR; c[3] = 0x111; c[4] = 7; c[5] = 8; } while (0)
    static const uint32_t HEADS[] = { JASON, LUCIA, 0xA4EE28A8u, 0x32711341u, 0x4242u }; static const int WHO[] = { 0, 1, 1, -1, -1 };   /* Jason's other head is not his look's */
    for (int h = 0; h < 5; h++) for (uint32_t s = 0; s < 20; s++) for (uint32_t o = 0; o < 20; o += 19) {
        FILL(HEADS[h]); LINES3(); int who = WHO[h]; box->sel[0] = who ? o : s; box->sel[1] = who == 1 ? s : who ? s : o;
        int want = who >= 0 && s <= 16 ? (int)s : 0;
        assert(run(p, N, CLOTHES, c, 6) == 0 && c[3] == (want ? 0xC0000u + s : 0x111));     /* the colour is there with the first result, whatever piece it is */
        LINES3(); assert(run(p, N, CUT, c, 6) == want && c[3] == (want ? 0xC0000u + s : 0x111) && run(p, N, STUBBLE, c, 6) == (want ? want + 100 : 0));
        assert(c[0] == 5 && c[1] == 6 && c[2] == HAIR && c[4] == 7 && c[5] == 8);
        p[CUT].form = 0x612D31EA; p[STUBBLE].form = 0x93BE327E; assert(!run(p, N, CUT, c, 6) && !run(p, N, STUBBLE, c, 6));   /* hidden; under a hat */
    }
    /* numbers no payload writes, slots nobody has written, no beard */
    FILL(JASON); LINES3();
    static const uint32_t WILD[] = { 17, 0x7FFFFFFF, 0x80000000u, 0xFFFFFFFF };
    for (int i = 0; i < 4; i++) { box->sel[0] = box->sel[1] = WILD[i]; assert(!run(p, N, CUT, c, 6) && c[3] == 0x111); }
    box->sel[0] = 4; memset(&box->slot[3], 0, sizeof box->slot[3]); uint32_t done = box->done; step(B + LH_SITE, job, &p[CUT], res, 0x99, kept); assert(c[3] == 0x111 && box->done == done + 1);
    for (int i = 0; i < 0x80; i++) assert(!res[i]);          /* all 0: the game fills it as ever */
    slots(); box->sel[0] = 3;
    /* lists that are not as they should be: the game's own way, and nothing behind their end is read */
    assert(!run(p, 0, CUT, c, 6) && !run(p, 256, CUT, c, 6) && !run(p, 0xFFFFFFFF, CUT, c, 6) && !run(NULL, N, 0, c, 6) && c[3] == 0x111);
    assert(run(p, N, CUT, NULL, 6) == 3 && run(p, N, CUT, c, 0) == 3 && run(p, N, CUT, c, 511) == 3 && run(p, N, CUT, c, 0xFFFFFFFE) == 3 && c[3] == 0x111);
    c[2] = 9; assert(run(p, N, CUT, c, 6) == 3 && c[3] == 0x111 && run(p, N, CUT, c, 5) == 3 && c[5] == 8);
    uint32_t *line = room(1, 510 * 4); memset(line, 0, 510 * 4); line[0] = HAIR; assert(run(p, N, CUT, line, 510) == 3 && line[1] == 0xC0003);
    struct piece *most = room(0, 255 * sizeof *most); memset(most, 0, 255 * sizeof *most); most[254] = P(JASON, 0, USUAL); most[0] = P(5, HAIR, USUAL); assert(run(most, 255, 0, line, 2) == 3);
    most[254].number = 6; assert(!run(most, 255, 0, line, 2));
    puts("The looks' own hair tests passed");
    return 0;
}
