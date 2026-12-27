/* The game caches localized strings when it starts. Keep the choice in
 * the user profile and bind the selected resources before initialization. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "win32hle.h"
#include "language.h"

static char preference[PATH_MAX];
static int french, selected_french;
static char *settings_file;

/* The settings screen is reloaded on each visit. Keep its captions in the
 * running language and put the pending choice first in the scroll list. */
static void select_menu(int selected) {
    selected_french = selected;
    if (settings_file)
        snprintf(settings_file, sizeof "gameSettings.xml", "options_%s%s.xml",
                 french ? "fr" : "en", selected ? "fr" : "en");
}

void stl_language_init(const char *user, const char *override) {
    char saved[8] = "";
    if (snprintf(preference, sizeof preference, "%s/language.txt", user) >= (int)sizeof preference)
        preference[0] = 0;
    FILE *f = fopen(preference, "r");
    if (f) { (void)fscanf(f, "%7s", saved); fclose(f); }
    french = !strcmp(override ? override : saved, "fr");
}

/* 1.2 has separate filename tables for each context. Change only complete,
 * equal-length filenames in the mapped image, leaving the disc files intact. */
void stl_language_bind(uint32_t base, uint32_t span) {
    static const char *files[] = { "Dynamic_Localized_Strings_EN.xml", "LabelMap_EN.xml",
                                   "Objectives_Localized_Strings_EN.xml" };
    if (access("ui/options_enen.xml", R_OK) || access("ui/options_enfr.xml", R_OK) ||
        access("ui/options_fren.xml", R_OK) || access("ui/options_frfr.xml", R_OK)) {
        fprintf(stderr, "[language] original English menu (language pack missing)\n");
        return;
    }
    for (int i = 0; i < 3; i++) {
        char path[64];
        strcpy(path, files[i]);
        memcpy(strstr(path, "_EN."), "_FR.", 4);
        if (access(path, R_OK)) french = 0;
    }
    settings_file = NULL;
    unsigned char *image = hle_ptr(base);
    for (size_t pos = 0; pos + sizeof "gameSettings.xml" <= span; pos++) {
        char *name = (char *)image + pos;
        if (!memcmp(name, "gameSettings.xml", sizeof "gameSettings.xml"))
            settings_file = name;
        if (!french || (*name != 'D' && *name != 'O' && *name != 'L')) continue;
        for (int i = 0; i < 3; i++) {
            size_t n = strlen(files[i]);
            if (pos + n < span && !memcmp(name, files[i], n+1)) memcpy(name+n-6, "FR", 2);
        }
    }
    select_menu(french);
    fprintf(stderr, "[language] active %s\n", french ? "fr" : "en");
}

int stl_language_action(uint32_t atom) {
    if (!atom || !hle_vm_readable(atom, 4)) return 0;
    uint32_t va = MEM32(atom);
    if (!va || !hle_vm_readable(va, sizeof "STL_LANGUAGE_FR")) return 0;
    const char *name = hle_ptr(va);
    const char *code = !strcmp(name, "STL_LANGUAGE_FR") ? "fr" :
                       !strcmp(name, "STL_LANGUAGE_EN") ? "en" : NULL;
    if (!code) return 0;
    /* The list fires DoAction on initialization and while holding an arrow.
     * Opening settings alone must not persist a command-line override. */
    int next_french = code[0] == 'f';
    if (next_french == selected_french) return 1;
    char tmp[PATH_MAX + 12];
    snprintf(tmp, sizeof tmp, "%s.XXXXXX", preference);
    int fd = preference[0] ? mkstemp(tmp) : -1;
    int ok = fd >= 0 && write(fd, code, 2) == 2;
    if (fd >= 0 && close(fd)) ok = 0;
    if (!ok || rename(tmp, preference)) {
        if (fd >= 0) unlink(tmp);
        fprintf(stderr, "[language] cannot save %s\n", preference);
    } else {
        select_menu(next_french);
        fprintf(stderr, "[language] next launch %s\n", code);
    }
    return 1;
}
