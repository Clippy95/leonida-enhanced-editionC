/* Is this console a PS5 Pro? Two rows of the LEONIDA tab do something on a PS5 Pro only, and are left out of the tab (tab_base.h) where
   it is sure that this is none. Not sure = they stay. settings.txt has their keys on every console. Included by vipatch.c. */
#ifndef LEONIDA_CONSOLE_MODEL_H
#define LEONIDA_CONSOLE_MODEL_H
#include <string.h>

/* Both have to say it: the model's name (CFI-1... and CFI-2... are a PS5, CFI-7... is a PS5 Pro) and the system's own answer, the one GTA VI
   goes by too (sceKernelHasTrinityMode: not 0 = PS5 Pro; -1 here = it could not be asked). */
static int sure_no_pro(const char *model, int trinity) {
    return !trinity && !strncmp(model, "CFI-", 4) && (model[4] == '1' || model[4] == '2');
}
#ifndef CONSOLE_MODEL_TEST
static int console_no_pro(void) {                     /* asked once */
    static int known = -1;
    if (known >= 0) return known;
    static const char *const LIBS[] = { "libkernel_sys.sprx", "libkernel_web.sprx", "libkernel.sprx" };
    static char model[1024];
    int trinity = -1;
    int (*name)(char *) = NULL; int (*has)(void) = NULL;
    for (int i = 0; i < 3 && !(name && has); i++) {
        uint32_t h = 0;
        if (kernel_dynlib_handle(getpid(), LIBS[i], &h) || !h) continue;
        if (!name) name = (int (*)(char *))kernel_dynlib_dlsym(getpid(), h, "sceKernelGetHwModelName");
        if (!has) has = (int (*)(void))kernel_dynlib_dlsym(getpid(), h, "sceKernelHasTrinityMode");
    }
    if (!name || name(model)) model[0] = 0;
    model[sizeof model - 1] = 0;
    if (has) trinity = has();
    known = sure_no_pro(model, trinity);
    lg("Console: model %.16s, PS5 Pro mode %d: %s", model[0] ? model : "not known", trinity,
       known ? "no PS5 Pro, its two rows are not shown" : "the PS5 Pro rows are shown");
    return known;
}
#endif
#endif
