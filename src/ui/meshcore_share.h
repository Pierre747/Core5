#ifndef MESHCORE_SHARE_H
#define MESHCORE_SHARE_H
/* Sharing card: a QR code of a meshcore:// link (contact or channel, see
 * app/meshcore_channel.h), read by the MeshCore app, with a title, a line of
 * detail (name, key...) and a hint. Shown over its parent on a dark scrim;
 * touching the scrim or FERMER hides it. Dark modules on a light ground,
 * with the quiet zone, so that every phone camera reads it. */
#include "lvgl/lvgl.h"
#include <stdbool.h>

/* Hidden at start; the handle is the scrim, deleted with the parent. */
lv_obj_t *meshcore_share_create(lv_obj_t *parent, bool compact);
/* False (and hidden) when the link cannot be encoded. */
bool meshcore_share_show(lv_obj_t *share, const char *title, const char *url, const char *detail, const char *hint);
void meshcore_share_hide(lv_obj_t *share);
bool meshcore_share_shown(lv_obj_t *share);
/* Link shown, "" when hidden. */
const char *meshcore_share_url(lv_obj_t *share);
#endif
