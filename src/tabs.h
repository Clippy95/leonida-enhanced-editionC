/* How the game took Leonida's two tabs: asm/tab_list.asm counts them each time the game's Settings open. One of them can only be missing
   when the game had no memory for it; its rows are then not there, their lines in settings.txt are. Included by vipatch.c;
   tested in tests/test_tabs.c. */
#ifndef LEONIDA_TABS_H
#define LEONIDA_TABS_H

#define TAB_COUNTS 0xE80F1C8u   /* own block: struct tab_counts */
#define TABS_WANTED 2u          /* port/tabrows.py TAB_HEADS */
struct tab_counts { uint32_t opened, added; };
static struct tab_counts g_tabs_last;

/* Once a second. The count is only right between two openings, so it has to be the same at two looks. */
static void tabs_tick(void) {
    static uint32_t said;                               /* the opening the log has spoken of */
    struct tab_counts c;
    if (phys_rw(g_base + TAB_COUNTS, &c, sizeof c, 0)) return;
    int same = !memcmp(&c, &g_tabs_last, sizeof c);
    g_tabs_last = c;
    if (!c.opened) { said = 0; check_value("LEONIDA tabs", CHECK_WAITS, "Settings not opened yet in this game"); return; }
    if (!same) return;
    check_value("LEONIDA tabs", c.added == TABS_WANTED ? CHECK_OK : CHECK_WRONG, "%u of %u in the game's Settings, opened %u time(s)", c.added, TABS_WANTED, c.opened);
    if (c.added == TABS_WANTED || said == c.opened) return;
    said = c.opened;
    lg("LEONIDA tabs: only %u of %u went into the game's Settings: the game had no memory for more. Open Settings again, or use settings.txt for the missing rows",
       c.added, TABS_WANTED);
}
#endif
