/* When the player is told what does not go together among Frame Rate, 120 Hz and Resolution (rate_hint.h). Each case is a process of its own:
   the payload remembers for its run, the file for the next ones. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define DIR_ "."
static const char *const NAMES[] = { "60 FPS", "40 FPS", "1080p", "720p", "120 Hz" };
static int g_cfg[5], g_no_pro = 1, shown;
static long g_play_s = 1;
static char last[200];
static int cfg_index(const char *name) { for (int i = 0; i < 5; i++) if (!strcmp(NAMES[i], name)) return i; return -1; }
static void lg(const char *f, ...) { (void)f; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last, sizeof last, f, a); va_end(a); shown++; }
#include "rate_hint.h"

static void set(int choice) { for (int i = 0; i < 5; i++) g_cfg[i] = choice >> i & 1; }
static int run(int choice, int no_pro, long play_s) {          /* a start of the payload and a minute; how many messages */
    int st;
    fflush(NULL);
    if (!fork()) {
        set(choice); g_no_pro = no_pro; g_play_s = play_s;
        for (int s = 0; s < 60; s++) rate_hint();
        assert(!shown || !strcmp(last, "40 FPS needs 1080p on this PS5, 1440p gives about 30"));
        exit(shown);
    }
    assert(wait(&st) > 0 && WIFEXITED(st));
    return WEXITSTATUS(st);
}
int main(void) {
    char dir[] = "/tmp/hint-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    for (int choice = 0; choice < 32; choice++) {              /* only 40 FPS without 60 (that one wins), 1080p and 720p; 120 Hz does not matter */
        int want = (choice & 15) == 2;
        assert(run(choice, 1, 1) == want && (access(HINT_FILE, F_OK) == 0) == want);
        if (want) { assert(!run(choice, 1, 1) && !run(0, 1, 1) && !run(choice, 1, 1)); assert(!unlink(HINT_FILE)); }   /* not at the next starts */
        assert(!run(choice, 0, 1) && !run(choice, 1, 0) && access(HINT_FILE, F_OK));     /* a Pro, or not sure; nobody in the game yet */
    }
    set(0); rate_hint(); assert(!shown); set(2); rate_hint(); assert(shown == 1);        /* chosen while playing: at once */
    set(4); rate_hint(); set(2); rate_hint(); assert(shown == 1);
    for (int choice = 0; choice < 32; choice++) {
        set(choice);
        assert((*hz_hint("120 Hz", 1) != 0) == !(choice & 3) && !*hz_hint("120 Hz", 0) && !*hz_hint("1080p", 1));
    }
    unlink(HINT_FILE); assert(!chdir("/") && !rmdir(dir));
    puts("40 FPS at 1440p on a base PS5 is said once, 120 Hz with 30 FPS in the row's message");
    return 0;
}
