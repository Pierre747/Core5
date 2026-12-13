#ifndef MESHCORE_TZAUTO_H
#define MESHCORE_TZAUTO_H
/* Time zone from a position (0.9.8), among the zones of Options
 * (meshcore_prefs_timezone). Offline: a few coarse outlines, no database.
 *
 * Covered: Western and Central Europe on Paris time (France, Belgium,
 * Netherlands, Luxembourg, Germany, Switzerland, Austria, Italy, Spain,
 * Denmark, Norway, Sweden, Poland, Czechia, Slovakia, Hungary, Slovenia,
 * Croatia, Bosnia, Serbia, Montenegro, North Macedonia, Albania, Malta),
 * the United Kingdom and Ireland, Portugal with Madeira and the Canary
 * Islands, the east of North America, the French Antilles, French Guiana,
 * Réunion, New Caledonia and French Polynesia. Anywhere else (and near a
 * border, where the outlines are rough): no answer, the zone chosen stays.
 * Never UTC: that one is only chosen by hand. Plain C, no allocation. */
#include <stdbool.h>

/* Index in meshcore_prefs_timezone(), or -1 when the position is outside
 * every outline or not a valid latitude / longitude. */
int meshcore_tzauto_zone(double latitude, double longitude);

#endif
