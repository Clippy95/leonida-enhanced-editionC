/* Images and textures of the game's UI, as the payload reads and fills them. A picture made by the game's image factory has a plane at image +0x38 {u32 w,
   u32 h, u64 pitch, u64 size, u8 *data}. Its texture is made with the game's UI texture manager [[RI_HAL_A] + 0x9E80] (RI_HAL_B as fallback):
   [image + 0x10] = texture, [[texture + 0x60]] = grcTexture. /data/leonida-ee/radio/icon-bgra.txt swaps R and B for a test. Included by radio_runtime.h. */
#ifndef LEONIDA_UI_IMAGE_H
#define LEONIDA_UI_IMAGE_H
static int tex_dims_ok(uint64_t t, int w, int h) {
    uint16_t wh[2] = {0};
    if (t < 0x100000000ull || (t & 7) || rc_rd(t + 0x38, wh, 4)) return 0;
    return wh[0] == w && wh[1] == h;
}
static uint64_t ic_tm(void) {                 /* the UI texture manager (checked by its vtable) */
    static const uint32_t hals[2] = { RI_HAL_A, RI_HAL_B };
    for (int i = 0; i < 2; i++) {
        uint64_t hal = 0, tm = 0, vt = 0;
        if (i && own_gone(g_pid)) return 0;   /* the game closed at the first one */
        if (phys_rw(g_base + hals[i], &hal, 8, 0) || !hal || rc_rd(hal + 0x9E80, &tm, 8) || !tm || rc_rd(tm, &vt, 8)) continue;
        if (vt == g_base + RI_TM_VT) return tm;
    }
    return 0;
}
/* validator: image +0x10 == tex, tex vtable 0xA341D40, [[tex+0x60]] = grcTexture of that size */
static uint64_t ic_check_tex_of(const char *who, uint64_t img, uint64_t tex, int w, int h) {
    uint64_t link = 0, vt = 0, p60 = 0, g = 0;
    if (!tex || rc_rd(img + 0x10, &link, 8) || link != tex || rc_rd(tex, &vt, 8) || vt != g_base + RI_TEX_VT ||
        rc_rd(tex + 0x60, &p60, 8) || !p60 || rc_rd(p60, &g, 8) || !tex_dims_ok(g, w, h)) {
        lg("%s: texture check failed (image %llx link %llx tex %llx vt %llx grc %llx)", who,
           (unsigned long long)img, (unsigned long long)link, (unsigned long long)tex, (unsigned long long)(vt ? vt - g_base : 0),
           (unsigned long long)g);
        return 0;
    }
    return g;
}
/* h rows of RGBA into an image the game made; 0 = done. It asks for the closing game every 32 rows: no more than 64 KB go through the page tables of one that has closed */
enum { IC_ROWS = 32 };
static int ic_fill_with(const char *who, uint64_t img, const uint8_t *src, int w, int h) {
    static uint8_t row[2048];
    const size_t n = (size_t)w * 4;
    struct { uint32_t w, h; uint64_t pitch, size, data; } d = {0};
    uint64_t dp = 0, link = 0;
    if (!img || rc_rd(img + 0x38, &dp, 8) || !dp || rc_rd(dp, &d, sizeof d)) { lg("%s: image %llx unreadable: not used", who, (unsigned long long)img); return -1; }
    if (n > sizeof row || d.w != (uint32_t)w || d.h != (uint32_t)h || d.pitch < n || d.pitch > 0x2000 || d.size < d.pitch * (uint64_t)h || !d.data) {
        lg("%s: image %llx is %ux%u pitch %llu size %llu data %llx: not used", who, (unsigned long long)img, d.w, d.h,
           (unsigned long long)d.pitch, (unsigned long long)d.size, (unsigned long long)d.data); return -1;
    }
    if (rc_rd(img + 0x10, &link, 8) || link) { lg("%s: image %llx already has a texture %llx: not used", who, (unsigned long long)img, (unsigned long long)link); return -1; }
    int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
    for (int r = 0; r < h; r++) {               /* pixels BEFORE the texture is made from them */
        if (!(r % IC_ROWS) && own_gone(g_pid)) return -1;
        memcpy(row, src + (size_t)r * n, n);
        if (bgra) for (size_t x = 0; x < n; x += 4) { uint8_t t = row[x]; row[x] = row[x + 2]; row[x + 2] = t; }
        /* phys_rw, not kernel_proc_copyin: when the last row crosses into a new page, copyin zeroed the heap header
           right after the buffer and the game's allocator crashed later (console 2026-12-09) */
        if (phys_rw(d.data + (uint64_t)r * d.pitch, row, n, 1)) { lg("%s: pixel write failed at row %d", who, r); return -1; }
    }
    lg("%s: our %dx%d picture in image %llx (data %llx pitch %llu%s)", who, w, h, (unsigned long long)img,
       (unsigned long long)d.data, (unsigned long long)d.pitch, bgra ? ", BGRA" : "");
    return 0;
}
#endif
