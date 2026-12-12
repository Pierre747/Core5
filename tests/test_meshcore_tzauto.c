/* Time zone from the position (0.9.8): towns on both sides of the borders
 * the outlines follow, the overseas zones, and nothing elsewhere. */
#include "app/meshcore_prefs.h"
#include "app/meshcore_tzauto.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x)                                                                                                  \
    do {                                                                                                          \
        if (!(x)) {                                                                                               \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x);                                 \
            ++failures;                                                                                           \
        }                                                                                                         \
    } while (0)

static const char *zone_at(double lat, double lon)
{
    int z = meshcore_tzauto_zone(lat, lon);
    return z < 0 ? "" : meshcore_prefs_timezone((size_t)z)->id;
}

typedef struct {
    const char *town;
    double lat, lon;
    const char *zone;
} place_t;

int main(void)
{
    static const place_t places[] = {
        /* France: home first, the coasts near the British outline, Corsica. */
        {"Marmande", 44.4985, 0.1660, "Europe/Paris"},
        {"Brest", 48.3904, -4.4861, "Europe/Paris"},
        {"Perros-Guirec", 48.8150, -3.4430, "Europe/Paris"},
        {"Cap de la Hague", 49.7240, -1.9400, "Europe/Paris"},
        {"Cherbourg", 49.6337, -1.6222, "Europe/Paris"},
        {"Le Havre", 49.4944, 0.1079, "Europe/Paris"},
        {"Dieppe", 49.9229, 1.0775, "Europe/Paris"},
        {"Le Tréport", 50.0600, 1.3700, "Europe/Paris"},
        {"Berck", 50.4000, 1.5600, "Europe/Paris"},
        {"Boulogne-sur-Mer", 50.7264, 1.6147, "Europe/Paris"},
        {"Cap Gris-Nez", 50.8700, 1.5800, "Europe/Paris"},
        {"Calais", 50.9513, 1.8587, "Europe/Paris"},
        {"Dunkerque", 51.0343, 2.3768, "Europe/Paris"},
        {"Ajaccio", 41.9192, 8.7386, "Europe/Paris"},
        {"Strasbourg", 48.5734, 7.7521, "Europe/Paris"},
        {"Perpignan", 42.6887, 2.8948, "Europe/Paris"},
        /* The rest of the continent on Paris time. */
        {"Bruxelles", 50.8503, 4.3517, "Europe/Paris"},
        {"Ostende", 51.2300, 2.9200, "Europe/Paris"},
        {"Amsterdam", 52.3676, 4.9041, "Europe/Paris"},
        {"Berlin", 52.5200, 13.4050, "Europe/Paris"},
        {"Madrid", 40.4168, -3.7038, "Europe/Paris"},
        {"Saint-Jacques-de-Compostelle", 42.8782, -8.5448, "Europe/Paris"},
        {"Vigo", 42.2406, -8.7207, "Europe/Paris"},
        {"Badajoz", 38.8794, -6.9707, "Europe/Paris"},
        {"Huelva", 37.2614, -6.9447, "Europe/Paris"},
        {"Almería", 36.8381, -2.4597, "Europe/Paris"},
        {"Palma", 39.5696, 2.6502, "Europe/Paris"},
        {"Rome", 41.9028, 12.4964, "Europe/Paris"},
        {"Palerme", 38.1157, 13.3615, "Europe/Paris"},
        {"Otrante", 40.1460, 18.4910, "Europe/Paris"},
        {"La Valette", 35.8989, 14.5146, "Europe/Paris"},
        {"Copenhague", 55.6761, 12.5683, "Europe/Paris"},
        {"Oslo", 59.9139, 10.7522, "Europe/Paris"},
        {"Bergen", 60.3913, 5.3221, "Europe/Paris"},
        {"Tromsø", 69.6492, 18.9553, "Europe/Paris"},
        {"Kirkenes", 69.7271, 30.0450, "Europe/Paris"},
        {"Stockholm", 59.3293, 18.0686, "Europe/Paris"},
        {"Luleå", 65.5848, 22.1547, "Europe/Paris"},
        {"Kalix", 65.8550, 23.1430, "Europe/Paris"},
        {"Karasjok", 69.4719, 25.5112, "Europe/Paris"},
        {"Gdańsk", 54.3520, 18.6466, "Europe/Paris"},
        {"Białystok", 53.1325, 23.1688, "Europe/Paris"},
        {"Varsovie", 52.2297, 21.0122, "Europe/Paris"},
        {"Vienne", 48.2082, 16.3738, "Europe/Paris"},
        {"Budapest", 47.4979, 19.0402, "Europe/Paris"},
        {"Debrecen", 47.5316, 21.6273, "Europe/Paris"},
        {"Belgrade", 44.7866, 20.4489, "Europe/Paris"},
        {"Niš", 43.3209, 21.8958, "Europe/Paris"},
        {"Skopje", 41.9981, 21.4254, "Europe/Paris"},
        {"Tirana", 41.3275, 19.8187, "Europe/Paris"},
        {"Zagreb", 45.8150, 15.9819, "Europe/Paris"},
        /* British Isles. */
        {"Londres", 51.5074, -0.1278, "Europe/London"},
        {"Douvres", 51.1279, 1.3134, "Europe/London"},
        {"Dungeness", 50.9130, 0.9770, "Europe/London"},
        {"Hastings", 50.8543, 0.5735, "Europe/London"},
        {"Brighton", 50.8225, -0.1372, "Europe/London"},
        {"Isle of Wight (sud)", 50.5800, -1.2900, "Europe/London"},
        {"Portland Bill", 50.5130, -2.4570, "Europe/London"},
        {"Lizard Point", 49.9590, -5.2060, "Europe/London"},
        {"Penzance", 50.1188, -5.5376, "Europe/London"},
        {"Lowestoft", 52.4811, 1.7500, "Europe/London"},
        {"Saint-Hélier (Jersey)", 49.1860, -2.1060, "Europe/London"},
        {"Saint-Pierre-Port (Guernesey)", 49.4550, -2.5360, "Europe/London"},
        {"Édimbourg", 55.9533, -3.1883, "Europe/London"},
        {"Lerwick (Shetland)", 60.1546, -1.1494, "Europe/London"},
        {"Dublin", 53.3498, -6.2603, "Europe/London"},
        {"Galway", 53.2707, -9.0568, "Europe/London"},
        {"Belfast", 54.5973, -5.9301, "Europe/London"},
        /* Portugal, Madeira, the Canaries. */
        {"Lisbonne", 38.7223, -9.1393, "Europe/Lisbon"},
        {"Porto", 41.1579, -8.6291, "Europe/Lisbon"},
        {"Bragança", 41.8061, -6.7567, "Europe/Lisbon"},
        {"Elvas", 38.8810, -7.1630, "Europe/Lisbon"},
        {"Faro", 37.0194, -7.9304, "Europe/Lisbon"},
        {"Vila Real de Santo António", 37.1946, -7.4167, "Europe/Lisbon"},
        {"Funchal", 32.6669, -16.9241, "Europe/Lisbon"},
        {"Las Palmas", 28.1235, -15.4363, "Europe/Lisbon"},
        {"Santa Cruz de Tenerife", 28.4636, -16.2518, "Europe/Lisbon"},
        /* Overseas and North America. */
        {"Fort-de-France", 14.6161, -61.0588, "America/Martinique"},
        {"Pointe-à-Pitre", 16.2411, -61.5331, "America/Martinique"},
        {"Cayenne", 4.9224, -52.3135, "America/Cayenne"},
        {"Saint-Denis (Réunion)", -20.8823, 55.4504, "Indian/Reunion"},
        {"Nouméa", -22.2758, 166.4580, "Pacific/Noumea"},
        {"Papeete", -17.5516, -149.5585, "Pacific/Tahiti"},
        {"Montréal", 45.5017, -73.5673, "America/Toronto"},
        {"New York", 40.7128, -74.0060, "America/Toronto"},
        {"Miami", 25.7617, -80.1918, "America/Toronto"},
        /* Nothing: other zones, the open ocean, bad input. */
        {"Helsinki", 60.1699, 24.9384, ""},
        {"Inari", 68.9060, 27.0280, ""},
        {"Rovaniemi", 66.5039, 25.7294, ""},
        {"Mariehamn (Åland)", 60.0973, 19.9348, ""},
        {"Tallinn", 59.4370, 24.7536, ""},
        {"Vilnius", 54.6872, 25.2797, ""},
        {"Kaliningrad", 54.7104, 20.4522, ""},
        {"Lviv", 49.8397, 24.0297, ""},
        {"Bucarest", 44.4268, 26.1025, ""},
        {"Timișoara", 45.7489, 21.2087, ""},
        {"Sofia", 42.6977, 23.3219, ""},
        {"Athènes", 37.9838, 23.7275, ""},
        {"Thessalonique", 40.6401, 22.9444, ""},
        {"Tunis", 36.8065, 10.1815, ""},
        {"Alger", 36.7538, 3.0588, ""},
        {"Tanger", 35.7595, -5.8340, ""},
        {"Reykjavik", 64.1466, -21.9426, ""},
        {"Açores (Ponta Delgada)", 37.7412, -25.6756, ""},
        {"Chicago", 41.8781, -87.6298, ""},
        {"Halifax", 44.6488, -63.5752, ""},
        {"Moscou", 55.7558, 37.6173, ""},
        {"Tokyo", 35.6762, 139.6503, ""},
        {"Atlantique nord", 45.0, -30.0, ""},
    };
    for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); ++i) {
        const char *got = zone_at(places[i].lat, places[i].lon);
        if (strcmp(got, places[i].zone) != 0) {
            fprintf(stderr, "%s (%.4f, %.4f): %s, expected %s\n", places[i].town, places[i].lat, places[i].lon,
                    got[0] ? got : "(none)", places[i].zone[0] ? places[i].zone : "(none)");
            ++failures;
        }
    }
    CHECK(meshcore_tzauto_zone(NAN, 0.0) == -1 && meshcore_tzauto_zone(0.0, INFINITY) == -1);
    CHECK(meshcore_tzauto_zone(91.0, 0.0) == -1 && meshcore_tzauto_zone(0.0, -181.0) == -1);
    CHECK(strcmp(zone_at(0.0, 0.0), "") == 0); /* never UTC by itself */
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    puts("tzauto: France and its coasts, Europe, British Isles, Portugal, overseas, nothing elsewhere passed");
    return EXIT_SUCCESS;
}
