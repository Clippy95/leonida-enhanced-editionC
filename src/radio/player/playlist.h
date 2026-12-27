#ifndef LEONIDA_RADIO_PLAYLIST_H
#define LEONIDA_RADIO_PLAYLIST_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "../game_data.h"

/* Keep the playlist with its track when sorting or shuffling. An album may
   itself be called "radio", so the last directory alone cannot identify it. */
struct radio_track { char *path; int folder; };
static inline int radio_track_order(const void *a, const void *b) {
    const struct radio_track *x = a, *y = b;
    return strcmp(x->path, y->path);
}

/* Cut only at complete characters. Tags can already have been truncated by
   their decoder. Escape the game's markup and the folders.txt separator. */
static inline void radio_text(char *dst, size_t capacity, const char *src, int station) {
    size_t n = 0;
    if (!capacity) return;
    while (*src && n + 1 < capacity) {
        unsigned char c = (unsigned char)*src;
        if (c < 0x80) {
            dst[n++] = c < 32 || c == 127 ? ' ' : c == '~' ? '-' : station && c == '|' ? '/' : (char)c;
            src++;
            continue;
        }
        size_t width = c < 0xC2 || c > 0xF4 ? 0 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (n + width >= capacity) break;
        size_t i = 1;
        while (i < width && ((unsigned char)src[i] & 0xC0) == 0x80) i++;
        if (i != width) break;
        unsigned char next = (unsigned char)src[1];
        if ((c == 0xE0 && next < 0xA0) || (c == 0xED && next >= 0xA0) ||
            (c == 0xF0 && next < 0x90) || (c == 0xF4 && next >= 0x90)) break;
        memcpy(dst + n, src, width);
        n += width;
        src += width;
    }
    dst[n] = 0;
}

/* Live broadcast: the song of a folder that is on air t seconds after the start of song pos, and in *t the point in
   it. dur[ord[k]] is the length of the folder's song k: > 0 known, 0 not measured yet, < 0 unreadable (it plays as
   nothing). Only known lengths are used. The song on air without a length resumes in place (*t kept; the caller
   measures that one file first when it can). A later song not measured yet stops the walk and starts from the top:
   measuring them all here would read every such file while the station is silent and takes no commands (issue #12). */
static inline int radio_jump(const double *dur, const int *ord, int n, int pos, double *t) {
    double total = 0;
    int known = 1;
    if (n <= 0) { *t = 0; return 0; }
    if (pos < 0 || pos >= n) pos = 0;
    if (!(*t > 0)) { *t = 0; return pos; }
    for (int k = 0; k < n; k++) {
        double d = dur[ord[k]];
        if (d > 0) total += d; else if (d == 0) known = 0;
    }
    if (known && total > 1 && *t > total) *t -= total * (double)(long long)(*t / total);
    for (int guard = 0; guard < 2 * n; guard++) {
        double d = dur[ord[pos]];
        if (d == 0) { if (guard) *t = 0; return pos; }
        if (d > 0 && *t < d - 1) return pos;
        if (d > 0) *t -= d;
        if (*t < 0) *t = 0;
        pos = (pos + 1) % n;
    }
    *t = 0;
    return pos;
}

/* The lines of the wheel's label. RADIO_LINE is how wide a line may be, in letters: about as wide as the line with the buttons under it, so
   nothing here is wider than what the wheel is known to draw. A long title takes a second line. The byte limits keep station, title,
   artist and the buttons inside the payload's label (radio_label.h, RI_LBL_N) for every alphabet. */
#define RADIO_LINE         32
#define RADIO_TITLE_BYTES  88
#define RADIO_ARTIST_BYTES 40
/* How many bytes of s fit into this many letters and bytes, whole characters only. An East Asian letter or a picture is two wide. */
static inline size_t radio_fit(const char *s, size_t bytes, int letters) {
    size_t n = 0;
    while (s[n]) {
        const unsigned char *c = (const unsigned char *)s + n;
        size_t len = *c < 0x80 ? 1 : *c < 0xE0 ? 2 : *c < 0xF0 ? 3 : 4;
        int wide = len == 4 || *c == 0xE1 || (*c > 0xE2 && *c < 0xF0) || (*c == 0xE2 && c[1] >= 0xBA) ? 2 : 1;
        if (n + len > bytes || wide > letters) break;
        n += len; letters -= wide;
    }
    return n;
}
/* Where a line that could hold n bytes of s ends: behind the last whole word, or inside a word that is longer than half of the line. */
static inline size_t radio_break(const char *s, size_t n) {
    if (s[n] && s[n] != ' ') for (size_t k = n; k > n / 2; k--) if (s[k - 1] == ' ') { n = k - 1; break; }
    while (n && s[n - 1] == ' ') n--;
    return n;
}
/* src, a radio_text, on up to this many lines; what does not fit ends in "...". dst: room for bytes, 3 more per extra line and the end. */
static inline void radio_lines(char *dst, size_t bytes, const char *src, int lines) {
    size_t out = 0;
    for (;; lines--) {
        while (*src == ' ') src++;
        size_t fit = radio_fit(src, bytes, RADIO_LINE);
        if (!src[fit]) { memcpy(dst + out, src, fit + 1); return; }
        if (lines > 1) {
            size_t n = radio_break(src, fit);
            memcpy(dst + out, src, n); memcpy(dst + out + n, "~n~", 3);
            out += n + 3; src += n; bytes -= n;
            continue;
        }
        size_t n = radio_break(src, radio_fit(src, bytes - 3, RADIO_LINE - 3));
        while (n && strchr(" (-,&", src[n - 1])) n--;
        memcpy(dst + out, src, n); memcpy(dst + out + n, "...", 4);
        return;
    }
}
/* station ~n~ title [~n~ its second line] [~n~ artist]. The payload appends the wheel's buttons. */
static inline void radio_title(char dst[RADIO_SONG_SIZE], const char *station, const char *title, const char *artist) {
    char a[23], text[160], b[RADIO_TITLE_BYTES + 4], c[RADIO_ARTIST_BYTES + 1];
    radio_text(a, sizeof a, station, 1);
    radio_text(text, sizeof text, title, 0); radio_lines(b, RADIO_TITLE_BYTES, text, 2);
    radio_text(text, sizeof text, artist, 0); radio_lines(c, RADIO_ARTIST_BYTES, text, 1);
    snprintf(dst, RADIO_SONG_SIZE, "%s~n~%s%s%s", a[0] ? a : "Custom", b, c[0] ? "~n~" : "", c);
}

#endif
