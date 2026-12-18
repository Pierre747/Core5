#ifndef MESHCORE_BACKUP_H
#define MESHCORE_BACKUP_H
/* Backups of Options > Système > Sauvegardes: the settings of CORE5 in a
 * text file of the microSD (core5/backup/core5-sauvegarde-<n>.txt):
 * [prefs] device preferences (meshcore_prefs), [map] map settings and the
 * fixed position, [mesh] the auto-add setting of the radio, [names] the
 * names given by the user to nodes (0.9.44: "name=<key prefix> <name>"),
 * [replies] the quick replies once changed (0.9.44: "reply=<text>").
 *
 * Never in a backup: API keys, Wi-Fi passwords, channel keys, the node's
 * private key. Restoring reads only what it knows and checks every value;
 * the rest keeps its current setting. No LVGL. */
#include "meshcore_map_config.h"
#include "meshcore_model.h"
#include "meshcore_prefs.h"
#include "meshcore_quick_replies.h"
#include <stdbool.h>
#include <stddef.h>

/* Bytes of a backup file: the settings, then every name given (0.9.44). */
#define MESHCORE_BACKUP_MAX (4096 + MESHCORE_MODEL_MAX_ALIASES * 48 + MESHCORE_QUICK_REPLIES_MAX * 130)

typedef struct {
    meshcore_prefs_t prefs;
    meshcore_map_config_t map;
    meshcore_autoadd_t autoadd;
    bool has_autoadd;
    /* 0.9.44: present in the file (even empty) replaces the names given. */
    bool has_names;
    size_t name_count;
    meshcore_alias_t names[MESHCORE_MODEL_MAX_ALIASES];
    /* 0.9.44: present in the file replaces the quick replies. */
    bool has_replies;
    size_t reply_count;
    char replies[MESHCORE_QUICK_REPLIES_MAX][MESHCORE_QUICK_REPLY_BYTES + 1U];
} meshcore_backup_t;

/* The text of a backup; its length, 0 when it does not fit. */
size_t meshcore_backup_compose(const meshcore_backup_t *backup, char *out, size_t size);
/* Reads a backup over *backup (kept for what is missing). False when the
 * text is not a CORE5 backup. sections: how many sections were read. */
bool meshcore_backup_parse(const char *text, meshcore_backup_t *backup, unsigned int *sections);
/* Next free name in dir: "<dir>/core5-sauvegarde-001.txt"..., false when
 * 999 are taken. latest: the highest existing one, false when none. */
bool meshcore_backup_next_path(const char *dir, char *out, size_t size);
bool meshcore_backup_latest_path(const char *dir, char *out, size_t size);
#endif
