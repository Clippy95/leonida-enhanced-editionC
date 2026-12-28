/* needs: gPRN */
/* Aiming while lying, asm/prone_aim.asm run for real: the Prone row's lines go into a block laid out like the game, each of the six
   calls is made from its place, and what they call is played here. x86-64 with AVX only. */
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

static uint8_t *g_mem;
static uint8_t *at(uint32_t rva) { return g_mem + rva; }
#define U32(p) (*(uint32_t *)(p))
#define PTR(p) (*(void **)(p))
struct pr_aim { uint32_t let, asked, empty, why; };
#define BOX (*(struct pr_aim *)at(0xE81D280u))
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }
static void row(int on) { for (uint32_t i = 2; i < N_LINES(gPRN); i++) if (on || i > 2) line(&gPRN[i], on ? gPRN[i].new_ : gPRN[i].orig); }

enum { LONG = 0x2CA88393, SHORT = 0x74D02303, SMG = (int)0xE13822EB, SWAP = 0x438ACF8C, HEAVY = (int)0xB1AEBE06,
       AIM = (int)0xB01E2F36, SIGHTS = 0x1F007C10, SHOOT = 0x685AA5CD, HOLD = (int)0x981F195B, RELOAD = 0x5DA46B68,
       PLAYER = 0x6F0783F5, LUCIA = (int)0xD058819F, PRONE = 0x5BEE0E55, CROUCH = (int)0xE6612D14, STAND = 0x1BBBAD68,
       NORMAL = (int)0xE4DF46D5, INJURED = (int)0xE04AF11C };

/* a function of the game leaves nothing in the registers it may use */
#define SPOIL() __asm__ volatile("mov $-1, %%rcx; mov %%rcx, %%rdx; mov %%rcx, %%rsi; mov %%rcx, %%rdi; mov %%rcx, %%r8; mov %%rcx, %%r9; mov %%rcx, %%r10; mov %%rcx, %%r11; vzeroall" \
                ::: "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3")
#define ALIGNED() assert(!((uintptr_t)__builtin_frame_address(0) & 15))
static uint32_t asks, says, him = 0x60007;
static uint32_t ask(uint32_t who) { ALIGNED(); assert(who == him); asks++; SPOIL(); return 0xABCD00u | says; }

struct args { uint64_t a[4]; };
struct keys { uint32_t room, count, k[18]; };
static struct keys heard[3]; static uint32_t walks; static uint64_t answers[2]; static struct args sent;
static uint64_t walk(void *tree, struct keys *q, struct args a) {
    ALIGNED(); assert(tree == (void *)0x7777 && walks < 2 && !memcmp(&a, &sent, sizeof a));
    memset((void *)(uintptr_t)&a, 0xEE, sizeof a); __asm__ volatile("" :: "m"(a));      /* its own copy: it may write there */
    heard[walks] = *q; uint64_t r = answers[walks++]; SPOIL(); return r;
}

__attribute__((visibility("hidden"))) uint64_t g_site, g_rdi, g_rsi, g_out[8];
__attribute__((visibility("hidden"))) struct args *g_args = &sent;
/* a call from its place in the game: arguments on the stack, known values in what has to stay */
__asm__(".text\n.globl from_site\nfrom_site:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15; sub $0x28, %rsp\n"
        "mov g_args(%rip), %rax; vmovups (%rax), %ymm0; vmovups %ymm0, (%rsp)\n"
        "mov $0x5511, %ebx; mov $0x5522, %ebp; mov $0x5533, %r12d; mov $0x5544, %r13d; mov $0x5555, %r14d; mov $0x5566, %r15d\n"
        "mov g_rdi(%rip), %rdi; mov g_rsi(%rip), %rsi; jmp *g_site(%rip)\n"
        ".globl site_done\nsite_done: mov %rax, g_out(%rip); mov %rbx, 8+g_out(%rip); mov %rbp, 16+g_out(%rip); mov %r12, 24+g_out(%rip)\n"
        "mov %r13, 32+g_out(%rip); mov %r14, 40+g_out(%rip); mov %r15, 48+g_out(%rip); mov %rsp, 56+g_out(%rip)\n"
        "add $0x28, %rsp; pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void from_site(void), site_done(void);
static void to_c(uint32_t rva, void (*f)(void)) { uint8_t c[12] = { 0x48, 0xBA, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE2 }; uint64_t p = (uint64_t)(uintptr_t)f; memcpy(c + 2, &p, 8); memcpy(at(rva), c, 12); }
static uint64_t call_from(uint32_t site, uint64_t rdi, uint64_t rsi) {
    g_site = (uint64_t)(uintptr_t)at(site); g_rdi = rdi; g_rsi = rsi; from_site();
    static const uint64_t kept[] = { 0x5511, 0x5522, 0x5533, 0x5544, 0x5555, 0x5566 };
    assert(!memcmp(g_out + 1, kept, sizeof kept)); return g_out[0];
}
/* a getter of the game: the component of ped `him`, nothing for any other; rax, rcx and rdi change */
static void getter(uint32_t rva, void *component) {
    uint8_t c[] = { 0x31, 0xC0, 0x81, 0xFF, 0, 0, 0, 0, 0x75, 0x0A, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0x48, 0x83, 0xC9, 0xFF, 0x48, 0x89, 0xCF, 0xC3 };
    memcpy(c + 4, &him, 4); memcpy(c + 12, &component, 8); memcpy(at(rva), c, sizeof c);
}

static uint8_t ped[0x200], stance[0x2000], aim[0x1100], how[0x1000], hands[0x200], view[0x100];
static uint8_t views[0x800000];
static struct { uint8_t to_id[0x24]; uint32_t id; } acts[3] = { { .id = 0xE6454F59 }, { .id = 0x4830A7C7 }, { .id = 0x25FDCB4E } };
static void *done[3] = { &acts[0], &acts[1], &acts[2] };
static struct { uint8_t to_count[0xE94]; uint32_t count; void **list; } prompts = { .count = 0, .list = done };
#define VIEWS_AT (views + (uint64_t)(0x7FFF & 0x00572bd4) * 0x110)
static void first_person(int is) { U32(view + 0x98) = is ? 2 : 1; }
/* he lies, long gun in his hands, L2 held, third person */
static void fresh(void) {
    memset(at(0xE81D280u), 0, sizeof(struct pr_aim)); asks = says = 0;
    PTR(at(SI_PROMPTS)) = &prompts; prompts.count = 2;
    PTR(at(PLAYER_PED)) = ped; U32(ped + 0x9C) = him;
    U32(stance + 0x14) = U32(stance + 0x18) = 2; PTR(stance + 0x1EB0) = hands; U32(hands + 0xE0) = LONG;
    getter(PA_STANCE, stance); getter(PA_AIM, aim); PTR(aim + 0x1078) = how; U32(how + 0xCB0) = 0x800000; U32(how + 0xC58) = 2;
    U32(at(FOV_REG_CNT)) = 0x8000; PTR(at(FOV_REG_TBL)) = views; memset(VIEWS_AT, 0, 0x110);
    U32(VIEWS_AT + 0x10 + 0x30) = 0x2b95ea5e; PTR(VIEWS_AT + 0x18 + 0x30) = view; first_person(0);
}
static int lift(void) { return (uint8_t)call_from(PA_LIFT, him, 1); }
static int use(void) { return (uint8_t)call_from(PA_USE, him, 1); }
/* both say v, the game's own question was made once by each */
static void both(int v, uint32_t why) {
    asks = 0; BOX = (struct pr_aim){ 0 };
    assert(lift() == v && use() == v && asks == 2 && BOX.let == (v && !says ? 1u : 0u) && BOX.why == why && !BOX.asked && !BOX.empty);
}

static void may_he(void) {
    static const int guns[] = { LONG, SHORT, SMG, SWAP };
    for (int i = 0; i < 4; i++) { fresh(); U32(hands + 0xE0) = (uint32_t)guns[i]; both(1, 0); first_person(1); both(0, 1); first_person(0); U32(how + 0xC58) = 4; both(0, 2); }
    /* what he holds is something else, or nothing */
    static const uint32_t others[] = { (uint32_t)HEAVY, 0x3B8F078A, 0x84744457, 0, 0xFFFFFFFF };
    for (int i = 0; i < 5; i++) { fresh(); U32(hands + 0xE0) = others[i]; both(0, others[i]); }
    fresh(); PTR(stance + 0x1EB0) = NULL; both(0, 3);
    /* red dot and iron sights in third person */
    fresh(); U32(how + 0xC58) = 3; both(1, 0);
    /* jump while he aims: the game lifts him, wherever it is in the list; his weapon stays his */
    fresh(); prompts.count = 3; assert(!lift() && use() && !BOX.let && !BOX.why);
    done[0] = &acts[2]; assert(!lift()); prompts.count = 1; assert(!lift()); done[0] = &acts[0]; assert(lift()); prompts.count = 0; assert(lift());
    /* L2, R2 and the third bit; without any of them the stance function is left alone, his weapon is still his */
    for (int b = 0; b < 32; b++) {
        fresh(); U32(how + 0xCB0) = 1u << b;
        assert(lift() == (b == 18 || b == 22 || b == 23) && use() == 1 && !BOX.why);
    }
    fresh(); U32(how + 0xCB0) = 0; U32(hands + 0xE0) = (uint32_t)HEAVY; assert(!lift() && !use() && !BOX.why && !BOX.let);
    /* lying down or getting up counts as lying, any other stance is the game's */
    for (uint32_t a = 0; a < 6; a++) for (uint32_t b = 0; b < 6; b++) { fresh(); U32(stance + 0x14) = a; U32(stance + 0x18) = b; both(a == 2 || b == 2, 0); }
    /* no player, another ped, parts missing: the game's answer */
    fresh(); PTR(at(PLAYER_PED)) = NULL; both(0, 0);
    fresh(); U32(ped + 0x9C) = him + 1; both(0, 0);
    fresh(); getter(PA_STANCE, NULL); both(0, 0);
    fresh(); getter(PA_AIM, NULL); both(0, 0);
    fresh(); PTR(aim + 0x1078) = NULL; both(0, 0);
    /* no list of views, or his is not in it: not first person */
    fresh(); first_person(1); U32(at(FOV_REG_CNT)) = 0; both(1, 0);
    fresh(); first_person(1); PTR(at(FOV_REG_TBL)) = NULL; both(1, 0);
    fresh(); first_person(1); U32(VIEWS_AT + 0x40) = 1; both(1, 0);
    fresh(); PTR(VIEWS_AT + 0x48) = NULL; both(1, 0);
    /* a yes of the game stays one, whoever it is */
    fresh(); says = 1; both(1, 0); PTR(at(PLAYER_PED)) = NULL; U32(hands + 0xE0) = 0; both(1, 0);
}

static void questions(void) {
    static const uint32_t sites[] = { PA_CLIPS, PA_CLIPS2, PA_SWEEPS, PA_SWEEPS2 };
    static const int cls[] = { LONG, SHORT, SMG, SWAP, HEAVY, 0 }, does[] = { AIM, SIGHTS, SHOOT, HOLD, RELOAD, 0 }, who[] = { PLAYER, LUCIA, 0x1234, 0 },
                     lie[] = { PRONE, CROUCH, STAND, 0 }, hurt[] = { NORMAL, INJURED };
    static const uint32_t counts[] = { 0, 7, 8, 18 };
    uint32_t ours = 0, theirs = 0;
    fresh();
    for (int s = 0; s < 4; s++) for (int c = 0; c < 6; c++) for (int d = 0; d < 6; d++) for (int w = 0; w < 4; w++) for (int l = 0; l < 4; l++)
        for (int h = 0; h < 2; h++) for (int n = 0; n < 4; n++) for (int found = 0; found < 3; found++) {
            struct keys q = { 18, counts[n], { 0 } };
            for (uint32_t i = 0; i < 18; i++) q.k[i] = 0x100 + i;
            q.k[1] = (uint32_t)cls[c]; q.k[2] = (uint32_t)does[d]; q.k[3] = (uint32_t)who[w]; q.k[6] = (uint32_t)lie[l]; q.k[7] = (uint32_t)hurt[h];
            struct keys was = q, other = q;
            int mine = c < 3 && d < 3 && w < 2 && !l && counts[n] >= 8;
            other.k[3] = PLAYER;
            if (s < 2) { other.k[2] = SIGHTS; other.k[7] = (uint32_t)NORMAL; if (cls[c] == SMG) other.k[1] = LONG; }
            else { other.k[1] = LONG; other.k[2] = (uint32_t)AIM; }
            for (int i = 0; i < 4; i++) sent.a[i] = 0x1111111111111111u * (uint32_t)(i + 1) + (uint32_t)c;
            answers[0] = found == 1 ? 0x12345678ABCDull : 0; answers[1] = found == 2 ? 0x9988776655ull : 0; walks = 0;
            BOX = (struct pr_aim){ 0 };
            uint64_t r = call_from(sites[s], 0x7777, (uint64_t)(uintptr_t)&q);
            assert(!memcmp(&q, &was, sizeof q) && !memcmp(&heard[0], mine ? &other : &was, sizeof q) && !BOX.let && !BOX.why);
            if (!mine) { assert(walks == 1 && r == answers[0] && !BOX.asked && !BOX.empty); theirs++; continue; }
            ours++;
            if (found == 1) assert(walks == 1 && r == answers[0] && BOX.asked == 1 && !BOX.empty);
            else assert(walks == 2 && r == answers[1] && !memcmp(&heard[1], &was, sizeof q) && !BOX.asked && BOX.empty == 1);
        }
    assert(ours == 4 * 3 * 3 * 2 * 2 * 2 * 3 && theirs > 20000);
}

int main(void) {
    g_mem = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(g_mem != MAP_FAILED);
    for (uint32_t i = 3; i < N_LINES(gPRN); i++) { assert(gPRN[i].n == 5); to_c(gPRN[i].rva + 5, site_done); }
    to_c(PA_ASK, (void (*)(void))ask); to_c(PA_WALK, (void (*)(void))walk);

    /* off: the game's own calls, with the game's own keys, and he may not */
    row(0); fresh(); both(0, 0);
    struct keys q = { 18, 18, { [1] = LONG, [2] = (uint32_t)AIM, [3] = PLAYER, [6] = PRONE } }; answers[0] = 5;
    assert(call_from(PA_CLIPS, 0x7777, (uint64_t)(uintptr_t)&q) == 5 && walks == 1 && !memcmp(&heard[0], &q, sizeof q));
    row(1); may_he(); questions();
    row(0); fresh(); both(0, 0);
    puts("aiming while lying: all tests passed");
    return 0;
}
