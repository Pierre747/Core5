#ifndef MESHCORE_OPTIONS_ICONS_H
#define MESHCORE_OPTIONS_ICONS_H
/* Icons of Options, drawn as strokes like the navigation icons
 * (meshcore_chrome.c), at any size. The first three are the former
 * families' (screen and padlock, gear, circular arrow); since 0.7.0 one per
 * category tile and one per quick setting. */
#include "lvgl/lvgl.h"

typedef enum {
    MESHCORE_OPTIONS_ICON_DISPLAY = 0,
    MESHCORE_OPTIONS_ICON_SYSTEM,
    MESHCORE_OPTIONS_ICON_UPDATE,
    MESHCORE_OPTIONS_ICON_USER,      /* Profil et annonces */
    MESHCORE_OPTIONS_ICON_TOWER,     /* Radio LoRa */
    MESHCORE_OPTIONS_ICON_USERS,     /* Contacts */
    MESHCORE_OPTIONS_ICON_BELL,      /* Notifications */
    MESHCORE_OPTIONS_ICON_PIN,       /* Position et carte, GPS */
    MESHCORE_OPTIONS_ICON_WIFI,      /* Wi-Fi */
    MESHCORE_OPTIONS_ICON_CLOCK,     /* Date et heure */
    MESHCORE_OPTIONS_ICON_CARD,      /* Stockage et sauvegardes */
    MESHCORE_OPTIONS_ICON_SUN,       /* Écran et verrouillage */
    MESHCORE_OPTIONS_ICON_KEYBOARD,  /* Clavier et langue */
    MESHCORE_OPTIONS_ICON_PULSE,     /* Diagnostic */
    MESHCORE_OPTIONS_ICON_MOON,      /* Vision nocturne */
    MESHCORE_OPTIONS_ICON_BELL_OFF,  /* Ne pas déranger */
    MESHCORE_OPTIONS_ICON_CLOUD_OFF, /* Hors ligne */
    MESHCORE_OPTIONS_ICON_BLUETOOTH, /* 0.9.40: the companion over Bluetooth (top bar) */
    MESHCORE_OPTIONS_ICON_COUNT
} meshcore_options_icon_t;

/* Draws icon centred on (cx, cy) in a square of size px (designed on a 40
 * grid), strokes of width px. Nothing for an unknown icon. */
void meshcore_options_icon_draw(lv_layer_t *layer, meshcore_options_icon_t icon, int32_t cx, int32_t cy, int32_t size,
                                int32_t width, uint32_t colour);
#endif
