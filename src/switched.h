/* On / Off Messages row: the messages that only confirm what the player has just switched and sees at once (Freecam on, a row
   changed in the tab). Off keeps them in the log. A problem, an update, "ready" and what waits for the next game start use
   notify() and always show. Included by vipatch.c. */
#ifndef LEONIDA_SWITCHED_H
#define LEONIDA_SWITCHED_H
#define SWITCHED "On / off messages"   /* in settings.txt */
__attribute__((format(printf, 1, 2))) static void switched(const char *fmt, ...) {
    char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    int i = cfg_index(SWITCHED);
    if (i < 0 || g_cfg[i]) notify("%s", b); else lg("no message: %s", b);
}
static int sw_get(void) {
    int i = cfg_index(SWITCHED);
    if (i < 0) return -1;
    check_value(SWITCHED, CHECK_OK, g_cfg[i] ? "shown" : "only in this log");
    return g_cfg[i];
}
static int sw_set(int v) { (void)v; return 0; }   /* orow_tick keeps it in g_cfg and settings.txt */
#endif
