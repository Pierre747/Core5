/* Tests written before 0.9.9 read the interface in French: this file, built
 * into them (CMakeLists.txt), loads lang/fr.lang before main, as a Tab5 with
 * the French pack on its card does at start. English is covered by
 * test_meshcore_i18n and test_meshcore_english. */
#include "app/meshcore_i18n.h"
#include <stdio.h>
#include <stdlib.h>

__attribute__((constructor)) static void meshcore_test_french(void)
{
    /* CORE5_TEST_LANG=en: the built-in English (the documentation's
     * screenshots, 0.9.19). */
    const char *lang = getenv("CORE5_TEST_LANG");
    if (lang != NULL && lang[0] == 'e' && lang[1] == 'n' && lang[2] == '\0')
        return;
    /* 1.0.7: CORE5_TEST_LANG=de, es or zh, that pack instead (the screenshots). */
    const char *path = MESHCORE_SOURCE_DIR "/lang/fr.lang";
    if (lang != NULL && lang[0] == 'd' && lang[1] == 'e' && lang[2] == '\0')
        path = MESHCORE_SOURCE_DIR "/lang/de.lang";
    else if (lang != NULL && lang[0] == 'e' && lang[1] == 's' && lang[2] == '\0')
        path = MESHCORE_SOURCE_DIR "/lang/es.lang";
    else if (lang != NULL && lang[0] == 'z' && lang[1] == 'h' && lang[2] == '\0')
        path = MESHCORE_SOURCE_DIR "/lang/zh.lang";
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "test: lang/fr.lang missing\n");
        exit(1);
    }
    static char text[256 * 1024];
    size_t n = fread(text, 1, sizeof(text), f);
    fclose(f);
    meshcore_i18n_stats_t st;
    if (n == 0 || n == sizeof(text) || !meshcore_i18n_load(text, n, &st) || st.refused != 0) {
        fprintf(stderr, "test: lang/fr.lang unusable (%u refused, line %u)\n", st.refused, st.line);
        exit(1);
    }
}
