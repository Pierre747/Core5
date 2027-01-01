/* 0.9.9: without a language pack, every screen speaks US English. Builds
 * the whole interface (every tab, every Options page, two screen sizes)
 * with no pack loaded and reads every label and placeholder, shown or not:
 * none may look French. Data (names of nodes, messages) is left out: the
 * model is empty. */
#include "ui_test_helpers.h"
#include "app/meshcore_i18n.h"
#include "app/meshcore_model.h"
#include "app/meshcore_storage.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_settings.h"
#include <ctype.h>
#include <unistd.h>

static uint32_t now;
static uint32_t clock_now(void) { return now; }

/* Words that may hold French letters in English: place names, the names of
 * the languages themselves. */
static const char *const allowed[] = {"Nouméa", "Réunion", "Français", "Español", "FRANÇAIS", "ESPAÑOL", "Deutsch", "DEUTSCH", "中文", NULL};

static unsigned int leaks;

static bool word_in(const char *text, const char *word)
{
    size_t n = strlen(word);
    for (const char *p = text; (p = strstr(p, word)) != NULL; p += n) {
        bool start = p == text || !isalpha((unsigned char)p[-1]);
        bool end = !isalpha((unsigned char)p[n]);
        if (start && end)
            return true;
    }
    return false;
}

static void check_text(const char *text)
{
    if (text == NULL || text[0] == '\0')
        return;
    char copy[2048];
    snprintf(copy, sizeof(copy), "%s", text);
    for (unsigned int i = 0; allowed[i] != NULL; ++i) /* blank the allowed words out */
        for (char *p; (p = strstr(copy, allowed[i])) != NULL;)
            memset(p, ' ', strlen(allowed[i]));
    static const char *const marks[] = {"à", "â", "ç", "è", "é", "ê", "ë", "î", "ï", "ô", "œ", "ù", "û", "À", "Â", "Ç", "È",
                                        "É", "Ê", "Î", "Ô", "Û", "«", "»", NULL};
    static const char *const words[] = {"le",   "la",   "les",  "des",     "du",     "une",    "pour",  "avec",   "dans",
                                        "pas",  "aucun", "aucune", "carte", "touche", "nouveau", "jamais", "ou",   "et",
                                        "AUCUN", "FERMER", "ANNULER", "OUI", "NON", "Accueil", "Carte", NULL};
    bool french = false;
    for (unsigned int i = 0; marks[i] != NULL && !french; ++i)
        french = strstr(copy, marks[i]) != NULL;
    for (unsigned int i = 0; words[i] != NULL && !french; ++i)
        french = word_in(copy, words[i]);
    if (french) {
        fprintf(stderr, "French text: \"%s\"\n", text);
        ++leaks;
    }
}

static void scan(lv_obj_t *obj)
{
    if (lv_obj_check_type(obj, &lv_label_class))
        check_text(lv_label_get_text(obj));
    else if (lv_obj_check_type(obj, &lv_textarea_class))
        check_text(lv_textarea_get_placeholder_text(obj));
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i)
        scan(lv_obj_get_child(obj, (int32_t)i));
}

static void run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 50) {
        now += 50;
        lv_timer_handler();
    }
}

static void check_screens(int32_t width, int32_t height)
{
    lv_display_t *display = lv_display_create(width, height);
    CHECK(display != NULL);
    lv_display_delete_refr_timer(display);
    static meshcore_model_t model;
    meshcore_model_init(&model);
    lv_obj_t *nav = meshcore_navigation_create(lv_display_get_screen_active(display));
    CHECK(nav != NULL && meshcore_navigation_bind_model(nav, &model));
    lv_obj_t *settings = meshcore_navigation_get_settings(nav);
    for (unsigned int tab = 0; tab < 5; ++tab) {
        CHECK(meshcore_navigation_select(nav, tab));
        run(600);
        scan(lv_display_get_screen_active(display));
    }
    for (int category = 0; category <= MESHCORE_OPTIONS_ABOUT; ++category) {
        CHECK(meshcore_settings_open(settings, category));
        run(400);
        scan(settings);
    }
    scan(lv_display_get_layer_top(display));
    lv_obj_delete(nav);
    run(100);
    lv_display_delete(display);
}

int main(void)
{
    setenv("TZ", "UTC0", 1);
    tzset();
    meshcore_i18n_reset(); /* no pack: English */
    CHECK(strcmp(meshcore_i18n_code(), "en") == 0);
    lv_init();
    lv_tick_set_cb(clock_now);
    char card[] = "/tmp/meshcore-english-XXXXXX";
    CHECK(mkdtemp(card) != NULL);
    meshcore_device_set_storage(card);
    CHECK(meshcore_device_apply_language()); /* "en" by default: built in */
    check_screens(1280, 720);
    check_screens(320, 480);
    meshcore_device_set_storage(NULL);
    CHECK(meshcore_storage_remove_tree(card));
    lv_deinit();
    if (leaks != 0) {
        fprintf(stderr, "%u French texts in the English interface\n", leaks);
        return EXIT_FAILURE;
    }
    puts("English: every tab and Options page at 1280x720 and 320x480, no French text passed");
    return EXIT_SUCCESS;
}
