/* stickshop.h: the Manifesticks in the game's shops. The game's data is made here as the game has it, and asked as the game asks it
   (natives 0x6B158D0, 0x6B16B40 and the search of a price, 01.003.001). The code of asm/stick_ask.asm is only noted as put in or not. */
#include <assert.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include "data_shops.h"
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000; static int g_own = 1, wanted = 1, g_cfg[2] = { 1, 1 }, gone, odd, late, closes, fails, writes, slept, stopped, stops, no_stop, ro_at_stop; static char logged[1 << 16], checked[256];
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); assert(n < sizeof logged - 600); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
static void check_value(const char *w, int ok, const char *f, ...) { va_list v; int n = sprintf(checked, "%s %d ", w, ok); va_start(v, f); vsnprintf(checked + n, sizeof checked - n, f, v); va_end(v); }
static int own_gone(pid_t p) { (void)p; return gone; }
static int uc_wanted(void) { return wanted; }
static uint64_t page_at, page_xor; static int page_level; static uint64_t *drops, drop_to;   /* the game changes this in the moment it is stopped */
static int game_stop(void) { assert(!stopped); if (gone || no_stop) return -1; stopped = 1; stops++; if (ro_at_stop) { ro_at_stop = 0; page_level = 12; page_xor = 2; } if (drops) { *drops = drop_to; drops = NULL; } return 0; }
static void game_cont(void) { assert(stopped); stopped = 0; }
static int code_in, code_fails, code_writes;                      /* gSTK: 1 in, 0 not, -1 somebody else's */
#define N_LINES(a) (int)(sizeof(a) / sizeof *(a))
static int live_state(const struct pline *l, int n) { assert(l == gSTK && n == 4); return code_in; }
static int live_write(const struct pline *l, int n, int on) { assert(l == gSTK && n == 4 && on && !code_in && !gone); code_writes++; if (code_fails) return -1; code_in = 1; return 0; }
static int cfg_index(const char *n) { assert(!strcmp(n, "Uncensored")); return 1; }

/* the game */
struct list { void *at; uint16_t n, room; uint32_t pad; };
struct node { uint32_t key, w[5]; struct list kids, items; };
struct item { uint32_t item, w[5]; };
struct type { uint32_t type, pad; struct list nodes, items; };
struct stock { uint32_t list, type; struct list items, never; };
struct price { uint32_t item, pad; uint64_t a; uint32_t item2, pad2; struct list actions; };
struct action { uint32_t action, many; uint64_t a; struct list costs; uint64_t b[2]; };
struct shops { uint64_t vt, b; struct list types, of_type, stock; };
struct prices { uint64_t vt, b[5]; struct list all; };
#define VAPE 0xDBECA8C0u
#define VIT  0x06210773u
#define PURE 0x38586BE1u
#define MOUNT 0x38509505u                                       /* the two before Pure's place, as in the game */
#define FLATDECK 0x38535C4Cu
#define JOINT 0xA1DE5A95u
#define WATER 0x54A26FADu
#define MANY 25000
struct world {
    struct shops s; struct prices p; struct type type[4]; struct node node[8], *kids[4][2]; struct item in[4][66]; struct stock stock[400]; struct { uint32_t type, pad; struct list items; } of_type[1]; uint32_t pair[6][70][2];
    struct price price[MANY]; struct action act[3], two[2], mount[2], flat[3]; uint32_t cost[6][2];
};
static struct world *W, *w2; static struct shops *shops; static struct prices *prices; static uint64_t shops_file, prices_file;
static uint8_t own[0x2000], *mem; static uint64_t pristine_sum; static struct price was[MANY]; static int A;   /* mem: 3.1.0's price list; was: the game's own; A: where the mount stands */
#define L(p, k) (struct list){ (p), (k), (k), 0 }
static void drop(struct world *w) { free(((void **)w)[-1]); }
static struct world *make(void) {
    /* placed so that a page ends between the mount and Flatdeck (from the second world on: A is known then) */
    uint8_t *raw = aligned_alloc(4096, (sizeof(struct world) + 3 * 4096) & ~4095ull); memset(raw, 0, (sizeof(struct world) + 3 * 4096) & ~4095ull);
    struct world *w = (void *)(raw + 8192 - ((offsetof(struct world, price) + (A + 1) * sizeof(struct price)) & 4095)); int k = 0; ((void **)w)[-1] = raw;
    static const uint32_t T[4] = { 0x154B9850, 0x15812A9B, 0x2F2D35E0, 0x926C187C };   /* food and drink, guns, kiosk, convenience store */
    w->s.of_type = L(w->of_type, 1); w->of_type[0].type = T[3]; w->of_type[0].items = L(w->pair[4], 1); w->pair[4][0][0] = VAPE;
    w->s.types = L(w->type, 4); w->s.stock = L(w->stock, 400); w->p.all = L(w->price, MANY);
    for (int i = 0; i < 4; i++) {
        w->type[i] = (struct type){ T[i], 0, L(w->kids[i], 1), L(0, 0) }; w->kids[i][0] = &w->node[2 * i]; w->kids[i][1] = &w->node[2 * i + 1];
        w->node[2 * i] = (struct node){ 0x11, { 0 }, L(&w->kids[i][1], 1), L(0, 0) }; w->node[2 * i + 1] = (struct node){ 0x34D76B62, { 7, 8, 9, 1, 0 }, L(0, 0), L(w->in[i], 3) };
        w->in[i][0] = (struct item){ WATER, { 1, 2, 3, 4, 5 } }; w->in[i][1] = (struct item){ VAPE, { 6, 7, 8, 9, 10 } }; w->in[i][2] = (struct item){ JOINT, { 1, 2, 3, 4, 6 } };
    }
    for (int i = 0; i < 400; i++) w->stock[i] = (struct stock){ 0x1000u * (i + 1), T[1], L(w->pair[5], 40), L(0, 0) };
    for (int i = 0; i < 70; i++) w->pair[5][i][0] = 0x1000 + i;
    w->stock[3] = (struct stock){ 0x011C9180, T[2], L(w->pair[0], 1), L(0, 0) }; w->pair[0][0][0] = VAPE;
    w->stock[200] = (struct stock){ 0x848E393D, T[0], L(w->pair[1], 3), L(0, 0) }; w->pair[1][0][0] = WATER; w->pair[1][0][1] = 5; w->pair[1][1][0] = JOINT; w->pair[1][2][0] = VAPE; w->pair[1][2][1] = 77;
    w->stock[399] = (struct stock){ 0xD034B08C, T[0], L(w->pair[2], 1), L(0, 0) }; w->pair[2][0][0] = VAPE;
    w->stock[7] = (struct stock){ 0x2222, T[0], L(w->pair[3], 70), L(0, 0) }; w->pair[3][69][0] = VAPE;     /* too long */
    w->stock[8] = (struct stock){ 0x3333, T[3], L(w->pair[4], 1), L(w->pair[0], 1) };                                                  /* a convenience store: not a counter we know */
    for (int i = 0; i < 3; i++) { w->cost[i][0] = 0x7C407083; w->cost[i][1] = i ? i == 1 ? 5 : 12 : 1; w->act[i] = (struct action){ 0xC96FEC6B, 1, 0, L(w->cost[i], 1), { 0 } }; }
    w->two[0] = (struct action){ 0x3B79583B, 1, 0, L(w->cost[2], 1), { 0 } }; w->two[1] = w->act[1];      /* Vitality has a second action, as in the game; here one that costs something too */
    for (int i = 3; i < 6; i++) { w->cost[i][0] = 0x7C407083; w->cost[i][1] = i == 3 ? 25 : i == 4 ? 1750000 : 68750; }
    w->mount[0] = w->flat[0] = (struct action){ 0x82F1E033, 1, 0, L(0, 0), { 0 } }; w->mount[1] = (struct action){ 0xC96FEC6B, 1, 0, L(w->cost[3], 1), { 0 } };
    w->flat[1] = (struct action){ 0xC96FEC6B, 1, 0, L(w->cost[4], 1), { 0 } }; w->flat[2] = (struct action){ 0xF84593A4, 1, 0, L(w->cost[5], 1), { 0 } };
    for (uint32_t i = 0; k < MANY; i++) {
        uint32_t id = i * (0xFFFFFFFFu / MANY) + 3;
        if (id > MOUNT && id < PURE) continue;
        if (k && w->price[k - 1].item < MOUNT && id > PURE) { A = k; w->price[k++] = (struct price){ MOUNT, 0, 9, MOUNT, 0, L(w->mount, 2) }; w->price[k++] = (struct price){ FLATDECK, 0, 9, FLATDECK, 0, L(w->flat, 3) }; }
        if (k && w->price[k - 1].item < VIT && id > VIT) { w->price[k] = (struct price){ VIT, 0, 9, VIT, 0, L(w->two, 2) }; if (++k == MANY) break; }
        if (k && w->price[k - 1].item < VAPE && id > VAPE) { w->price[k] = (struct price){ VAPE, 0, 9, VAPE, 0, L(&w->act[2], 1) }; if (++k == MANY) break; }
        w->price[k++] = (struct price){ id, 0, 9, id, 0, L(&w->act[0], 1) };
    }
    return w;
}
static int phys_rw(uint64_t a, void *p, size_t n, int w);
/* page tables, made while they are asked: every page may be read and written, but for one, where the entry of one level (or of all, 0) is another */
static uint64_t g_dmap = 0x100000000000ull, g_cr3 = 0x1000 | 0x18; static int page_big; static struct { uint64_t from, va; int sh; } tab[4096] = { { 0, 0, 39 } }; static int n_tab = 1;
static long kernel_getlong(intptr_t at) {
    uint64_t o = (uint64_t)at - g_dmap, t = o >> 12; assert(t >= 1 && t <= (uint64_t)n_tab && !(o & 7)); int sh = tab[t - 1].sh, k; uint64_t va = tab[t - 1].va | (o >> 3 & 511) << sh, e;
    uint64_t flip = page_at && page_at >> sh == va >> sh && (!page_level || page_level == sh) ? page_xor : 0;
    if (sh == 12 || (sh == 21 && page_big)) e = 0x8000000000000007ull | (va & 0xffffff000ull) | (sh == 21 ? 0x80 : 0) | (va >> sh & 1) << 9 | (va >> sh & 1) << 5 | (va >> sh & 1) << 6;   /* accessed, written, and the kernel's own bit: another in every second page */
    else { for (k = 0; k < n_tab && tab[k].from != o; k++) { } if (k == n_tab) { assert(k < 4096); tab[k].from = o; tab[k].va = va; tab[k].sh = sh - 9; n_tab++; } e = 0x67 | (uint64_t)(k + 1) << 12; }
    return (long)(e ^ flip);
}
static int usleep_(unsigned us);
#define usleep usleep_
#include "../stickshop.h"
static uint8_t *at(uint64_t a);
#define AT(l) ((void *)at((uint64_t)(l).at))                    /* a list of ours lies in our block, moved like the game */
static uint64_t sum(const struct world *w) { uint64_t h = 1; for (size_t i = 0; i < sizeof *w / 8; i++) h = h * 1000003 ^ ((const uint64_t *)w)[i]; return h; }
static int sold(uint32_t item, uint32_t list) { struct stock *s = shops->stock.at; for (int i = 0; i < shops->stock.n; i++) if (s[i].list == list) for (int k = 0; k < s[i].items.n; k++) if (((uint32_t (*)[2])AT(s[i].items))[k][0] == item) return 1; return 0; }
static struct price *find(uint32_t item) {                    /* as the game searches: halves, then a look */
    struct price *l = prices->all.at, *p = l; size_t n = prices->all.n;
    while (n) { size_t h = n / 2; if (p[h].item < item) { p += h + 1; n -= h + 1; } else n = h; }
    return p == l + prices->all.n || p->item != item ? NULL : p;
}
static int cost(uint32_t item) {
    struct price *p = find(item); if (!p) return 0;
    assert(p->item2 == item); struct action *a = p->actions.at;
    for (int i = 0; i < p->actions.n; i++) if (a[i].action == 0xC96FEC6B) { assert(a[i].costs.n == 1); uint32_t *c = a[i].costs.at; assert(c[0] == 0x7C407083); return (int)c[1]; }
    return 0;
}
/* every item of the game is found with its own entry, byte for byte; the mount may be away */
static void all_found(int near) { for (int i = near ? A - 200 : 0; i < (near ? A + 200 : MANY); i++) { struct price *p = find(was[i].item); assert(p ? !memcmp(p, &was[i], sizeof *p) : i == A); } }
/* what asm/stick_ask.asm reads: a stick is seen by the player only while everything it needs stands */
static uint32_t price_of(int k) { uint32_t v; memcpy(&v, own + 0x20 + 4 * k, 4); return v; }
static int seen(void) { return !!price_of(0) + 2 * !!price_of(1); }
/* no reader may ever run past the end of a list, whatever was written last */
static void readers(void) {
    if (odd) return;
    for (int i = 0; i < 4; i++) { struct list *l = &W->node[2 * i + 1].items; struct item *t = AT(*l); for (int k = 0; k < l->n; k++) assert(t[k].item == WATER || t[k].item == VAPE || t[k].item == JOINT || t[k].item == VIT || t[k].item == PURE); assert(t[0].item == WATER && t[1].item == VAPE); }
    assert(sold(VAPE, 0x848E393D) && sold(JOINT, 0x848E393D) && sold(VAPE, 0x011C9180) && !sold(VIT, 0x2222) && !sold(VIT, 0x3000));
    struct price *p = prices->all.at; for (int i = 1; i < prices->all.n; i++) if (p[i].item <= p[i - 1].item && !(i == A + 1 && p[i].item == FLATDECK && p[i - 1].item == FLATDECK)) { assert(!"prices out of order"); }
    assert(cost(VAPE) == 12 && cost(VIT) == 5 && cost(FLATDECK) == 1750000); static unsigned c; all_found(++c & 31);
    assert(!seen());                                          /* the game's lists change only while no stick is shown */
}
static uint8_t *at(uint64_t a) {
    uint64_t r = a - g_base;
    if (a >= g_base && r < 0x10000000) {
        if (r >= 0xE82C000 && r < 0xE82E000) return own + (r - 0xE82C000);
        if (r == SP_SHOPS) return (uint8_t *)&shops;
        if (r == SP_SHOPS - 8) return (uint8_t *)&shops_file;
        if (r == SP_PRICES) return (uint8_t *)&prices;
        if (r == SP_PRICES - 8) return (uint8_t *)&prices_file;
        fprintf(stderr, "no such place %llx\n", (unsigned long long)r); abort();
    }
    return (uint8_t *)a;
}
static struct list *swaps;                                       /* the game changes this list for one look, when ours has been made */
static uint64_t pointer_at; static size_t pointer_n; static int pointer_slept;
static int read_closes;                                        /* the game closes at this read */
static uint64_t zero_at; static int zeros, right, no_read;              /* what is read here comes as zeros, so many times, after it came right so many times */
static uint64_t spoils; static int spoils_n = 1;               /* what is written here arrives wrong, once or so many times */
static int ends; static jmp_buf ended;                         /* Leonida is ended at this write: before it (1) or after it (2) */
static int ends_how;
static int phys_rw(uint64_t a, void *p, size_t n, int w) {
    assert(!gone || (!w && ++late < 16));
    if (a >= g_base && a < g_base + 0x10000000 && a - g_base >= 0xE82C000) assert(a - g_base + n <= 0xE82E000);
    if (w) {
        if (fails && !--fails) return -1;
        writes++; assert(n <= 4096);
        if (ends && !--ends && ends_how == 1) longjmp(ended, 1);
        int ours = a >= g_base && a < g_base + 0x10000000, pair = !ours && a - (uint64_t)prices->all.at < (uint64_t)prices->all.n * 0x28;
        if (pair) {                                           /* one of the two entries, whole, noted before, with the game stopped */
            const struct sp_state *t = (const void *)own;
            assert(stopped && n == 0x28 && (a == (uint64_t)prices->all.at + A * 0x28 || a == (uint64_t)prices->all.at + A * 0x28 + 0x28) && t->pair.at == (uint64_t)prices->all.at + A * 0x28 && !memcmp(t->pair.game, &was[A], 80));
        } else assert(!stopped);
        if (!ours && !pair) {                                          /* the game's data: a pointer or a count, nothing else, and time between the two */
            assert((n == 8 && !(a & 7)) || (n == 4 && (a & 7) == 0));
            uint64_t rec = n == 8 ? a : a - 8;
            if (pointer_at == rec && pointer_n != n && !pointer_slept) assert(!"pointer and count without a wait between them");
            pointer_at = rec; pointer_n = n; pointer_slept = 0;
            uint64_t v = 0; memcpy(&v, p, n);                 /* ours goes in only when it is noted, for a Leonida after this one */
            if (n == 8 && ((v >= g_base + 0xE82C000 && v < g_base + 0xE82E000))) {
                const struct { uint64_t head[5]; uint32_t n, used; struct { uint64_t at; struct list game, ours; } slot[12]; } *s = (const void *)own; int noted = 0;
                for (uint32_t i = 0; i < s->n; i++) noted |= s->slot[i].at == rec && (uint64_t)s->slot[i].ours.at == v;
                assert(noted);
            }
        }
        memcpy(at(a), p, n);
        if (spoils && a == spoils) { at(a)[8] ^= 1; if (!--spoils_n) { spoils = 0; spoils_n = 1; } }
        else if (!ours) readers();
        if (ends_how == 2 && !ends) { ends_how = 0; longjmp(ended, 1); }
        if (closes && !--closes) gone = 1;
        return 0;
    }
    if (read_closes && !--read_closes) gone = 1;
    if (swaps && a == (uint64_t)swaps && n == 12) { swaps->n--; memcpy(p, swaps, n); swaps->n++; swaps = NULL; return 0; }
    memcpy(p, at(a), n); if (zeros && a == zero_at && !right--) { right = 0; zeros--; memset(p, 0, n); if (no_read) return -1; }
    return 0;
}
static int usleep_(unsigned us) { assert(us >= 10000); slept++; pointer_slept = 1; return 0; }
/* a new game at its first look, which only looks; pure 0: a copy where the mount costs something else, so Pure stays out */
static int stops_at; static int stops_since(void) { return stops - stops_at; }
static void fresh(int pure) {
    code_in = code_fails = 0;
    if (w2) drop(w2);
    if (W) drop(W);
    w2 = NULL; W = make(); shops = &W->s; prices = &W->p; shops_file = prices_file = 0x77; memset(own, 0, sizeof own); memset(&g_sp, 0, sizeof g_sp); gone = late = odd = closes = fails = zeros = stopped = no_stop = 0; g_cfg[1] = wanted = 1; logged[0] = 0; pointer_at = 0;
    if (!pure) W->cost[3][1] = 26;
    pristine_sum = sum(W); memcpy(was, W->price, sizeof was); int n = writes; sp_tick(); assert(writes == n && !seen()); stops_at = stops;
}
/* a Leonida after this one: it knows nothing */
static void again(void) { memset(&g_sp, 0, sizeof g_sp); memset(&g_sps, 0xAA, sizeof g_sps); stopped = 0; pointer_slept = 1; }
/* what 3.0.0 to 3.1.0 leave in a game: a longer copy of all prices with Pure in it, in memory of its own, and the list pointed there */
static void old_build(void) {
    sp_tick(); struct sp_state *t = (void *)own; assert(t->pair.at); memset(&t->pair, 0, sizeof t->pair); W->price[A] = was[A]; W->price[A + 1] = was[A + 1];
    struct price *p = (void *)mem; memcpy(p, was, (A + 2) * sizeof *p); memcpy(p + A + 3, was + A + 2, (MANY - A - 2) * sizeof *p); p[A + 2] = *find(VIT); p[A + 2].item = p[A + 2].item2 = PURE;
    memmove(&t->slot[1], &t->slot[0], t->n * sizeof t->slot[0]); t->n++; t->old = (uint64_t)mem; t->slot[0].at = (uint64_t)&prices->all; memcpy(&t->slot[0].game, &prices->all, 16);
    t->slot[0].ours = (struct sp_list){ (uint64_t)mem, MANY + 1, MANY + 1, 0 }; prices->all.at = mem; prices->all.n = MANY + 1; again();
}
static int all_in(int pure) {
    for (int i = 0; i < 4; i++) {
        struct list *l = &W->node[2 * i + 1].items; struct item *t = AT(*l); int guns = i & 1;                 /* and the convenience store */
        if (l->n != (guns ? 3 : 4 + pure) || l->room != l->n) return 0;
        if (!guns) { assert(!memcmp(t, W->in[i], 72) && t[3].item == VIT && !memcmp(t[3].w, W->in[i][1].w, 20)); if (pure) assert(t[4].item == PURE && !memcmp(t[4].w, W->in[i][1].w, 20)); }
    }
    static const uint32_t S[3] = { 0x011C9180, 0x848E393D, 0xD034B08C };
    for (int i = 0; i < 3; i++) if (!sold(VIT, S[i]) || sold(PURE, S[i]) != pure) return 0;
    uint32_t (*e)[2] = AT(W->stock[200].items); assert(e[0][1] == 5 && e[2][1] == 77 && e[3][1] == 77);
    if (sold(VIT, 0x3333) || sold(VIT, 0x2222)) return 0;
    all_found(0);
    struct price *t = prices->all.at;
    if ((uint8_t *)t == mem || prices->all.n != MANY || prices->all.room != MANY) return 0;
    if (pure) { struct price want = *find(VIT); want.item = want.item2 = PURE; assert(!memcmp(&t[A + 1], &want, sizeof want) && !memcmp(&t[A], &was[A + 1], sizeof want)); for (int i = 0; i < MANY; i++) assert(i == A || i == A + 1 || !memcmp(&t[i], &was[i], sizeof want)); }
    else assert(!memcmp(t, was, sizeof was));
    return code_in == 1 && seen() == 1 + 2 * pure && price_of(0) == 5 && price_of(1) == (pure ? 5u : 0) && cost(PURE) == (pure ? 5 : 0) && cost(MOUNT) == (pure ? 0 : (int)W->cost[3][1]);
}
int main(void) {
    mem = aligned_alloc(0x4000, 1088 << 10);
    static const char OFF[] = "taken out again, 6 of 6";
    /* in, stays, out */
    fresh(1); sp_tick(); assert(all_in(1) && strstr(logged, "2 menu places and 3 shop lists; Vitality $5, Pure $5") && strstr(checked, "shops 1 sold at the counters") && strstr(checked, "6 places changed, Vitality $5, Pure $5") && !strstr(checked, "stays out") && code_writes == 1 && stops == 1);
    int n = writes; for (int i = 0; i < 5; i++) sp_tick(); assert(writes == n && all_in(1));                    /* nothing written while it stands */
    g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, OFF) && !seen() && code_in && strstr(checked, "shops 2 Uncensored is off")); n = writes; sp_tick(); assert(writes == n);
    g_cfg[1] = 1; sp_tick(); assert(all_in(1) && code_writes == 1);
    /* a Leonida after this one: keeps it and writes nothing, puts the game's back */
    again(); n = writes; sp_tick(); assert(writes == n && all_in(1)); wanted = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); for (int i = 0; i < 60; i++) { g_cfg[1] = !(i & 1); sp_tick(); assert(i & 1 ? sum(W) == pristine_sum : all_in(1)); }   /* on and off again and again: our block does not fill up */
    /* never on: not one byte */
    fresh(1); wanted = 0; n = writes; for (int i = 0; i < 3; i++) sp_tick(); assert(writes == n && sum(W) == pristine_sum);
    /* the two before Pure's place are not as we know them: Vitality alone, at the game's price, no byte of the prices changed; told once in the log and at each look in CHECK */
    fresh(0); sp_tick(); assert(all_in(0) && strstr(logged, "Pure stays out, the price it would take over is not") && strstr(logged, "Vitality $5, Pure not sold\n") && strstr(checked, "shops 1 sold") && strstr(checked, "Pure $0, it stays out: the price it would")); n = writes; sp_tick(); assert(writes == n && all_in(0)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    for (int k = 0; k < 14; k++) {
        fresh(1); struct price *p = &W->price[A]; const char *no = "beside its place"; static struct action more[2];
        switch (k) {
        case 0: p->item--; p->item2--; break;
        case 1: p[1].item++; p[1].item2++; break;
        case 2: p[-1].item = p[-1].item2 = MOUNT - 1; p[0] = p[-1]; p[0].item = p[0].item2 = MOUNT; p[0].actions = L(W->act, 1); no = "take over"; break;      /* $1 */
        case 3: p->actions.n = p->actions.room = 1; no = "take over"; break;                                                 /* no sale */
        case 4: more[0] = W->mount[1]; more[1] = W->mount[1]; p->actions = L(more, 2); no = "take over"; break;   /* two sales */
        case 5: p->actions.at = (uint8_t *)W->mount + 2; no = "take over"; break;
        case 8: p[0].a++; break;
        case 9: p[1].a++; break;
        case 10: p[1].pad = 1; break;
        case 11: p[0].pad2 = 1; break;
        case 12: p[1].actions.pad = 1; break;
        case 13: p[1].actions.room = 4; break;
        case 6: p[2].item = p[2].item2 = PURE - 1; break;                                                  /* one more between Flatdeck and Pure's place */
        default: p[2].item = p[2].item2 = PURE; p[2].actions = L(W->two, 2); no = "has a price already"; break;
        }
        pristine_sum = sum(W); memcpy(was, W->price, sizeof was); odd = 1; sp_tick(); sp_tick();
        assert(seen() == 1 && price_of(0) == 5 && prices->all.at == W->price && !memcmp(W->price, was, sizeof was) && strstr(logged, no) && strstr(checked, no) && !g_sp.tries && sold(VIT, 0x848E393D) && !sold(PURE, 0x848E393D)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    }
    /* its place in memory: not there, not to be written, or of another kind than the list's head, in the first entry or only in the end of the second, or the head's own: Vitality alone, no write */
    for (int k = 0; k < 3; k++) for (int m = 0; m < 9; m++) {
        static const struct { int level; uint64_t flip; } M[9] = { { 12, 1 }, { 12, 2 }, { 21, 2 }, { 30, 1 }, { 39, 2 }, { 12, 1ull << 63 }, { 12, 1ull << 58 }, { 12, 0x10 }, { 12, 4 } };
        fresh(1); static int first = 1; int far = ((uint64_t)&W->price[A] ^ (uint64_t)&prices->all) >> 12 != 0, two = ((uint64_t)&W->price[A] ^ ((uint64_t)&W->price[A + 2] - 1)) >> 12 != 0; assert(far); assert(two || first); first = 0; if (!two) continue;
        page_at = k == 2 ? (uint64_t)&prices->all : k ? (uint64_t)&W->price[A + 2] - 1 : (uint64_t)&W->price[A]; page_level = M[m].level; page_xor = M[m].flip; sp_tick(); assert(all_in(0) && !stops_since() && strstr(checked, "stays out: its place is not in memory as we know it"));
        page_at = 0; g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum); g_cfg[1] = 1; sp_tick(); assert(all_in(1));
        page_at = (uint64_t)&W->price[A]; g_cfg[1] = 0; int st = stops; sp_tick(); if (M[m].level == 12) assert(cost(PURE) == 5 && !seen() && stops == st); page_at = 0; sp_tick(); assert(sum(W) == pristine_sum);     /* changed since: no write, until it is right again */
    }
    for (int off = 0; off < 2; off++) {                       /* it changes in the moment the game is stopped: not written either */
        fresh(1); if (off) { sp_tick(); assert(all_in(1)); g_cfg[1] = 0; } page_at = (uint64_t)&W->price[A]; page_level = 21; page_xor = 0; ro_at_stop = 1; logged[0] = 0; sp_tick(); assert(!ro_at_stop && cost(PURE) == (off ? 5 : 0) && !seen() && strstr(logged, "the memory of Pure's price is not as we know it")); page_at = 0;
        sp_tick(); if (!off) { assert(all_in(1)); g_cfg[1] = 0; sp_tick(); } assert(sum(W) == pristine_sum);
    }
    uint64_t small = sp_page((uint64_t)&W->price[A]); page_big = 1; assert(small && small == sp_page((uint64_t)&W->price[A]));   /* the size of the page does not count */
    fresh(1); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum); page_big = 0;
    /* another price for Vitality: Pure has the same */
    fresh(1); W->cost[1][1] = 7; pristine_sum = sum(W); odd = 1; sp_tick(); assert(price_of(0) == 7 && price_of(1) == 7 && cost(PURE) == 7); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    /* a game that still has the price list of 3.0.0 to 3.1.0: it stays, both are sold; off undoes it, on again goes the new way; the memory is never written or given back */
    fresh(1); old_build(); uint64_t copy = 0; for (int i = 0; i < (1088 << 10) / 8 - 0x2000; i++) copy = copy * 31 + ((uint64_t *)mem)[i];
    n = writes; for (int i = 0; i < 3; i++) sp_tick(); assert(writes == n && seen() == 3 && cost(PURE) == 5 && cost(MOUNT) == 25 && prices->all.at == mem); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, OFF)); g_cfg[1] = 1; sp_tick(); assert(all_in(1));
    uint64_t copy2 = 0; for (int i = 0; i < (1088 << 10) / 8 - 0x2000; i++) copy2 = copy2 * 31 + ((uint64_t *)mem)[i]; assert(copy == copy2); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); old_build(); W->node[1].items.n = 3; logged[0] = 0; sp_tick(); assert(all_in(1));              /* one of its places changed: everything out, and in the new way */
    /* Leonida is ended at any write, before or after it, going in and going out: the next one ends with all in, or with everything as it was */
    for (int how = 1; how < 3; how++) for (int out = 0; out < 2; out++) for (int off = 0; off < 2; off++) for (volatile int k = 1; k < 60; k++) {
        fresh(1); if (out) { sp_tick(); g_cfg[1] = 0; }
        ends = k; ends_how = how; int hit = setjmp(ended); if (!hit) sp_tick();
        ends = ends_how = 0; again(); g_cfg[1] = 1; if (off) wanted = 0;
        for (int i = 0; i < 3; i++) sp_tick();
        if (off) { assert(sum(W) == pristine_sum && !seen()); wanted = 1; } else { assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum); }
        if (!hit) break;
        assert(k < 59);
    }
    /* whatever stands in the two places when it goes off or when a new Leonida looks: ours goes back, anybody else's stays to the byte */
    for (int k = 0; k < 9; k++) for (int look = 0; look < 2; look++) {
        fresh(1); sp_tick(); struct price a[3] = { was[A], was[A + 1], was[A] }, b[3] = { was[A + 1], W->price[A + 1], was[A + 1] }, *p = &W->price[A]; a[2].a ^= 1; b[2].actions.n = 1;
        p[0] = a[k % 3]; p[1] = b[k / 3]; struct price now[2] = { p[0], p[1] }; int ours = k == 1 || k == 4, game = k == 0, theirs = !ours && !game; odd = theirs || !ours; logged[0] = 0;
        if (look) again(); else g_cfg[1] = 0;
        sp_tick();
        if (!look) { assert(theirs ? !memcmp(p, now, sizeof now) : !memcmp(p, &was[A], sizeof now)); assert(!strstr(logged, "something else stands") == !theirs && !((struct sp_state *)own)->pair.at && !seen()); }
        else if (!theirs) assert(all_in(1));
        else assert(!memcmp(p, now, sizeof now) && strstr(logged, "something else stands") && (k == 7 ? !seen() && strstr(checked, "not in the order") : seen() == 1 && strstr(logged, "Pure stays out")));   /* 7: Flatdeck twice */
    }
    /* the game does not stop: nothing is written; at the last look it goes on without Pure */
    fresh(1); no_stop = 1; for (int i = 0; i < 4; i++) { sp_tick(); assert(sum(W) == pristine_sum && !seen()); } sp_tick(); assert(all_in(0) && strstr(checked, "stays out: the game could not be stopped for Pure's price")); no_stop = 0; g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); sp_tick(); no_stop = 1; g_cfg[1] = 0; sp_tick(); assert(cost(PURE) == 5 && !seen()); no_stop = 0; sp_tick(); assert(sum(W) == pristine_sum);
    /* the game drops its prices between our look and the stop, and the old bytes are still there: not one is written, in and out; at the next looks as after any load */
    for (int k = 0; k < 2; k++) for (int off = 0; off < 2; off++) {
        static struct prices q; static struct price fresh_one[MANY]; fresh(1); memcpy(fresh_one, was, sizeof was); q = (struct prices){ .all = L(fresh_one, MANY) };
        if (off) { sp_tick(); assert(all_in(1)); g_cfg[1] = 0; }
        struct price now[2] = { W->price[A], W->price[A + 1] }; int st = stops; drops = k ? &prices_file : (uint64_t *)&prices; drop_to = k ? 0 : (uint64_t)&q; logged[0] = 0; sp_tick();
        assert(!drops && stops == st + 1 && !stopped && !memcmp(&W->price[A], now, sizeof now) && !seen() && strstr(logged, "not where they were a moment ago"));
        if (k) prices_file = 0x77;
        for (int i = 0; i < 4; i++) sp_tick();
        assert(!strstr(logged, "something else stands"));
        if (off) assert(!memcmp(k ? W->price : fresh_one, was, sizeof was)); else assert(all_in(1));
        if (!k) { assert(!memcmp(&W->price[A], now, sizeof now)); prices = &W->p; }
    }
    /* it does not come out: one line for each reason, CHECK at each look, no stick; the way back once it is right again, and the sticks with it */
    for (int on = 0; on < 2; on++) {
        fresh(1); sp_tick(); page_at = (uint64_t)&W->price[A]; page_level = 12; page_xor = 1ull << 58; if (on) W->node[1].items.n = 3; else g_cfg[1] = 0; logged[0] = 0;
        for (int i = 0; i < 5; i++) { checked[0] = 0; sp_tick(); assert(!seen() && strstr(checked, "shops 2 Pure's price is still in, the memory of Pure's price is not as we know it")); }
        char *one = strstr(logged, "still in, the memory"); assert(one && !strstr(one + 1, "still in") && !g_sp.tries); page_at = 0; no_stop = 1; sp_tick(); sp_tick(); one = strstr(logged, "still in, the game could not be stopped"); assert(one && !strstr(one + 1, "still in")); no_stop = 0;
        sp_tick(); if (on) assert(all_in(1)); else assert(sum(W) == pristine_sum && strstr(checked, "Uncensored is off"));
    }
    /* the same reason a second time, after it had come out: said again */
    fresh(1); for (int i = 0; i < 2; i++) { sp_tick(); assert(all_in(1)); logged[0] = 0; no_stop = 1; g_cfg[1] = 0; sp_tick(); assert(strstr(logged, "still in, the game could not be stopped")); no_stop = 0; sp_tick(); assert(sum(W) == pristine_sum); g_cfg[1] = 1; }
    /* its place is not read; a list does not go back: Pure's price was not even tried, nothing is said of it */
    fresh(1); sp_tick(); no_read = 1; zero_at = (uint64_t)&W->price[A]; right = 0; zeros = 1; g_cfg[1] = 0; logged[0] = 0; sp_tick(); assert(!zeros && strstr(logged, "still in, the game's data could not be read or written")); no_read = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); sp_tick(); fails = 2; g_cfg[1] = 0; logged[0] = 0; sp_tick(); assert(!fails && ((struct sp_state *)own)->n && !strstr(logged, "still in")); sp_tick(); assert(sum(W) == pristine_sum);
    /* another mod changes the place in the moment of the stop: not one byte written over it, and the reason */
    fresh(1); drops = &W->price[A].a; drop_to = 1; logged[0] = 0; sp_tick(); assert(!drops && W->price[A].a == 1 && W->price[A].item == MOUNT && !cost(PURE) && !seen() && strstr(logged, "something changed where Pure's price goes"));
    /* the shops are loaded again while it does not come out: said once, not every second */
    fresh(1); sp_tick(); { page_at = (uint64_t)&W->price[A]; page_level = 12; page_xor = 1ull << 58; static struct shops s2; s2 = W->s; shops = &s2; W->node[1].items = L(W->in[0], 3); W->node[5].items = L(W->in[2], 3); static const int S[3] = { 3, 200, 399 }; for (int i = 0; i < 3; i++) W->stock[S[i]].items = L(W->pair[i], i == 1 ? 3 : 1);
        logged[0] = 0; for (int i = 0; i < 6; i++) sp_tick(); char *one = strstr(logged, "loaded its shops again"); assert(one && !strstr(one + 1, "loaded its shops") && strstr(logged, "still in")); page_at = 0; sp_tick(); assert(all_in(1)); shops = &W->s; }
    /* the menu is not as we know it five times: that is the reason told, not Pure's price */
    fresh(1); odd = 1; W->kids[2][1] = NULL; pristine_sum = sum(W); for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !strstr(logged, "Pure stays out") && strstr(checked, "menu is not as"));
    /* one of the two arrives wrong, in or out, once: taken back at once, right at the next look; always: without Pure */
    for (int k = 0; k < 2; k++) {
        fresh(1); spoils = (uint64_t)&W->price[A + k]; sp_tick(); assert(!spoils && sum(W) == pristine_sum && !seen() && strstr(logged, "Pure's price could not be written")); sp_tick(); assert(all_in(1));
        spoils = (uint64_t)&W->price[A + k]; g_cfg[1] = 0; sp_tick(); assert(!spoils && cost(PURE) == 5 && !seen()); sp_tick(); assert(sum(W) == pristine_sum);
    }
    /* a place of a list changes and the way back of the two fails: nothing new on top of it, whole again at the next look */
    for (int k = 0; k < 2; k++) { fresh(1); sp_tick(); W->node[1].items.n = 3; spoils = (uint64_t)&W->price[A + k]; sp_tick(); assert(!spoils && !seen() && ((struct sp_state *)own)->pair.at); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum); }
    /* the same head, but its list is somewhere else, and the old place still holds ours: it is not touched */
    static struct price moved[MANY]; fresh(1); sp_tick(); memcpy(moved, was, sizeof was); prices->all.at = moved; for (int i = 0; i < 2; i++) sp_tick(); assert(all_in(1) && W->price[A + 1].item == PURE && moved[A + 1].item == PURE); g_cfg[1] = 0; sp_tick(); assert(!memcmp(moved, was, sizeof was) && W->price[A + 1].item == PURE && W->price[A].item == FLATDECK);
    /* Leonida is ended when only the two are in, and the game loads its prices anew before the next one looks: the old place is not touched */
    fresh(1); ends = 6; ends_how = 2; if (!setjmp(ended)) { sp_tick(); assert(!"not ended"); }
    { const struct sp_state *t = (const void *)own; assert(t->pair.at && !t->n && W->price[A + 1].item == PURE); static struct prices q; memcpy(moved, was, sizeof was); q = (struct prices){ .all = L(moved, MANY) }; again(); prices = &q; for (int i = 0; i < 4; i++) sp_tick(); assert(all_in(1) && moved[A + 1].item == PURE && W->price[A + 1].item == PURE && W->price[A].item == FLATDECK); }
    /* one wrong read of the two entries or of the list's head: the note stays, everything is right at the end */
    for (int k = 0; k < 2; k++) for (int off = 0; off < 2; off++) for (int m = 0; m < 16; m++) {
        fresh(1); sp_tick(); no_read = m >> 3; zero_at = k ? (uint64_t)&prices->all : (uint64_t)&W->price[A]; right = m & 3; zeros = no_read ? 1 + (m >> 2 & 1) * 2 : 1; if (off) g_cfg[1] = 0;
        for (int i = 0; i < 4; i++) sp_tick();
        zeros = right = no_read = 0; if (!off) { sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); } assert(sum(W) == pristine_sum);
    }
    /* the data did not come from a file, or is not there yet */
    fresh(1); shops_file = 0; n = writes; sp_tick(); assert(sum(W) == pristine_sum && strstr(checked, "2 the game's shops are not loaded")); shops_file = 1; prices_file = 0; sp_tick(); assert(sum(W) == pristine_sum); prices_file = 1; shops = NULL; sp_tick(); assert(strstr(checked, "are not loaded")); shops = &W->s; prices = NULL; sp_tick(); assert(strstr(checked, "are not loaded"));
    prices = &W->p; assert(writes == n + 1);   /* our state */ sp_tick(); assert(all_in(1));
    /* the game loads one or both of them again: the old place is not touched, the one that stayed is made whole first */
    for (int k = 1; k < 4; k++) {
        fresh(1); sp_tick(); assert(all_in(1)); w2 = W; W = make(); uint64_t s2 = pristine_sum, before = sum(w2); (void)s2;
        if (k & 1) shops = &W->s; else { drop(W); W = w2; w2 = NULL; }
        if (k == 2) { static struct prices p; struct prices *q = &p; static struct price anew[MANY]; memcpy(anew, was, sizeof was); *q = (struct prices){ .all = L(anew, MANY) }; prices = q; }
        else if (k == 3) { prices = &W->p; memcpy(was, W->price, sizeof was); }
        logged[0] = 0; n = writes; sp_tick(); assert(writes == n && !strstr(logged, "loaded its shops"));         /* said once: not believed yet */
        if (k == 1) { sp_tick(); assert(prices->all.at == w2->price && prices->all.n == MANY && !memcmp(w2->price, was, sizeof was)); }              /* prices stayed: back */
        else { sp_tick(); if (k == 3) assert(sum(w2) == before); else for (int i = 0; i < 4; i++) assert(W->node[2 * i + 1].items.at == W->in[i]); }
        assert(strstr(logged, "loaded its shops again")); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick();
        for (int i = 0; i < 4; i++) assert(W->node[2 * i + 1].items.at == W->in[i]);
        assert(prices->all.n == MANY && !memcmp(prices->all.at, was, sizeof was));
        if (k == 2) assert(!memcmp(&W->price[A], &was[A + 1], 40) && W->price[A + 1].item == PURE);                 /* the old one is not touched any more */
        if (k == 1) { drop(W); W = w2; w2 = NULL; }
        if (k == 2) prices = &W->p;
    }
    /* one wrong read of our own state or of a pointer: nothing is written, nothing forgotten; the same for a Leonida after this one, which knows nothing yet */
    for (int k = 0; k < 8; k++) {
        const uint64_t A[4] = { g_base + SP_S, g_base + SP_SHOPS, g_base + SP_PRICES, g_base + SP_SHOPS - 8 };
        fresh(1); sp_tick(); assert(all_in(1)); if (k > 3) memset(&g_sp, 0, sizeof g_sp);
        n = writes; zero_at = A[k & 3]; zeros = 1; sp_tick(); assert(!zeros && writes == n && all_in(1)); sp_tick(); assert(writes == n && all_in(1) && !g_sp.tries);
        zeros = 1; sp_tick(); sp_tick(); zeros = 1; sp_tick(); assert(writes == n && all_in(1)); sp_tick(); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    }
    fresh(1); sp_tick(); zero_at = g_base + SP_S; zeros = 9; n = writes; for (int i = 0; i < 9; i++) sp_tick(); assert(!zeros && writes == n && all_in(1));   /* our state was there: however long it is not to be read */
    /* the game closes at any write: nothing after it (phys_rw asserts), going in and going out */
    for (int k = 1; k < 60; k++) { fresh(1); closes = k; checked[0] = 0; sp_tick(); if (gone) assert(!checked[0]); if (!gone) { closes = 0; break; } assert(k < 59); }
    for (int k = 1; k < 60; k++) { fresh(1); sp_tick(); g_cfg[1] = 0; closes = k; checked[0] = 0; sp_tick(); if (gone) assert(!checked[0]); if (!gone) { closes = 0; break; } assert(k < 59); }
    /* at any read: soon noticed (phys_rw counts the reads after it) */
    for (int k = 1; k < 200; k++) { fresh(1); for (int i = 20; i < 60; i++) W->stock[i].type = 0x154B9850; read_closes = k; sp_tick(); if (!gone) { read_closes = 0; break; } assert(k < 199); }
    /* the way back fails half way: nothing new is put in on top of it, the next look goes on */
    fresh(1); sp_tick(); W->node[1].items.n = 3; fails = 2; logged[0] = 0; sp_tick(); assert(!fails && !seen() && !g_sp.tries && !strstr(logged, "in, ")); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    /* any one write fails: at the next looks it is in, and out again without a trace */
    for (int k = 1; k < 60; k++) { fresh(1); fails = k; sp_tick(); int end = fails > 0; fails = 0; sp_tick(); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; fails = k; sp_tick(); fails = 0; sp_tick(); assert(sum(W) == pristine_sum); if (end) break; assert(k < 59); }
    /* somebody else changes a place: his stays */
    fresh(1); sp_tick(); static struct item his[2] = { { WATER, { 0 } }, { VAPE, { 0 } } }; W->node[1].items = L(his, 2); g_cfg[1] = 0; sp_tick(); assert(W->node[1].items.at == his && strstr(logged, "5 of 6 places"));
    /* a shop that has a stick already gets the other one only */
    fresh(1); W->pair[2][1][0] = VIT; W->stock[399].items.n = 2; sp_tick(); assert(W->stock[399].items.n == 3 && all_in(1));
    fresh(1); W->pair[2][1][0] = PURE; W->pair[2][2][0] = VIT; W->stock[399].items.n = 3; sp_tick(); assert(W->stock[399].items.at == W->pair[2]);
    /* somebody else's list with our count, or our list with his: put in again whole */
    fresh(1); sp_tick(); W->node[1].items.n = 3; sp_tick(); assert(all_in(1)); W->node[1].items = L(his, 2); W->node[1].items.n = 5; W->in[0][0].w[0]++; W->node[1].items.at = W->in[0]; W->node[1].items.n = 3; sp_tick(); W->in[0][0].w[0]--; assert(W->node[1].items.n == 5);
    /* the game changes a list while we look at it: left alone; more places than we can note: nothing stays half done */
    fresh(1); swaps = &W->stock[200].items; sp_tick(); assert(!swaps && sum(W) == pristine_sum); sp_tick(); assert(all_in(1) && sold(VIT, 0x848E393D)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); for (int i = 20; i < 40; i++) { W->stock[i].type = 0x154B9850; W->stock[i].items = L(W->pair[0], 1); } pristine_sum = sum(W); for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, "could not be made longer") && g_sp.tries == 5);
    /* what we wrote reads back wrong: out again, and in at the next look */
    fresh(1); spoils = g_base + 0xE82C400; sp_tick(); assert(!spoils && sum(W) == pristine_sum && !seen() && strstr(logged, "menu is not as")); sp_tick(); assert(all_in(1));
    /* more than the block has room for: nothing past its end (phys_rw asserts), nothing stays half done */
    fresh(1); for (int i = 0; i < 4; i += 2) { for (int k = 3; k < 64; k++) W->in[i][k] = (struct item){ WATER, { 0 } }; W->node[2 * i + 1].items = L(W->in[i], 64); }
    W->pair[3][0][0] = VAPE; for (int i = 20; i < 26; i++) { W->stock[i].type = 0x154B9850; W->stock[i].items = L(W->pair[3], 64); } pristine_sum = sum(W); sp_tick(); assert(seen() == 3); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    g_cfg[1] = 1; for (int i = 0; i < 3; i++) W->stock[i < 2 ? 3 + 197 * i : 399].items = L(W->pair[3], 64); pristine_sum = sum(W); odd = 1; for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !seen() && strstr(logged, "could not be made longer"));
    /* the code: another build's is left alone, and one that cannot be written ends it after five looks; nothing of the lists is touched, no stick is seen */
    fresh(1); code_in = -1; code_writes = 0; for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !seen() && !code_writes && g_sp.tries == 5 && strstr(logged, "another mod's"));
    fresh(1); code_fails = 1; code_writes = 0; for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !seen() && code_writes == 5 && strstr(logged, "could not be written"));
    /* nothing of it is as we know it: no write into the game, told once, given up after five looks */
    for (int k = 0; k < 15; k++) {
        fresh(1); odd = 1; const char *why;
        switch (k) {
        case 0: W->price[500].item = W->price[499].item; why = "not in the order"; break;
        case 1: for (int i = 0; i < MANY; i++) if (W->price[i].item == VIT) W->price[i].item--, W->price[i].item2--; why = "no price in this copy"; break;
        case 12: W->price[500].item2++; why = "not in the order"; break;
        case 13: W->cost[1][1] = 0; why = "no price in this copy"; break;
        case 14: W->two[0] = W->two[1]; why = "no price in this copy"; break;                                  /* sold twice */
        case 2: W->cost[1][0] = 5; why = "no price in this copy"; break;
        case 3: W->p.all.n = 10; why = "prices are not as"; break;
        case 4: W->s.types.n = 0; why = "shops are not as"; break;
        case 5: W->s.stock.n = 4000; why = "shops are not as"; break;
        case 6: W->kids[2][1] = NULL; why = "menu is not as"; break;
        case 7: W->kids[0][1] = &W->node[0]; why = "menu is not as"; break;                                     /* a ring */
        case 11: W->two[1].costs.n = 2; why = "no price in this copy"; break;
        case 10: W->node[1].items.at = (uint8_t *)W->in[0] + 2; why = "menu is not as"; break;
        case 8: for (int i = 0; i < 4; i++) W->in[i][1].item = WATER; why = "no menu has"; break;
        default: W->pair[0][0][0] = W->pair[1][2][0] = W->pair[2][0][0] = WATER; why = "no shop has"; break;
        }
        uint64_t s = sum(W); for (int i = 0; i < 9; i++) sp_tick();
        assert(sum(W) == s && !seen() && strstr(logged, why) && strstr(checked, "shops 0") && g_sp.tries == 5); n = writes; sp_tick(); assert(writes == n);
    }
    /* the next game is looked at anew; a block with something else in it is not believed */
    g_pid = 2; w2 = W; W = make(); memcpy(was, W->price, sizeof was); shops = &W->s; prices = &W->p; odd = 0; sp_tick(); sp_tick(); assert(all_in(1)); g_pid = 1;
    fresh(0); memset(own, 0x55, 0x300); sp_tick(); sp_tick(); assert(all_in(0));
    puts("in and out, a second Leonida, loads, a closed game, failed writes, other data: ok");
    return 0;
}
