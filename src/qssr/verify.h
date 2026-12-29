/* Verify the separate PSML file against the input pinned by build.py. */
#ifndef LEONIDA_QSSR_VERIFY_H
#define LEONIDA_QSSR_VERIFY_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <bearssl_hash.h>

static int qs_module_ok(const char *path, size_t size, const uint8_t expected[32]) {
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    br_sha256_context ctx;
    br_sha256_init(&ctx);
    uint8_t buf[4096], digest[32];
    while (size) {
        size_t n=fread(buf,1,size<sizeof buf ? size : sizeof buf,f);
        if (!n) break;
        br_sha256_update(&ctx,buf,n);
        size-=n;
    }
    int complete=!size && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!complete) return 0;
    br_sha256_out(&ctx,digest);
    return memcmp(digest,expected,sizeof digest)==0;
}
#endif
