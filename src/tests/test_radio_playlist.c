#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "radio/player/playlist.h"

static void check_tracks(void) {
    struct radio_track t[] = {
        {"/mnt/usb0/radio/rock/01.wav", 2},
        {"/data/leonida-ee/radio/radio/01.wav", 1},
        {"/data/leonida-ee/radio/01.wav", 0},
        {"/mnt/ext0/radio/radio/02.wav", 1}
    };
    qsort(t, sizeof t / sizeof *t, sizeof *t, radio_track_order);
    assert(t[0].folder == 0 && !strcmp(t[0].path, "/data/leonida-ee/radio/01.wav"));
    assert(t[1].folder == 1 && t[2].folder == 1 && t[3].folder == 2);
}

static void check_text(void) {
    char s[RADIO_SONG_SIZE];
    radio_title(s, "Bass | Pop", "a~n~b\nc", "artist");
    assert(!strcmp(s, "Bass / Pop~n~a-n-b c~n~artist"));
    radio_title(s, "", "Title", "");
    assert(!strcmp(s, "Custom~n~Title"));
    radio_title(s, "Solo folder", "Song", "");
    assert(!strcmp(s, "Solo folder~n~Song"));

    /* titles longer than a line: a second one, broken between words; what is left ends in dots */
    static const struct { const char *title, *artist, *want; } LONG[] = {
        { "Srce je moje violina (EDM Cover)", "DJ Nurse", "Srce je moje violina (EDM Cover)~n~DJ Nurse" },          /* 32: one line */
        { "Srce je moje violina (EDM Cover) 2", "", "Srce je moje violina (EDM Cover)~n~2" },
        { "Bohemian Rhapsody (Remastered 2011) [Live Aid]", "Queen", "Bohemian Rhapsody (Remastered~n~2011) [Live Aid]~n~Queen" },
        { "The Rise and Fall of Ziggy Stardust and the Spiders from Mars (Anniversary Edition)", "Bowie",
          "The Rise and Fall of Ziggy~n~Stardust and the Spiders from...~n~Bowie" },
        { "Song", "Earth, Wind & Fire featuring The Emotions and more", "Song~n~Earth, Wind & Fire featuring..." },
        { "0123456789012345678901234567890123456789012345678901234567890123456789", "0123456789012345678901234567890123456789",
          "01234567890123456789012345678901~n~23456789012345678901234567890...~n~01234567890123456789012345678..." },
        { "Song (and - more of the same thing)", "", "Song (and - more of the same~n~thing)" },
        { "   Spaces    ", " x ", "Spaces    ~n~x " },
    };
    char want[RADIO_SONG_SIZE];
    for (size_t i = 0; i < sizeof LONG / sizeof *LONG; i++) {
        radio_title(s, "", LONG[i].title, LONG[i].artist); snprintf(want, sizeof want, "Custom~n~%s", LONG[i].want);
        if (strcmp(s, want)) { puts(s); puts(want); abort(); }
    }
    /* every length, every alphabet: whole characters, no line wider than RADIO_LINE, no more bytes than the payload's label has room for */
    static const char *const LETTERS[] = { "a", "W ", "\xc5\xa1", "\xd0\x96 \xd0\xb8", "\xe3\x81\x82", "\xe2\x80\x99t", "\xf0\x9f\x8e\xb5", "ab cde \xe6\xad\x8c" };
    for (size_t k = 0; k < sizeof LETTERS / sizeof *LETTERS; k++) for (int len = 1; len < 159; len++) {
        char text[160] = ""; while (strlen(text) + strlen(LETTERS[k]) <= (size_t)len) strcat(text, LETTERS[k]);
        radio_title(s, text, text, text);
        assert(strlen(s) <= 22 + 9 + RADIO_TITLE_BYTES + RADIO_ARTIST_BYTES);
        int lines = 1; char *p = s;
        for (char *e; (e = strstr(p, "~n~")); p = e + 3, lines++) { *e = 0; char same[RADIO_SONG_SIZE]; radio_text(same, sizeof same, p, 1); assert(!strcmp(same, p) && (lines == 1 || radio_fit(p, 200, RADIO_LINE) == strlen(p))); }
        assert(lines <= 4 && radio_fit(p, 200, RADIO_LINE) == strlen(p));
    }
    radio_text(s, 5, "ab\xe2\x82\xac", 0);
    assert(!strcmp(s, "ab"));
    radio_text(s, 6, "ab\xe2\x82\xac", 0);
    assert(!strcmp(s, "ab\xe2\x82\xac"));
    radio_text(s, 16, "a\xf0\x9f\x8e", 0);
    assert(!strcmp(s, "a"));
    radio_text(s, 16, "S\xed\xa0\x80", 0);
    assert(!strcmp(s, "S"));
    radio_text(s, 16, "\xf0\x9f\x8e\xb5", 0);
    assert(!strcmp(s, "\xf0\x9f\x8e\xb5"));
    radio_text(s, 1, "X", 0);
    assert(!s[0]);
}

int main(void) {
    check_tracks();
    check_text();
    puts("Custom radio playlist tests passed");
    return 0;
}
