/* phys_mem.h on made-up page tables with 4 KB, 2 MB and 1 GB entries: every byte lands where the tables say, and no kernel_copyin is
   longer than 4 KB. The console's writes through a pipe that takes 8 KB and more another way: it waits for ever or takes the console down. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define KERNEL_OFFSET_VMSPACE_VM_PMAP 1
#define KERNEL_OFFSET_PROC_P_VMSPACE 0
static size_t writes, reads, longest;
static int kernel_copyout(intptr_t k, void *u, size_t n) { reads++; memcpy(u, (void *)k, n); return 0; }
static uint64_t kernel_getlong(intptr_t k) { return *(uint64_t *)k; }
static int kernel_copyin(const void *u, intptr_t k, size_t n) {
    writes++;
    if (n > longest) longest = n;
    if (n < 8192) memcpy((void *)k, u, n);
    return 0;                                    /* nobody hears of a longer one: the console is gone */
}
static int kernel_dynlib_handle(pid_t p, const char *n, uint32_t *h) { (void)p; (void)n; *h = 0; return -1; }
static intptr_t kernel_dynlib_mapbase_addr(pid_t p, uint32_t h) { (void)p; (void)h; return 0; }
static intptr_t kernel_get_proc(pid_t p) { (void)p; return 0; }
#include "phys_mem.h"

#define RAM   (12u << 20)
#define LARGE 0x10f4c00000ull                    /* two 2 MB entries, the second one lower in memory */
#define SMALL 0x200178000ull                     /* 4 KB entries, swapped in pairs */
#define HUGE_ 0x7fc0000000ull                    /* a 1 GB entry */
#define BITS  (0x67ull | 0xFFF0000000000000ull)
static uint8_t *ram; static uint64_t next = 0x1000;
static void map(uint64_t va, uint64_t pa, int sh) {
    uint64_t t = 0;
    for (int s = 39; s > sh; s -= 9) {
        uint64_t *e = (uint64_t *)(ram + t) + ((va >> s) & 511);
        if (!(*e & 1)) { *e = next | BITS; next += 0x1000; }
        t = *e & 0x000ffffffffff000ull;
    }
    ((uint64_t *)(ram + t))[(va >> sh) & 511] = pa | BITS | (sh > 12 ? 0x1080 : 0x80);
}
static uint64_t where(uint64_t va) {
    return va >= HUGE_ ? va - HUGE_ : va >= LARGE ? (va - LARGE < 0x200000 ? 0x800000 : 0x600000) + (va & 0x1fffff) : 0x400000 + ((va - SMALL) ^ 0x1000);
}
/* a write of n bytes and the read back; most: how many writes that may take */
static void run(uint64_t va, size_t n, size_t most) {
    uint8_t *b = malloc(n), *r = calloc(1, n), *was = malloc(RAM);
    for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(i * 31 + (i >> 9) + 1);
    memcpy(was, ram, RAM); writes = longest = 0;
    assert(!phys_rw(va, b, n, 1));
    assert(longest <= 0x1000 && writes <= most);
    for (size_t i = 0; i < n; i++) { assert(ram[where(va + i)] == b[i]); was[where(va + i)] = b[i]; }
    assert(!memcmp(was, ram, RAM));              /* and nothing beside it */
    assert(!phys_rw(va, r, n, 0) && !memcmp(b, r, n));
    free(b); free(r); free(was);
}

int main(void) {
    (void)eboot_base; (void)proc_cr3;
    ram = calloc(1, RAM); g_dmap = (uint64_t)(uintptr_t)ram;
    map(LARGE, 0x800000, 21); map(LARGE + 0x200000, 0x600000, 21); map(HUGE_, 0, 30);
    for (uint64_t o = 0; o < 0x110000; o += 0x1000) map(SMALL + o, where(SMALL + o), 12);
    run(LARGE + 0x20, 1003384, 245);             /* the list of prices */
    run(LARGE + 0x100200, 65536, 16);            /* a playlist's picture */
    run(LARGE + 0x1ff801, 65536, 17);            /* over the end of an entry */
    run(HUGE_ + 0x300123, 20000, 5);
    run(SMALL + 0x20, 1003384, 245);             /* as it always was */
    run(SMALL + 0x200, 65536, 17);
    run(LARGE + 0xff8, 0x1000, 1);               /* up to 4 KB inside one entry stays one write */
    run(SMALL + 0x1ffc, 8, 2);
    static uint8_t big[1 << 20]; reads = 0;
    assert(!phys_rw(LARGE, big, sizeof big, 0) && reads == 1);   /* reads have no limit */
    assert(phys_rw(LARGE + 0x3ffff8, big, 16, 1) == -1 && phys_rw(0x5000, big, 8, 0) == -1);
    free(ram);
    puts("Physical memory checks passed");
    return 0;
}
