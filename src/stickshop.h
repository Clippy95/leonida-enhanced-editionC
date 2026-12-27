/* Uncensored, the two Manifesticks in the game's shops. No shop has them; the shops that sell the Driip Vape over a counter sell them too while
   the option is on. A list gets a longer copy in memory of ours, and the list's {pointer, how many} is pointed there. Off: the game's own pointer is put back.
     menu places   the shop types' menus: a node's items, 0x18 each. The new entries are the vape's with another item number
     shops' lists  what one shop has: {item, menu place}, 8 each
     prices        every price of the game, one list sorted by item, 0x28 each. Vitality is in it ($5), Pure is not
   The game reads these tables again at each question, mostly the pointer first. The order here is right for all: ours has the game's own entries first, the pointer goes in
   before the longer count, and out after it.
   The prices have no room for one more, so Pure takes over the entry of a thing no shop is known to sell: SP_MOUNT, an aerial mount for a van. Between it and Pure's place
   stands one entry, SP_FLATDECK, which moves by one. In: Flatdeck over the mount, then Pure over Flatdeck's old place. Out: the other way round. So the list is in order after
   each write, and every other item is found with its own price. Pure is sold for what Vitality costs, by Vitality's own actions. If anything there is not as we know it,
   nothing is written: Vitality is sold and Pure is not.
   That a stick may be shown and bought at all is said by asm/stick_ask.asm, as long as its price in sp_state is not 0. It is written last and
   taken out first, so whatever fails before that is not seen by anybody. The game's own flags of the sticks stay 0: they go into the save.
   Included by vipatch.c after uncensored.h, which calls sp_tick once a second. */
#ifndef LEONIDA_STICKSHOP_H
#define LEONIDA_STICKSHOP_H
#include "data_shops.h"

#define SP_S      0xE82C000u                       /* struct sp_state */
#define SP_PRICE  0xE82C020u                       /* sp_state.price, read by asm/stick_ask.asm */
#define SP_LISTS  0xE82C400u                       /* our longer lists */
#define SP_END    0xE82E000u                       /* caves:ignore: exclusive upper bound */
#define SP_MAGIC  0x504f48534b495453ull            /* "STIKSHOP" */
#define SP_PRICE_LIST 0x30                         /* in the price data */
#define SP_VAPE   0xDBECA8C0u
#define SP_VIT    0x06210773u
#define SP_PURE   0x38586BE1u
#define SP_MOUNT    0x38509505u                    /* vehiclemod_shifter_aerial_lr_mnt_02, $25 as all parts nobody gave a price */
#define SP_FLATDECK 0x38535C4Cu
#define SP_MOUNT_COSTS 25
#define SP_CASH   0x7C407083u
#define SP_BUY    0xC96FEC6Bu                      /* cost_shop_default */
#define SP_ACTIONS 8
#define SP_SLOTS  12
#define SP_MOST   64                               /* a longer list is not one we know */
#define SP_TRIES  5
#define SP_SETTLE 20000                            /* us between pointer and count: whoever read the one has read the other by then */
struct sp_list { uint64_t at; uint16_t n, room; uint32_t pad; };   /* the game's {pointer, how many, room} */
struct sp_slot { uint64_t at; struct sp_list game, ours; };        /* where it stands, what stood there, what we put */
struct sp_price { uint32_t item, pad; uint64_t a; uint32_t item2, pad2; struct sp_list actions; };
struct sp_pair { uint64_t at; struct sp_price game[2], pure; };    /* where the mount's price stands (Flatdeck's is the next), what stood there, what Pure gets. at 0 = as the game has it */
struct sp_state { uint64_t magic, old, shops, prices; uint32_t price[2], n, used; struct sp_slot slot[SP_SLOTS]; struct sp_pair pair; };   /* price: what Vitality and Pure are sold for now, 0 = not sold.
                                                      old: 3.0.0 to 3.1.0 note the memory of their own price list here; a slot of theirs may still point to it, so it stays until the game ends */
struct sp_node { uint32_t key, w[5]; struct sp_list kids, items; };
struct sp_item { uint32_t item, w[5]; };
struct sp_type { uint32_t type, pad; struct sp_list nodes, items; };
struct sp_shop { uint32_t list, type; struct sp_list items, never; };          /* besides what its type has, and what of that it does not have */
struct sp_action { uint32_t action, many; uint64_t a; struct sp_list costs; uint64_t b[2]; };
_Static_assert(offsetof(struct sp_state, pair) == 0x210 && sizeof(struct sp_state) <= 0x340 /* asm/stick_ask.asm */ && SP_S + offsetof(struct sp_state, price) == SP_PRICE && sizeof(struct sp_node) == 0x38 && sizeof(struct sp_item) == 0x18 && sizeof(struct sp_type) == 0x28 &&
               sizeof(struct sp_shop) == 0x28 && sizeof(struct sp_price) == 0x28 && sizeof(struct sp_action) == 0x30, "the game's shop data");
static struct { pid_t pid; const char *said, *no, *turn, *failed, *stuck; int tries, had, none; uint64_t shops, prices; } g_sp;   /* no: why Pure stays out; turn: why its price was not turned just now; failed: the same, the last time it should go in; stuck: said while it does not come out; tries: that failed in this game; had: our state was there; none: looks without it; shops, prices: at the last look */
static struct sp_state g_sps;

static int sp_rd(uint64_t a, void *v, size_t n) { static unsigned k; return (!(++k & 15) && own_gone(g_pid)) || phys_rw(a, v, n, 0); }   /* a closed game is seen soon, and before every write */
static int sp_wr(uint64_t a, const void *v, size_t n) { return own_gone(g_pid) || phys_rw(a, (void *)(uintptr_t)v, n, 1); }
static int sp_keep(void) { return sp_wr(g_base + SP_S, &g_sps, sizeof g_sps); }
/* a list as the game's own reader takes it, all of it */
static int sp_all(const struct sp_list *l, void *v, size_t size, int most) {
    return l->n && (!l->at || l->at & 3 || l->n > most || sp_rd(l->at, v, l->n * size)) ? -1 : l->n;
}
static void sp_say(const char *why) {
    if (g_sp.said != why) lg("Manifesticks in the shops: %s", why);
    g_sp.said = why;
}
/* our list over the game's, or the game's back: never a count that is longer than what the pointer beside it has */
static int sp_swap(uint64_t at, const struct sp_list *l, int longer) {
    if (longer) return sp_wr(at, &l->at, 8) || (usleep(SP_SETTLE), sp_wr(at + 8, &l->n, 4)) ? -1 : 0;
    return sp_wr(at + 8, &l->n, 4) || (usleep(SP_SETTLE), sp_wr(at, &l->at, 8)) ? -1 : 0;
}
static int sp_stands(const struct sp_slot *t, const struct sp_list *l) { struct sp_list now; return !sp_rd(t->at, &now, 12) && now.at == l->at && now.n == l->n; }
/* data = ours, already written at to and read back; the note first, so that a Leonida after this one can put the game's back */
static int sp_put(uint64_t at, const struct sp_list *game, uint64_t to, int n) {
    if (g_sps.n >= SP_SLOTS) return -1;
    struct sp_slot *t = &g_sps.slot[g_sps.n];
    t->at = at; t->game = *game; t->ours = (struct sp_list){ to, (uint16_t)n, (uint16_t)n, 0 };
    if (!sp_stands(t, game)) return -1;
    g_sps.n++;
    return sp_keep() || sp_swap(at, &t->ours, 1) ? -1 : 0;
}
/* a longer copy of a short list: the game's entries, then the vape's again for each stick that is not in it. 1 = put, 0 = not wanted, -1 = failed */
static int sp_longer(uint64_t at, const struct sp_list *l, size_t size, int pure) {
    static uint8_t v[(SP_MOST + 2) * sizeof(struct sp_item)], back[sizeof v];
    int n = sp_all(l, v, size, SP_MOST), vape = -1, vit = 0, own_pure = 0;
    if (n < 0) return -1;
    for (int i = 0; i < n; i++) {
        uint32_t item; memcpy(&item, v + i * size, 4);
        if (item == SP_VAPE) vape = i;
        vit |= item == SP_VIT; own_pure |= item == SP_PURE;
    }
    if (vape < 0) return 0;
    for (int k = 0; k < 2; k++) {
        const uint32_t item = k ? SP_PURE : SP_VIT;
        if (k ? own_pure || !pure : vit) continue;
        memcpy(v + n * size, v + vape * size, size); memcpy(v + n * size, &item, 4); n++;
    }
    if (n == l->n) return 0;
    uint64_t to = g_base + SP_LISTS + g_sps.used;
    if (to + n * size > g_base + SP_END || sp_wr(to, v, n * size) || sp_rd(to, back, n * size) || memcmp(v, back, n * size)) return -1;
    g_sps.used += (uint32_t)(n * size + 15) & ~15u;
    return sp_put(at, l, to, n) ? -1 : 1;
}
/* the menu places with the vape under a node; places < 0 = something in it is not as we know it */
static void sp_walk(uint64_t node, int depth, int pure, int *seen, int *places) {
    struct sp_node d; uint64_t kids[SP_MOST];
    if (*places < 0 || !node || node & 7 || depth > 8 || ++*seen > 2000 || sp_rd(node, &d, sizeof d)) { *places = -1; return; }
    if (d.items.n && d.items.n <= SP_MOST) {
        int r = sp_longer(node + offsetof(struct sp_node, items), &d.items, sizeof(struct sp_item), pure);
        if (r < 0) { *places = -1; return; }
        *places += r;
    }
    int n = sp_all(&d.kids, kids, 8, SP_MOST);
    if (n < 0) *places = -1;
    for (int i = 0; i < n && *places >= 0; i++) sp_walk(kids[i], depth + 1, pure, seen, places);
}
/* what an item is sold for: how many of its actions sell it for cash (1 is what we know), the price in *cost */
static int sp_sales(const struct sp_price *p, uint32_t *cost) {
    struct sp_action a[SP_ACTIONS]; uint32_t c[2]; int n = sp_all(&p->actions, a, sizeof *a, SP_ACTIONS), sales = 0;
    for (int i = 0; i < n; i++)
        if (a[i].action == SP_BUY && a[i].costs.n == 1 && !sp_rd(a[i].costs.at, c, 8) && c[0] == SP_CASH) { sales++; *cost = c[1]; }
    return sales;
}
/* the rest of an entry is as in all of the game's */
static int sp_plain(const struct sp_price *p, uint64_t a) { return p->a == a && !p->pad && !p->pad2 && !p->actions.pad && p->actions.n == p->actions.room; }
/* whose the two entries are now, every byte of them compared */
enum { SP_UNREAD = -2, SP_OTHERS, SP_GAMES, SP_HALF, SP_OURS };
static int sp_whose(void) {
    const struct sp_pair *t = &g_sps.pair; struct sp_list l; struct sp_price now[2];
    if (sp_rd(g_sps.prices + SP_PRICE_LIST, &l, sizeof l) || sp_rd(t->at, now, sizeof now)) return SP_UNREAD;
    if (t->at < l.at || t->at + sizeof now > l.at + l.n * sizeof *now) return SP_OTHERS;     /* the game's list is somewhere else by now */
    if (!memcmp(now, t->game, sizeof now)) return SP_GAMES;
    if (memcmp(&now[0], &t->game[1], sizeof *now)) return SP_OTHERS;
    return !memcmp(&now[1], &t->game[1], sizeof *now) ? SP_HALF : !memcmp(&now[1], &t->pure, sizeof *now) ? SP_OURS : SP_OTHERS;
}
/* What the page tables say of a place: may it be read, written and run and how is it cached (but for bit 7, the size in a large entry), 0 = it is not there or may not be written. phys_rw goes past all of this. */
static uint64_t sp_page(uint64_t va) {
    uint64_t t = g_cr3;
    for (int sh = 39; sh >= 12; sh -= 9) {
        uint64_t e = (uint64_t)kernel_getlong((intptr_t)(g_dmap + (t & 0x000ffffffffff000ull) + ((va >> sh) & 0x1ff) * 8));
        if ((e & 3) != 3) return 0;
        if ((e & 0x80) || sh == 12) return e & 0xfff000000000011full;       /* not its address, its size, and what the processor and the kernel note there */
        t = e;
    }
    return 0;
}
/* The two entries lie in memory like that of the list's head, which has been written since 3.0.0 */
static int sp_like(uint64_t at) {
    uint64_t head = sp_page(g_sps.prices + SP_PRICE_LIST);
    return head && sp_page(at) == head && sp_page(at + 2 * sizeof(struct sp_price) - 1) == head;
}
/* Pure's price in or out, noted before, with the game stopped. Each write is read back; one that fails is taken back at once. 0 = done, else g_sp.turn says why not */
static int sp_turn(int in) {
    static const char page[] = "the memory of Pure's price is not as we know it";
    const struct sp_pair *t = &g_sps.pair; struct sp_price was[2], now; uint64_t file = 0, prices = 0; int r = -1, whose;
    g_sp.turn = page;
    if (!sp_like(t->at)) return -1;
    g_sp.turn = "the game could not be stopped for Pure's price";
    if (game_stop()) return -1;
    /* once more: since the last look the game may have dropped its prices, and the old place may still look right */
    if (sp_rd(g_base + SP_PRICES - 8, &file, 8) || !file || sp_rd(g_base + SP_PRICES, &prices, 8) || prices != g_sps.prices) g_sp.turn = "the game's prices are not where they were a moment ago";
    else if (!sp_like(t->at)) g_sp.turn = page;
    else if (whose = sp_whose(), !(in ? whose == SP_GAMES : whose == SP_HALF || whose == SP_OURS) || sp_rd(t->at, was, sizeof was)) g_sp.turn = "something changed where Pure's price goes";
    else {
        g_sp.turn = "Pure's price could not be written";
        r = 0;
        for (int i = 0; i < 2 && !r; i++) {
            int k = in ? i : 1 - i;
            uint64_t at = t->at + k * sizeof now;
            const struct sp_price *to = !in ? &t->game[k] : k ? &t->pure : &t->game[1];
            if (!sp_wr(at, to, sizeof now) && !sp_rd(at, &now, sizeof now) && !memcmp(&now, to, sizeof now)) continue;
            r = -1;
            sp_wr(at, &was[k], sizeof now);
            if (i) sp_wr(t->at + (1 - k) * sizeof now, &was[1 - k], sizeof now);
        }
    }
    game_cont();
    return r;
}
/* the prices: what Vitality costs, and Pure with the same. price = what they will cost, 0 = not sold. NULL = ok */
static const char *sp_prices(uint64_t db, uint32_t price[2]) {
    struct sp_list l; struct sp_price *p; const char *why = NULL; int vit = -1, at = 0, has = 0; uint32_t cost = 0;
    if (sp_rd(db + SP_PRICE_LIST, &l, sizeof l) || !l.at || l.at & 7 || l.n < 1000) return "the game's prices are not as we know them";
    if (!(p = malloc(l.n * sizeof *p))) return "no memory for the prices";
    if (sp_rd(l.at, p, l.n * sizeof *p)) why = "the game's prices could not be read";
    for (int i = 0; i < l.n && !why; i++) {
        if ((i && p[i].item <= p[i - 1].item) || p[i].item2 != p[i].item) why = "the game's prices are not in the order we know";
        if (p[i].item == SP_VIT) vit = i;
        if (p[i].item < SP_PURE) at = i + 1;
        has |= p[i].item == SP_PURE;
    }
    if (!why && (vit < 0 || sp_sales(&p[vit], &price[0]) != 1 || !price[0])) why = "the Vitality Manifestick has no price in this copy";
    if (!why) {
        g_sp.no = has ? "it has a price already" : at < 2 || p[at - 2].item != SP_MOUNT || p[at - 1].item != SP_FLATDECK || !sp_plain(&p[at - 2], p[vit].a) || !sp_plain(&p[at - 1], p[vit].a) || !sp_plain(&p[vit], p[vit].a) ?
                  "the prices beside its place are not the ones we know" : sp_sales(&p[at - 2], &cost) != 1 || cost != SP_MOUNT_COSTS ? "the price it would take over is not the one we know" :
                  !sp_like(l.at + (at - 2) * sizeof *p) ? "its place is not in memory as we know it" : g_sp.tries == SP_TRIES - 1 ? g_sp.failed : NULL;   /* the last look goes without it, if it was the reason before */
        if (g_sp.no) lg("Manifesticks in the shops: Pure stays out, %s", g_sp.no);
        else {
            g_sps.pair = (struct sp_pair){ l.at + (at - 2) * sizeof *p, { p[at - 2], p[at - 1] }, p[vit] };
            g_sps.pair.pure.item = g_sps.pair.pure.item2 = SP_PURE;
            lg("Manifesticks in the shops: Pure's price goes in at %llx, page %llx", (unsigned long long)g_sps.pair.at, (unsigned long long)sp_page(g_sps.pair.at));
            if (sp_keep()) why = "Pure's price could not be noted";
            else if (sp_turn(1)) why = g_sp.failed = g_sp.turn;
            else price[1] = price[0];
        }
    }
    free(p);
    return why;
}
/* everything back as the game had it; a place that holds something else by now is the game's */
static void sp_undo(void) {
    int back = 0, n = (int)g_sps.n + !!g_sps.pair.at;
    g_sp.turn = "the game's data could not be read or written";
    g_sps.price[0] = g_sps.price[1] = 0;           /* first of all nobody sees a stick any more */
    if (sp_keep()) return;
    while (g_sps.n && !own_gone(g_pid)) {
        const struct sp_slot *t = &g_sps.slot[g_sps.n - 1];
        struct sp_list now;
        if (!sp_rd(t->at, &now, 12) && now.at == t->ours.at) {
            if (sp_swap(t->at, &t->game, 0)) return;
            back++;
        }
        g_sps.n--;
    }
    if (g_sps.pair.at) {
        int whose = sp_whose();
        usleep(SP_SETTLE);                         /* one wrong read must not cost us this note */
        if (whose == SP_UNREAD || sp_whose() != whose || (whose > SP_GAMES && sp_turn(0))) return;     /* the next look goes on; sp_stuck says so */
        if (whose == SP_OTHERS) lg("Manifesticks in the shops: something else stands where Pure's price was: left as it is");
        back += whose > SP_GAMES;
        g_sps.pair.at = 0;
    }
    if (own_gone(g_pid)) return;
    if (n) usleep(SP_SETTLE);                      /* our lists are written anew next time */
    g_sps.used = 0; sp_keep();
    if (n) lg("Manifesticks in the shops: taken out again, %d of %d places", back, n);
}
/* Pure's price did not come out: said once for each reason, and in CHECK. No stick is sold meanwhile */
static int sp_stuck(void) {
    if (!g_sps.pair.at || own_gone(g_pid)) return g_sp.stuck = NULL, 0;
    if (g_sp.stuck != g_sp.turn) lg("Manifesticks in the shops: Pure's price is still in, %s; no stick is sold, tried again every second", g_sp.turn);
    g_sp.stuck = g_sp.turn;
    check_value("Manifesticks in the shops", CHECK_WAITS, "Pure's price is still in, %s", g_sp.turn);
    return 1;
}
/* the code that answers for the sticks; it stays in until the game ends and changes nothing while they are not sold. NULL = in */
static const char *sp_code(void) {
    int in = live_state(gSTK, N_LINES(gSTK));
    if (in < 0) return "another Leonida build's code is in this game, or another mod's";
    if (in || (!own_gone(g_pid) && !live_write(gSTK, N_LINES(gSTK), 1))) return NULL;
    return "the code that says that they may be sold could not be written";
}
/* the shops' data as they are loaded now. NULL = in */
static const char *sp_in(uint64_t shops, uint64_t prices) {
    static const uint32_t sells[2] = { 0x154B9850u, 0x2F2D35E0u };   /* st_food_drink, st_kiosk */
    static struct sp_shop shop[2048]; struct sp_type type[SP_MOST]; struct { struct sp_list types, of_type, shops; } h; uint64_t nodes[SP_MOST];
    int seen = 0, places = 0, lists = 0; uint32_t price[2] = { 0, 0 };
    if (sp_rd(shops + 0x10, &h, sizeof h) || sp_all(&h.types, type, sizeof *type, SP_MOST) <= 0 || sp_all(&h.shops, shop, sizeof *shop, 2048) <= 0) return "the game's shops are not as we know them";
    g_sps.shops = shops; g_sps.prices = prices;
    const char *why = sp_code();
    if (why || (why = sp_prices(prices, price))) return why;
    for (int i = 0; i < h.types.n; i++) {
        if (type[i].type != sells[0] && type[i].type != sells[1]) continue;
        int n = sp_all(&type[i].nodes, nodes, 8, SP_MOST);
        if (n < 0) places = -1;
        for (int k = 0; k < n; k++) sp_walk(nodes[k], 0, price[1] != 0, &seen, &places);
    }
    if (places <= 0) return places ? "a shop's menu is not as we know it" : "no menu has the Driip Vape";
    for (int i = 0; i < h.shops.n; i++) {
        if ((shop[i].type != sells[0] && shop[i].type != sells[1]) || shop[i].items.n > SP_MOST) continue;
        int r = sp_longer(h.shops.at + i * sizeof *shop + offsetof(struct sp_shop, items), &shop[i].items, 8, price[1] != 0);
        if (r < 0) return "a shop's list could not be made longer";
        if (r) lg("Manifesticks in the shops: shop list %08x has the Driip Vape: %d things in it, %d now", shop[i].list, shop[i].items.n, g_sps.slot[g_sps.n - 1].ours.n);
        lists += r;
    }
    if (!lists) return "no shop has the Driip Vape";
    memcpy(g_sps.price, price, sizeof price);
    if (sp_keep()) return "the prices could not be noted";
    char pure[16] = "not sold";
    if (price[1]) snprintf(pure, sizeof pure, "$%u", price[1]);
    lg("Manifesticks in the shops: in, %d menu places and %d shop lists; Vitality $%u, Pure %s", places, lists, price[0], pure);
    return NULL;
}
static void sp_tick(void) {
    static const char in[] = "sold at the counters with the Driip Vape: Basic Beach, The Lock Box", off[] = "Uncensored is off", none[] = "the game's shops are not loaded";
    int on = uc_wanted() && g_cfg[cfg_index("Uncensored")];   /* g_cfg: switched off while the game runs */
    uint64_t shops = 0, prices = 0, file = 0, price_file = 0;
    if (g_sp.pid != g_pid) { memset(&g_sp, 0, sizeof g_sp); g_sp.pid = g_pid; }
    if (!g_own || g_sp.tries >= SP_TRIES || sp_rd(g_base + SP_S, &g_sps, sizeof g_sps)) return;
    if (g_sps.magic != SP_MAGIC) {
        if (!on || g_sp.had || !g_sp.none++) return;          /* one wrong read must not cost us the notes of what was changed */
        memset(&g_sps, 0, sizeof g_sps); g_sps.magic = SP_MAGIC;
        if (sp_keep()) return;
    }
    g_sp.had = 1;
    /* only data that came from the game's files: the game drops such data as a whole, it never frees a single list of it */
    if (sp_rd(g_base + SP_SHOPS, &shops, 8) || sp_rd(g_base + SP_SHOPS - 8, &file, 8) || sp_rd(g_base + SP_PRICES, &prices, 8) || sp_rd(g_base + SP_PRICES - 8, &price_file, 8)) return;
    int again = shops == g_sp.shops && prices == g_sp.prices;
    g_sp.shops = shops; g_sp.prices = prices;
    if ((g_sps.n || g_sps.pair.at) && (shops != g_sps.shops || prices != g_sps.prices)) {
        if (!again) return;                                   /* only what two looks in a row say */
        lg("Manifesticks in the shops: the game loaded its shops again");
        /* the list that did not change place still has ours in it, and gets the game's back like the rest; the other's place is gone */
        uint32_t k = 0;
        for (uint32_t i = 0; i < g_sps.n; i++) {
            int price = g_sps.slot[i].at == g_sps.prices + SP_PRICE_LIST;
            if (price ? prices == g_sps.prices : shops == g_sps.shops) g_sps.slot[k++] = g_sps.slot[i];
        }
        g_sps.n = k;
        if (prices != g_sps.prices) g_sps.pair.at = 0;
        g_sps.shops = shops; g_sps.prices = prices;
        if (sp_keep()) return;
        sp_undo();
        return;                                               /* in again at the next look */
    }
    const char *why = !on ? off : !shops || !prices || !file || !price_file ? none : in;
    if (!on || !shops || !prices) {
        if (g_sps.n || g_sps.pair.at) sp_undo();
        if (!g_sps.n && sp_stuck()) return;
    }
    else if (why == in) {
        int whole = g_sps.n > 0 && g_sps.price[0] && (!g_sps.pair.at || sp_whose() == SP_OURS);
        for (uint32_t i = 0; i < g_sps.n; i++) whole &= sp_stands(&g_sps.slot[i], &g_sps.slot[i].ours);
        if (!whole) {
            sp_undo();
            if (own_gone(g_pid) || g_sps.n || sp_stuck()) return;
            if ((why = sp_in(shops, prices)) != NULL) { sp_undo(); g_sp.tries++; }
            else why = in;
        }
    }
    if (own_gone(g_pid)) return;
    sp_say(why);
    check_value("Manifesticks in the shops", why == in ? CHECK_OK : g_sp.tries >= SP_TRIES ? CHECK_WRONG : CHECK_WAITS, "%s; %u places changed, Vitality $%u, Pure $%u%s%s", why, g_sps.n + !!g_sps.pair.at, g_sps.price[0], g_sps.price[1],
                why == in && g_sp.no ? ", it stays out: " : "", why == in && g_sp.no ? g_sp.no : "");
}
#endif
