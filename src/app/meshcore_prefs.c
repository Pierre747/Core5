#include "meshcore_prefs.h"
#include "meshcore_i18n.h"
#include "meshcore_radio_link.h"
#include "meshcore_ble_link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const unsigned int sleep_steps[] = {0, 30, 60, 120, 300, 600};
static const unsigned int lock_steps[] = {0, 60, 300, 900};
static const unsigned int screen_off_steps[] = {0, 60, 300, 600, 1800, 3600};

static const meshcore_timezone_t zones[] = {
    {"Europe/Paris", N_("Paris, Brussels, Berlin (CET/CEST)"), "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/London", N_("London, Dublin (GMT/BST)"), "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Europe/Lisbon", N_("Lisbon, Canary Islands (WET/WEST)"), "WET0WEST,M3.5.0/1,M10.5.0"},
    {"UTC", N_("UTC (universal time)"), "UTC0"},
    {"America/Toronto", N_("Montreal, New York (EST/EDT)"), "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Martinique", N_("Martinique, Guadeloupe (AST)"), "AST4"},
    {"America/Cayenne", N_("French Guiana (UTC−3)"), "<-03>3"},
    {"Indian/Reunion", N_("Réunion (UTC+4)"), "<+04>-4"},
    {"Pacific/Noumea", N_("Nouméa (UTC+11)"), "<+11>-11"},
    {"Pacific/Tahiti", N_("Tahiti (UTC−10)"), "<-10>10"},
};

void meshcore_prefs_defaults(meshcore_prefs_t *p)
{
    if (p == NULL)
        return;
    memset(p, 0, sizeof(*p));
    p->theme = MESHCORE_THEME_VIOLET;
    p->sound = true;
    p->volume = 60;
    p->touch_sound = false;
    p->layout = MESHCORE_LAYOUT_QWERTY; /* US English out of the box (0.9.9) */
    snprintf(p->language, sizeof(p->language), "en");
    p->clock_24h = false;
    p->timezone = 0;
    p->time_auto = true;
    p->backlight = 80;
    p->sleep_s = 0; /* never by default: the user chooses (tests and demos stay awake) */
    p->lock_s = 0;
    p->bluetooth = false;
    p->update_check = true;
    p->update_beta = false;
    p->dnd = false;
    p->advert_every_min = 0;
    p->advert_position = MESHCORE_ADVERT_POSITION_NONE; /* nothing given away unless asked */
    p->new_contact_alert = true;
    p->screensaver = true;
    p->animations = true;
    p->screen_off_s = 600;
    p->dnd_schedule = false;
    p->dnd_from = 22 * 60;
    p->night_auto = MESHCORE_NIGHT_AUTO_OFF; /* 1.0.12: an option, never by default */
    p->night_from = 21 * 60;
    p->night_to = 7 * 60;
    p->dnd_to = 7 * 60;
    p->timezone_auto = true;
}

bool meshcore_prefs_dnd_scheduled_at(const meshcore_prefs_t *p, unsigned int minute)
{
    if (p == NULL || !p->dnd_schedule || p->dnd_from == p->dnd_to)
        return false;
    minute %= 1440U;
    if (p->dnd_from < p->dnd_to)
        return minute >= p->dnd_from && minute < p->dnd_to;
    return minute >= p->dnd_from || minute < p->dnd_to; /* across midnight */
}

bool meshcore_prefs_night_hours_at(const meshcore_prefs_t *p, unsigned int minute)
{
    if (p == NULL || p->night_from == p->night_to)
        return false;
    minute %= 1440U;
    if (p->night_from < p->night_to)
        return minute >= p->night_from && minute < p->night_to;
    return minute >= p->night_from || minute < p->night_to; /* across midnight */
}

unsigned int meshcore_prefs_backlight_step(unsigned int percent, int dir)
{
    if (percent < MESHCORE_PREFS_BACKLIGHT_MIN)
        percent = MESHCORE_PREFS_BACKLIGHT_MIN;
    if (percent > 100U)
        percent = 100U;
    if (dir > 0)
        percent = percent < 10U ? percent + 1U : (percent / 5U + 1U) * 5U;
    else if (dir < 0)
        percent = percent <= 10U ? percent - 1U : (percent + 4U) / 5U * 5U - 5U;
    if (percent < MESHCORE_PREFS_BACKLIGHT_MIN)
        percent = MESHCORE_PREFS_BACKLIGHT_MIN;
    return percent > 100U ? 100U : percent;
}

unsigned int meshcore_prefs_dnd_step(unsigned int minute, int dir)
{
    unsigned int m = (minute % 1440U + 15U) / 30U * 30U % 1440U;
    if (dir > 0)
        m = (m + 30U) % 1440U;
    else if (dir < 0)
        m = (m + 1440U - 30U) % 1440U;
    return m;
}

void meshcore_prefs_hour_text(unsigned int minute, char *out, size_t size)
{
    if (out != NULL && size > 0)
        snprintf(out, size, "%02u:%02u", minute % 1440U / 60U, minute % 60U);
}

static unsigned int step(const unsigned int *steps, size_t n, unsigned int value, int dir)
{
    size_t at = 0;
    unsigned int best = (unsigned int)-1;
    for (size_t i = 0; i < n; ++i) { /* nearest allowed value */
        unsigned int d = value > steps[i] ? value - steps[i] : steps[i] - value;
        if (d < best) {
            best = d;
            at = i;
        }
    }
    if (dir > 0 && at + 1 < n)
        ++at;
    else if (dir < 0 && at > 0)
        --at;
    return steps[at];
}

unsigned int meshcore_prefs_sleep_step(unsigned int s, int dir)
{
    return step(sleep_steps, sizeof(sleep_steps) / sizeof(sleep_steps[0]), s, dir);
}

unsigned int meshcore_prefs_lock_step(unsigned int s, int dir)
{
    return step(lock_steps, sizeof(lock_steps) / sizeof(lock_steps[0]), s, dir);
}

unsigned int meshcore_prefs_screen_off_step(unsigned int s, int dir)
{
    return step(screen_off_steps, sizeof(screen_off_steps) / sizeof(screen_off_steps[0]), s, dir);
}

void meshcore_prefs_duration_text(unsigned int s, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    if (s == 0)
        snprintf(out, size, "%s", _("never"));
    else if (s < 60)
        snprintf(out, size, "%u s", s);
    else
        snprintf(out, size, "%u min", s / 60);
}

/* 2 to 8 of a-z, 0-9, '-' (the rule of meshcore_lang). */
static bool language_valid(const char *code)
{
    size_t n = strlen(code);
    if (n < 2 || n >= MESHCORE_PREFS_LANGUAGE_SIZE)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (!((code[i] >= 'a' && code[i] <= 'z') || (code[i] >= '0' && code[i] <= '9') || code[i] == '-'))
            return false;
    return true;
}

void meshcore_prefs_sanitize(meshcore_prefs_t *p)
{
    if (p == NULL)
        return;
    if ((unsigned int)p->theme >= MESHCORE_THEME_COUNT)
        p->theme = MESHCORE_THEME_VIOLET;
    if ((unsigned int)p->palette >= MESHCORE_PALETTE_COUNT)
        p->palette = MESHCORE_PALETTE_VIOLET;
    if ((unsigned int)p->saver_style >= MESHCORE_SAVER_STYLES)
        p->saver_style = MESHCORE_SAVER_CLOCK;
    if ((unsigned int)p->night_auto >= MESHCORE_NIGHT_AUTO_MODES)
        p->night_auto = MESHCORE_NIGHT_AUTO_OFF;
    p->night_from = meshcore_prefs_dnd_step(p->night_from, 0);
    p->night_to = meshcore_prefs_dnd_step(p->night_to, 0);
    if (p->radio_link >= MESHCORE_RADIO_LINK_MODES)
        p->radio_link = MESHCORE_RADIO_LINK_AUTO;
    if ((unsigned int)p->layout >= MESHCORE_LAYOUT_COUNT)
        p->layout = MESHCORE_LAYOUT_QWERTY;
    /* A code, then zeros: two equal settings compare equal byte for byte. */
    char code[MESHCORE_PREFS_LANGUAGE_SIZE];
    memset(code, 0, sizeof(code));
    if (memchr(p->language, '\0', sizeof(p->language)) != NULL && language_valid(p->language))
        memcpy(code, p->language, strlen(p->language));
    else
        memcpy(code, "en", 2);
    memcpy(p->language, code, sizeof(code));
    /* 0.9.36: the Bluetooth companion, the same way (a bad address: none). */
    char address[sizeof(p->ble_address)], name[sizeof(p->ble_name)];
    uint8_t raw[6];
    memset(address, 0, sizeof(address));
    memset(name, 0, sizeof(name));
    if (memchr(p->ble_address, '\0', sizeof(p->ble_address)) != NULL && meshcore_ble_address_parse(p->ble_address, raw)) {
        memcpy(address, p->ble_address, strlen(p->ble_address));
        if (memchr(p->ble_name, '\0', sizeof(p->ble_name)) != NULL)
            for (size_t i = 0; p->ble_name[i] != '\0'; ++i) /* one line in prefs.txt */
                name[i] = (unsigned char)p->ble_name[i] < 0x20 ? '?' : p->ble_name[i];
    }
    memcpy(p->ble_address, address, sizeof(address));
    memcpy(p->ble_name, name, sizeof(name));
    if (p->ble_type > 1 || p->ble_address[0] == '\0')
        p->ble_type = 0;
    /* 0.9.40: the others, the same way; empty or repeated ones packed out. */
    size_t kept = 0;
    for (size_t k = 0; k < MESHCORE_PREFS_BLE_OTHERS; ++k) {
        char a[sizeof(p->ble_others[k].address)], nm[sizeof(p->ble_others[k].name)];
        memset(a, 0, sizeof(a));
        memset(nm, 0, sizeof(nm));
        if (memchr(p->ble_others[k].address, '\0', sizeof(a)) == NULL ||
            !meshcore_ble_address_parse(p->ble_others[k].address, raw) || strcmp(p->ble_others[k].address, p->ble_address) == 0)
            continue;
        bool twice = false;
        for (size_t j = 0; j < kept; ++j)
            twice |= strcmp(p->ble_others[j].address, p->ble_others[k].address) == 0;
        if (twice)
            continue;
        memcpy(a, p->ble_others[k].address, strlen(p->ble_others[k].address));
        if (memchr(p->ble_others[k].name, '\0', sizeof(nm)) != NULL)
            for (size_t i = 0; p->ble_others[k].name[i] != '\0'; ++i)
                nm[i] = (unsigned char)p->ble_others[k].name[i] < 0x20 || p->ble_others[k].name[i] == ',' ? '?'
                                                                                                         : p->ble_others[k].name[i];
        unsigned int t = p->ble_others[k].type > 1 ? 0 : p->ble_others[k].type;
        memcpy(p->ble_others[kept].address, a, sizeof(a));
        memcpy(p->ble_others[kept].name, nm, sizeof(nm));
        p->ble_others[kept].type = t;
        ++kept;
    }
    for (size_t k = kept; k < MESHCORE_PREFS_BLE_OTHERS; ++k)
        memset(&p->ble_others[k], 0, sizeof(p->ble_others[k]));
    if (p->volume > 100)
        p->volume = 100;
    p->volume = (p->volume + 5) / 10 * 10;
    if (p->timezone >= sizeof(zones) / sizeof(zones[0]))
        p->timezone = 0;
    /* 1.1.4 (issue #8): down to 1 %, by 1 % under 10, by 5 from 10 up. */
    if (p->backlight < MESHCORE_PREFS_BACKLIGHT_MIN)
        p->backlight = MESHCORE_PREFS_BACKLIGHT_MIN;
    if (p->backlight > 100)
        p->backlight = 100;
    if (p->backlight >= 10)
        p->backlight = (p->backlight + 2) / 5 * 5;
    p->sleep_s = meshcore_prefs_sleep_step(p->sleep_s, 0);
    p->lock_s = meshcore_prefs_lock_step(p->lock_s, 0);
    p->screen_off_s = meshcore_prefs_screen_off_step(p->screen_off_s, 0);
    p->advert_every_min = meshcore_prefs_advert_step(p->advert_every_min, 0);
    if ((unsigned int)p->advert_position >= MESHCORE_ADVERT_POSITION_COUNT)
        p->advert_position = MESHCORE_ADVERT_POSITION_NONE;
    p->dnd_from = meshcore_prefs_dnd_step(p->dnd_from, 0);
    p->dnd_to = meshcore_prefs_dnd_step(p->dnd_to, 0);
}

static const unsigned int advert_steps[] = {0, 60, 180, 360, 720, 1440};

unsigned int meshcore_prefs_advert_step(unsigned int minutes, int dir)
{
    size_t n = sizeof(advert_steps) / sizeof(advert_steps[0]), best = 0;
    for (size_t i = 0; i < n; ++i) /* nearest allowed value */
        if ((minutes > advert_steps[i] ? minutes - advert_steps[i] : advert_steps[i] - minutes) <
            (minutes > advert_steps[best] ? minutes - advert_steps[best] : advert_steps[best] - minutes))
            best = i;
    if (dir > 0 && best + 1 < n)
        ++best;
    else if (dir < 0 && best > 0)
        --best;
    return advert_steps[best];
}

size_t meshcore_prefs_timezone_count(void) { return sizeof(zones) / sizeof(zones[0]); }

const meshcore_timezone_t *meshcore_prefs_timezone(size_t i)
{
    return i < sizeof(zones) / sizeof(zones[0]) ? &zones[i] : NULL;
}

static const char *const layouts[] = {"AZERTY", "QWERTY", "QWERTZ"};
static const char *const themes[] = {N_("Violet"), N_("Night vision")};
static const char *const theme_ids[] = {"violet", "night"};
static const char *const palettes[] = {N_("Violet"), N_("Amber"), N_("Glacier"), N_("Day")};
static const char *const palette_ids[] = {"violet", "amber", "glacier", "day"};
static const char *const saver_ids[] = {"clock", "radar", "board"};
static const char *const night_auto_ids[] = {"off", "hours", "sun"};
static const char *const layout_ids[] = {"azerty", "qwerty", "qwertz"};
static const char *const position_ids[] = {"none", "approx", "exact"};

const char *meshcore_prefs_layout_name(meshcore_layout_t l) { return (unsigned int)l < 3 ? layouts[l] : "?"; }
const char *meshcore_prefs_theme_name(meshcore_theme_t t) { return (unsigned int)t < 2 ? _(themes[t]) : "?"; }
const char *meshcore_prefs_palette_name(meshcore_palette_t p)
{
    return (unsigned int)p < MESHCORE_PALETTE_COUNT ? _(palettes[p]) : "?";
}

/* 0.9.40: "AA:BB:CC:DD:EE:FF,type,name". */
static bool other(const char *v, meshcore_prefs_t *p, size_t k)
{
    const char *c1 = strchr(v, ','), *c2 = c1 != NULL ? strchr(c1 + 1, ',') : NULL;
    if (c2 == NULL || c1 - v != 17 || c2 - c1 != 2 || (c1[1] != '0' && c1[1] != '1'))
        return false;
    memset(&p->ble_others[k], 0, sizeof(p->ble_others[k]));
    memcpy(p->ble_others[k].address, v, 17);
    p->ble_others[k].type = (unsigned int)(c1[1] - '0');
    snprintf(p->ble_others[k].name, sizeof(p->ble_others[k].name), "%.31s", c2 + 1);
    return true;
}

void meshcore_prefs_ble_paired(meshcore_prefs_t *p, const char *address, unsigned int type, const char *name)
{
    if (p == NULL || address == NULL || address[0] == '\0')
        return;
    /* paired again: out of the others first, so that no other is pushed out */
    for (size_t k = 0; k < MESHCORE_PREFS_BLE_OTHERS; ++k)
        if (strcmp(p->ble_others[k].address, address) == 0) {
            for (size_t j = k; j + 1 < MESHCORE_PREFS_BLE_OTHERS; ++j)
                p->ble_others[j] = p->ble_others[j + 1];
            memset(&p->ble_others[MESHCORE_PREFS_BLE_OTHERS - 1], 0, sizeof(p->ble_others[0]));
            break;
        }
    if (strcmp(p->ble_address, address) != 0 && p->ble_address[0] != '\0') {
        /* the one used before goes first among the others */
        for (size_t k = MESHCORE_PREFS_BLE_OTHERS - 1; k > 0; --k)
            p->ble_others[k] = p->ble_others[k - 1];
        memset(&p->ble_others[0], 0, sizeof(p->ble_others[0]));
        snprintf(p->ble_others[0].address, sizeof(p->ble_others[0].address), "%s", p->ble_address);
        snprintf(p->ble_others[0].name, sizeof(p->ble_others[0].name), "%s", p->ble_name);
        p->ble_others[0].type = p->ble_type;
    }
    snprintf(p->ble_address, sizeof(p->ble_address), "%s", address);
    snprintf(p->ble_name, sizeof(p->ble_name), "%s", name != NULL ? name : "");
    p->ble_type = type;
    meshcore_prefs_sanitize(p); /* the new one out of the others, repeats packed */
}

void meshcore_prefs_ble_forget(meshcore_prefs_t *p)
{
    if (p == NULL)
        return;
    memset(p->ble_address, 0, sizeof(p->ble_address));
    memset(p->ble_name, 0, sizeof(p->ble_name));
    p->ble_type = 0;
    if (p->ble_others[0].address[0] != '\0') {
        snprintf(p->ble_address, sizeof(p->ble_address), "%s", p->ble_others[0].address);
        snprintf(p->ble_name, sizeof(p->ble_name), "%s", p->ble_others[0].name);
        p->ble_type = p->ble_others[0].type;
        for (size_t k = 0; k + 1 < MESHCORE_PREFS_BLE_OTHERS; ++k)
            p->ble_others[k] = p->ble_others[k + 1];
        memset(&p->ble_others[MESHCORE_PREFS_BLE_OTHERS - 1], 0, sizeof(p->ble_others[0]));
    }
    meshcore_prefs_sanitize(p);
}

bool meshcore_prefs_ble_choose(meshcore_prefs_t *p, size_t index)
{
    if (p == NULL || index >= MESHCORE_PREFS_BLE_OTHERS || p->ble_others[index].address[0] == '\0')
        return false;
    char address[sizeof(p->ble_address)], name[sizeof(p->ble_name)];
    unsigned int type = p->ble_type;
    memcpy(address, p->ble_address, sizeof(address));
    memcpy(name, p->ble_name, sizeof(name));
    snprintf(p->ble_address, sizeof(p->ble_address), "%s", p->ble_others[index].address);
    snprintf(p->ble_name, sizeof(p->ble_name), "%s", p->ble_others[index].name);
    p->ble_type = p->ble_others[index].type;
    memset(&p->ble_others[index], 0, sizeof(p->ble_others[index]));
    if (address[0] != '\0') {
        memcpy(p->ble_others[index].address, address, sizeof(address));
        memcpy(p->ble_others[index].name, name, sizeof(name));
        p->ble_others[index].type = type;
    }
    meshcore_prefs_sanitize(p);
    return true;
}

size_t meshcore_prefs_write(const meshcore_prefs_t *p, char *out, size_t size)
{
    if (p == NULL || out == NULL || size == 0)
        return 0;
    meshcore_prefs_t c = *p;
    meshcore_prefs_sanitize(&c);
    const meshcore_timezone_t *z = meshcore_prefs_timezone(c.timezone);
    int n = snprintf(out, size,
                     "theme=%s\npalette=%s\nsound=%d\nvolume=%u\ntouch_sound=%d\nkeyboard=%s\nlanguage=%s\nclock_24h=%d\n"
                     "timezone=%s\ntime_auto=%d\nbacklight=%u\nsleep=%u\nlock=%u\nbluetooth=%d\nupdate_check=%d\n"
                     "update_beta=%d\ndnd=%d\nadvert_every=%u\nadvert_position=%s\nnew_contact_alert=%d\nscreensaver=%d\n"
                     "screen_off=%u\ndnd_schedule=%d\ndnd_from=%u\ndnd_to=%u\ntimezone_auto=%d\nsetup_done=%d\n"
                     "radio_link=%s\ntext_large=%d\nble_address=%s\nble_type=%u\nble_name=%s\nanimations=%d\nsaver_style=%s\nnight_auto=%s\nnight_from=%u\nnight_to=%u\n",
                     theme_ids[c.theme], palette_ids[c.palette], c.sound, c.volume, c.touch_sound, layout_ids[c.layout], c.language,
                     c.clock_24h, z->id, c.time_auto, c.backlight, c.sleep_s, c.lock_s, c.bluetooth, c.update_check,
                     c.update_beta, c.dnd, c.advert_every_min, position_ids[c.advert_position],
                     c.new_contact_alert, c.screensaver, c.screen_off_s, c.dnd_schedule, c.dnd_from, c.dnd_to,
                     c.timezone_auto, c.setup_done, meshcore_radio_link_mode_name((meshcore_radio_link_mode_t)c.radio_link),
                     c.text_large, c.ble_address, c.ble_type, c.ble_name, c.animations, saver_ids[c.saver_style], night_auto_ids[c.night_auto], c.night_from, c.night_to);
    if (n < 0 || (size_t)n >= size) {
        out[0] = '\0';
        return 0;
    }
    for (size_t k = 0; k < MESHCORE_PREFS_BLE_OTHERS && c.ble_others[k].address[0] != '\0'; ++k) { /* 0.9.40 */
        int m = snprintf(out + n, size - (size_t)n, "ble_other%u=%s,%u,%s\n", (unsigned)(k + 1), c.ble_others[k].address,
                         c.ble_others[k].type, c.ble_others[k].name);
        if (m < 0 || (size_t)m >= size - (size_t)n) {
            out[0] = '\0';
            return 0;
        }
        n += m;
    }
    return (size_t)n;
}

static int pick(const char *value, const char *const *ids, int count)
{
    for (int i = 0; i < count; ++i)
        if (strcmp(value, ids[i]) == 0)
            return i;
    return -1;
}

/* "0"/"1" only. */
static bool flag(const char *value, bool *out)
{
    if (strcmp(value, "0") != 0 && strcmp(value, "1") != 0)
        return false;
    *out = value[0] == '1';
    return true;
}

static bool number(const char *value, unsigned int max, unsigned int *out)
{
    if (value[0] < '0' || value[0] > '9' || strlen(value) > 6)
        return false;
    char *end = NULL;
    unsigned long v = strtoul(value, &end, 10);
    if (*end != '\0' || v > max)
        return false;
    *out = (unsigned int)v;
    return true;
}

unsigned int meshcore_prefs_read(meshcore_prefs_t *p, const char *text)
{
    if (p == NULL || text == NULL)
        return 0;
    unsigned int taken = 0;
    bool saw_setup = false;
    while (*text != '\0') {
        const char *eol = strchr(text, '\n');
        size_t len = eol ? (size_t)(eol - text) : strlen(text);
        char line[128];
        if (len < sizeof(line)) {
            memcpy(line, text, len);
            line[len] = '\0';
            if (len > 0 && line[len - 1] == '\r')
                line[len - 1] = '\0';
            char *eq = line[0] != '#' ? strchr(line, '=') : NULL;
            if (eq != NULL) {
                *eq = '\0';
                const char *k = line, *v = eq + 1;
                int i;
                unsigned int u;
                meshcore_radio_link_mode_t link;
                bool b, ok = true;
                if (strcmp(k, "theme") == 0 && (i = pick(v, theme_ids, 2)) >= 0)
                    p->theme = (meshcore_theme_t)i;
                else if (strcmp(k, "palette") == 0 && (i = pick(v, palette_ids, MESHCORE_PALETTE_COUNT)) >= 0)
                    p->palette = (meshcore_palette_t)i;
                else if (strcmp(k, "saver_style") == 0 && (i = pick(v, saver_ids, MESHCORE_SAVER_STYLES)) >= 0)
                    p->saver_style = (meshcore_saver_style_t)i; /* 1.0.9 */
                else if (strcmp(k, "night_auto") == 0 && (i = pick(v, night_auto_ids, MESHCORE_NIGHT_AUTO_MODES)) >= 0)
                    p->night_auto = (meshcore_night_auto_t)i; /* 1.0.12 */
                else if (strcmp(k, "night_from") == 0 && number(v, 1439, &u))
                    p->night_from = u;
                else if (strcmp(k, "night_to") == 0 && number(v, 1439, &u))
                    p->night_to = u;
                else if (strcmp(k, "keyboard") == 0 && (i = pick(v, layout_ids, 3)) >= 0)
                    p->layout = (meshcore_layout_t)i;
                else if (strcmp(k, "language") == 0 && language_valid(v)) {
                    memset(p->language, 0, sizeof(p->language));
                    memcpy(p->language, v, strlen(v));
                }
                else if (strcmp(k, "sound") == 0 && flag(v, &b))
                    p->sound = b;
                else if (strcmp(k, "touch_sound") == 0 && flag(v, &b))
                    p->touch_sound = b;
                else if (strcmp(k, "clock_24h") == 0 && flag(v, &b))
                    p->clock_24h = b;
                else if (strcmp(k, "time_auto") == 0 && flag(v, &b))
                    p->time_auto = b;
                else if (strcmp(k, "bluetooth") == 0 && flag(v, &b))
                    p->bluetooth = b;
                else if (strcmp(k, "update_check") == 0 && flag(v, &b))
                    p->update_check = b;
                else if (strcmp(k, "update_beta") == 0 && flag(v, &b))
                    p->update_beta = b;
                else if (strcmp(k, "dnd") == 0 && flag(v, &b))
                    p->dnd = b;
                else if (strcmp(k, "new_contact_alert") == 0 && flag(v, &b))
                    p->new_contact_alert = b;
                else if (strcmp(k, "screensaver") == 0 && flag(v, &b))
                    p->screensaver = b;
                else if (strcmp(k, "dnd_schedule") == 0 && flag(v, &b))
                    p->dnd_schedule = b;
                else if (strcmp(k, "timezone_auto") == 0 && flag(v, &b))
                    p->timezone_auto = b;
                else if (strcmp(k, "text_large") == 0 && flag(v, &b))
                    p->text_large = b;
                else if (strcmp(k, "animations") == 0 && flag(v, &b))
                    p->animations = b;
                else if (strcmp(k, "radio_link") == 0 && meshcore_radio_link_mode_parse(v, &link))
                    p->radio_link = (unsigned int)link;
                else if (strcmp(k, "ble_address") == 0 && strlen(v) < sizeof(p->ble_address))
                    snprintf(p->ble_address, sizeof(p->ble_address), "%s", v);
                else if (strcmp(k, "ble_name") == 0)
                    snprintf(p->ble_name, sizeof(p->ble_name), "%.31s", v);
                else if (strcmp(k, "ble_type") == 0 && number(v, 1, &u))
                    p->ble_type = u;
                else if (strncmp(k, "ble_other", 9) == 0 && k[9] >= '1' && k[9] < '1' + (int)MESHCORE_PREFS_BLE_OTHERS &&
                         k[10] == '\0' && other(v, p, (size_t)(k[9] - '1')))
                    ; /* 0.9.40 */
                else if (strcmp(k, "setup_done") == 0 && flag(v, &b)) {
                    p->setup_done = b;
                    saw_setup = true;
                }
                else if (strcmp(k, "dnd_from") == 0 && number(v, 1439, &u))
                    p->dnd_from = u;
                else if (strcmp(k, "dnd_to") == 0 && number(v, 1439, &u))
                    p->dnd_to = u;
                else if (strcmp(k, "screen_off") == 0 && number(v, 3600, &u))
                    p->screen_off_s = u;
                else if (strcmp(k, "advert_every") == 0 && number(v, 1440, &u))
                    p->advert_every_min = meshcore_prefs_advert_step(u, 0);
                else if (strcmp(k, "advert_position") == 0 && (i = pick(v, position_ids, 3)) >= 0)
                    p->advert_position = (meshcore_advert_position_t)i;
                else if (strcmp(k, "volume") == 0 && number(v, 100, &u))
                    p->volume = u;
                else if (strcmp(k, "backlight") == 0 && number(v, 100, &u))
                    p->backlight = u;
                else if (strcmp(k, "sleep") == 0 && number(v, 3600, &u))
                    p->sleep_s = u;
                else if (strcmp(k, "lock") == 0 && number(v, 3600, &u))
                    p->lock_s = u;
                else if (strcmp(k, "timezone") == 0) {
                    ok = false;
                    for (size_t z = 0; z < sizeof(zones) / sizeof(zones[0]); ++z)
                        if (strcmp(v, zones[z].id) == 0) {
                            p->timezone = (unsigned int)z;
                            ok = true;
                        }
                } else
                    ok = false;
                if (ok)
                    ++taken;
            }
        }
        text += len;
        if (*text == '\n')
            ++text;
    }
    if (taken > 0 && !saw_setup) /* settings from before 0.9.21: set up already */
        p->setup_done = true;
    meshcore_prefs_sanitize(p);
    return taken;
}
