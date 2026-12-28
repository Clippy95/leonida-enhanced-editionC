/* See row_pics.h. */
#include <stddef.h>
#include <string.h>
#include "row_pics.h"
struct row_jpg { const uint8_t *data; uint32_t n; };
#include "row_pics_data.h"   /* made by mk_row_pics_h.py: ROW_JPGS */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_THREAD_LOCALS             /* no pthread_key_* imports; one thread uses it */
#define STBI_ASSERT(x) ((void)0)          /* no abort() import */
#include "radio/third_party/stb_image.h"
#pragma GCC diagnostic pop

int row_pic(uint32_t row, uint32_t setting, uint8_t *rgba) {
    if (row >= sizeof ROW_JPGS / sizeof ROW_JPGS[0] || setting >= sizeof ROW_JPGS[0] / sizeof ROW_JPGS[0][0] || !ROW_JPGS[row][setting].n) return 0;
    int w = 0, h = 0, parts;
    uint8_t *px = stbi_load_from_memory(ROW_JPGS[row][setting].data, (int)ROW_JPGS[row][setting].n, &w, &h, &parts, 4);
    int ok = px && w == RP_W && h == RP_H;
    if (ok) memcpy(rgba, px, (size_t)RP_W * RP_H * 4);
    stbi_image_free(px);
    return ok;
}
