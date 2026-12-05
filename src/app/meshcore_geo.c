#include "meshcore_geo.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define GEO_PI 3.14159265358979323846
#define EARTH_CIRCUMFERENCE 40075016.686 /* metres, equator, WGS84 */

double meshcore_geo_world_size(unsigned int zoom)
{
    return MESHCORE_GEO_TILE_SIZE * ldexp(1.0, (int)zoom);
}

bool meshcore_geo_valid(meshcore_geo_point_t p)
{
    return isfinite(p.latitude) && isfinite(p.longitude) && p.latitude >= -90.0 && p.latitude <= 90.0 &&
           p.longitude >= -180.0 && p.longitude <= 180.0;
}

bool meshcore_geo_to_pixel(meshcore_geo_point_t p, unsigned int zoom, double *x, double *y)
{
    if (!meshcore_geo_valid(p) || x == NULL || y == NULL)
        return false;
    double lat = p.latitude;
    if (lat > MESHCORE_GEO_MAX_LATITUDE)
        lat = MESHCORE_GEO_MAX_LATITUDE;
    if (lat < -MESHCORE_GEO_MAX_LATITUDE)
        lat = -MESHCORE_GEO_MAX_LATITUDE;
    double size = meshcore_geo_world_size(zoom), s = sin(lat * GEO_PI / 180.0);
    *x = (p.longitude + 180.0) / 360.0 * size;
    *y = (0.5 - log((1.0 + s) / (1.0 - s)) / (4.0 * GEO_PI)) * size;
    return true;
}

meshcore_geo_point_t meshcore_geo_from_pixel(double x, double y, unsigned int zoom)
{
    double size = meshcore_geo_world_size(zoom);
    x = fmod(x, size);
    if (x < 0)
        x += size;
    if (y < 0)
        y = 0;
    if (y > size)
        y = size;
    meshcore_geo_point_t p;
    p.longitude = x / size * 360.0 - 180.0;
    p.latitude = atan(sinh(GEO_PI * (1.0 - 2.0 * y / size))) * 180.0 / GEO_PI;
    return p;
}

double meshcore_geo_metres_per_pixel(double latitude, unsigned int zoom)
{
    return EARTH_CIRCUMFERENCE * cos(latitude * GEO_PI / 180.0) / meshcore_geo_world_size(zoom);
}

meshcore_geo_point_t meshcore_geo_capital(const char *language, const char **name)
{
    static const struct {
        const char *code, *city;
        double latitude, longitude;
    } capitals[] = {
        {"fr", "Paris", 48.8566, 2.3522},      {"en", "London", 51.5072, -0.1276},
        {"de", "Berlin", 52.5200, 13.4050},    {"es", "Madrid", 40.4168, -3.7038},
        {"it", "Roma", 41.9028, 12.4964},      {"pt", "Lisboa", 38.7223, -9.1393},
        {"nl", "Amsterdam", 52.3676, 4.9041},  {"pl", "Warszawa", 52.2297, 21.0122},
        {"cs", "Praha", 50.0755, 14.4378},     {"sv", "Stockholm", 59.3293, 18.0686},
        {"da", "København", 55.6761, 12.5683}, {"fi", "Helsinki", 60.1699, 24.9384},
        {"no", "Oslo", 59.9139, 10.7522},      {"nb", "Oslo", 59.9139, 10.7522},
        {"el", "Athína", 37.9838, 23.7275},    {"hu", "Budapest", 47.4979, 19.0402},
        {"ro", "București", 44.4268, 26.1025}, {"uk", "Kyiv", 50.4501, 30.5234},
        {"ja", "Tōkyō", 35.6762, 139.6503},
    };
    size_t chosen = 0; /* Paris */
    for (size_t i = 0; language != NULL && i < sizeof(capitals) / sizeof(capitals[0]); ++i)
        if (strncmp(language, capitals[i].code, 2) == 0 && (language[2] == '\0' || language[2] == '-' ||
                                                           language[2] == '_'))
            chosen = i;
    if (name != NULL)
        *name = capitals[chosen].city;
    meshcore_geo_point_t p = {capitals[chosen].latitude, capitals[chosen].longitude};
    return p;
}

void meshcore_geo_format(meshcore_geo_point_t p, char out[MESHCORE_GEO_TEXT_SIZE])
{
    if (!meshcore_geo_valid(p)) {
        snprintf(out, MESHCORE_GEO_TEXT_SIZE, "—");
        return;
    }
    snprintf(out, MESHCORE_GEO_TEXT_SIZE, "%.4f %c  %.4f %c", fabs(p.latitude), p.latitude < 0 ? 'S' : 'N',
             fabs(p.longitude), p.longitude < 0 ? 'W' : 'E');
}
