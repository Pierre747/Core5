/* CORE5 map probe: checks one real tile of CARTO or Geoapify with your own
 * key, step by step, through the same code as the simulator (OpenSSL
 * transport, HTTP parsing, PNG decoder, RAM cache, tile reader).
 *
 *   ./bin/core5_map_probe carto            (CARTO Dark Matter)
 *   ./bin/core5_map_probe geoapify         (Geoapify Dark Matter violet)
 *   ./bin/core5_map_probe geoapify dark-matter --save
 *
 * The key is typed at a hidden prompt (or piped on stdin), never given on
 * the command line: it stays out of the shell history, of the process
 * list and of everything this tool prints. --save writes the tile (an
 * image, no key in it) to /tmp/core5-probe-<provider>.png. Exit code 0
 * when every step passed. */
#define _POSIX_C_SOURCE 200809L
#include "app/meshcore_basemap.h"
#include "app/meshcore_geo.h"
#include "app/meshcore_http.h"
#include "app/meshcore_keys.h"
#include "app/meshcore_png.h"
#include "app/meshcore_tile_memory.h"
#include "app/meshcore_tiles.h"
#include "app/meshcore_trace.h"
#include "platform/posix/meshcore_http_openssl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static uint8_t body[MESHCORE_TILE_FILE_MAX], other[MESHCORE_TILE_FILE_MAX];
static uint8_t work[MESHCORE_PNG_WORK_SIZE(256, 256)];
static uint16_t pixels[MESHCORE_TILE_PIXELS];

static bool never(void *user)
{
    (void)user;
    return false;
}

/* Hidden prompt on the terminal, else one line of stdin. */
static bool read_key(const char *provider, char *key, size_t size)
{
    FILE *in = stdin;
    bool tty = isatty(STDIN_FILENO);
    struct termios old, quiet;
    if (tty) {
        fprintf(stderr, "Clé API %s (saisie masquée, Entrée pour valider) : ", provider);
        fflush(stderr);
        tcgetattr(STDIN_FILENO, &old);
        quiet = old;
        quiet.c_lflag &= (tcflag_t)~ECHO;
        tcsetattr(STDIN_FILENO, TCSANOW, &quiet);
    }
    bool ok = fgets(key, (int)size, in) != NULL;
    if (tty) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old);
        fputc('\n', stderr);
    }
    if (!ok)
        return false;
    size_t n = strlen(key);
    while (n > 0 && (key[n - 1] == '\n' || key[n - 1] == '\r' || key[n - 1] == ' '))
        key[--n] = '\0';
    size_t start = 0;
    while (key[start] == ' ')
        ++start;
    memmove(key, key + start, n - start + 1);
    return key[0] != '\0';
}

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
}

static const char *outcome(meshcore_http_outcome_t o)
{
    switch (o) {
    case MESHCORE_HTTP_DONE:
        return "réponse reçue";
    case MESHCORE_HTTP_ERR_DNS:
        return "nom introuvable (DNS)";
    case MESHCORE_HTTP_ERR_CONNECT:
        return "connexion impossible";
    case MESHCORE_HTTP_ERR_TLS:
        return "TLS : certificat refusé ou poignée de main ratée";
    case MESHCORE_HTTP_ERR_TIMEOUT:
        return "délai dépassé";
    case MESHCORE_HTTP_ERR_PROTOCOL:
        return "réponse HTTP invalide ou tronquée";
    case MESHCORE_HTTP_ERR_TOO_LARGE:
        return "réponse trop grande";
    case MESHCORE_HTTP_ERR_CANCELLED:
        return "annulée";
    default:
        return "échec";
    }
}

static unsigned int colours(const uint16_t *p, uint32_t *average)
{
    static uint8_t seen[65536 / 8];
    memset(seen, 0, sizeof(seen));
    unsigned int n = 0;
    unsigned long r = 0, g = 0, b = 0;
    for (size_t i = 0; i < MESHCORE_TILE_PIXELS; ++i) {
        uint16_t c = p[i];
        if (!(seen[c / 8] & (1U << (c % 8)))) {
            seen[c / 8] |= (uint8_t)(1U << (c % 8));
            ++n;
        }
        r += (c >> 11) << 3;
        g += ((c >> 5) & 63) << 2;
        b += (c & 31) << 3;
    }
    *average = (uint32_t)((r / MESHCORE_TILE_PIXELS) << 16 | (g / MESHCORE_TILE_PIXELS) << 8 | (b / MESHCORE_TILE_PIXELS));
    return n;
}

int main(int argc, char **argv)
{
    if (argc < 2 || (strcmp(argv[1], "carto") != 0 && strcmp(argv[1], "geoapify") != 0)) {
        fprintf(stderr, "Usage : %s carto|geoapify [style] [--save] [--debug]\n"
                        "  CARTO : style dark_all (CARTO Dark Matter)\n"
                        "  Geoapify : dark-matter-purple-roads (violet, défaut), dark-matter, dark-matter-dark-grey\n"
                        "La clé est demandée sans écho (ou lue sur l’entrée standard), jamais affichée.\n",
                argv[0]);
        return 2;
    }
    bool carto = strcmp(argv[1], "carto") == 0, save = false;
    const char *style = carto ? "dark_all" : "dark-matter-purple-roads";
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--save") == 0)
            save = true;
        else if (strcmp(argv[i], "--debug") == 0)
            meshcore_trace_set(true);
        else
            style = argv[i];
    }
    char id[64];
    snprintf(id, sizeof(id), "%s/%s", argv[1], style);
    meshcore_basemap_list_t list;
    meshcore_basemap_scan(NULL, &list);
    const meshcore_basemap_t *found = meshcore_basemap_find(&list, id);
    if (found == NULL) {
        fprintf(stderr, "Fond inconnu de CORE5 : %s\n", id);
        return 2;
    }
    meshcore_basemap_t base = *found;
    meshcore_http_transport_t transport;
    if (!meshcore_http_openssl_transport(&transport)) {
        fprintf(stderr, "Transport HTTPS (OpenSSL) indisponible\n");
        return 1;
    }
    char key[MESHCORE_KEY_MAX + 16];
    if (!read_key(carto ? "CARTO" : "Geoapify", key, sizeof(key))) {
        fprintf(stderr, "Aucune clé saisie.\n");
        return 2;
    }

    /* Paris, zoom 12: the default view of CORE5 without GPS. */
    unsigned int z = 12;
    double px, py;
    meshcore_geo_to_pixel((meshcore_geo_point_t){48.8566, 2.3522}, z, &px, &py);
    uint32_t x = (uint32_t)(px / 256), y = (uint32_t)(py / 256);
    printf("CORE5 — diagnostic cartographique (la clé n’est jamais affichée)\n");
    printf("Fond : %s (%s), tuile %u/%lu/%lu (Paris, vue par défaut sans GPS)\n", base.name, base.id, z,
           (unsigned long)x, (unsigned long)y);
    int failures = 0;

    /* 1. Request with the key. */
    meshcore_http_request_t rq;
    if (!meshcore_http_tile_request(&base, key, z, x, y, &rq)) {
        printf("1. URL : impossible à construire\n");
        meshcore_keys_wipe(key, sizeof(key));
        return 1;
    }
    printf("1. Requête : https://%s (chemin du style %s, clé en paramètre, masquée)\n", rq.host, base.style);
    meshcore_http_response_t r;
    memset(&r, 0, sizeof(r));
    r.body = body;
    r.capacity = sizeof(body);
    r.max_age = -1;
    double t0 = seconds();
    r.outcome = transport.get(transport.context, &rq, &r, never, NULL);
    double elapsed = seconds() - t0;
    meshcore_keys_wipe(&rq, sizeof(rq));
    char detail[64];
    meshcore_http_describe(&r, detail, sizeof(detail));
    printf("   %s : %s, type « %s », %zu o, %.2f s%s\n", outcome(r.outcome), detail,
           r.content_type[0] ? r.content_type : "?", r.size, elapsed, r.no_store ? ", no-store" : "");
    meshcore_http_verdict_t v = meshcore_http_verdict(&r);
    if (r.outcome != MESHCORE_HTTP_DONE) {
        printf("   → pas de réponse du serveur : vérifie l’accès Internet (DNS, pare-feu, proxy)%s\n",
               r.outcome == MESHCORE_HTTP_ERR_TLS ? ", et le magasin de certificats du système" : "");
        meshcore_keys_wipe(key, sizeof(key));
        return 1;
    }
    if (v != MESHCORE_HTTP_TILE) {
        printf("   → pas de tuile : %s\n",
               v == MESHCORE_HTTP_KEY_REFUSED      ? "clé refusée (401)"
               : v == MESHCORE_HTTP_KEY_RESTRICTED ? "accès restreint (403) : clé limitée à des sites web ?"
               : v == MESHCORE_HTTP_QUOTA          ? "quota atteint (429)"
               : v == MESHCORE_HTTP_RETRY_LATER    ? "service indisponible pour l’instant"
               : v == MESHCORE_HTTP_NO_TILE        ? "le fournisseur n’a pas cette tuile"
                                                   : "échec réseau");
        meshcore_keys_wipe(key, sizeof(key));
        return 1;
    }

    /* 2. Content. */
    char what[64];
    meshcore_trace_describe_image(r.body, r.size, what, sizeof(what));
    bool png = meshcore_png_is_png(r.body, r.size);
    printf("2. Contenu : %s%s\n", what, png ? "" : "  ← CORE5 attend un PNG");
    failures += !png;

    /* 3. Decoding (the decoder of the firmware). */
    bool decoded = meshcore_tiles_decode_any(r.body, r.size, pixels, work, sizeof(work), NULL);
    if (decoded) {
        uint32_t average = 0;
        unsigned int n = colours(pixels, &average);
        printf("3. Décodage : réussi, 256×256, %u couleurs, teinte moyenne #%06lX%s\n", n, (unsigned long)average,
               n < 2 ? "  ← tuile uniforme (vide ?)" : "");
    } else {
        int code = meshcore_png_decode_rgb565(r.body, r.size, 256, 256, pixels, work, sizeof(work), MESHCORE_TILE_GROUND);
        printf("3. Décodage : ÉCHEC (code %d du décodeur PNG)\n", code);
        ++failures;
    }

    /* 4. CARTO only: is the key taken into account (not its watermark tile)? */
    if (carto) {
        meshcore_http_request_t plain;
        meshcore_http_response_t s;
        memset(&s, 0, sizeof(s));
        s.body = other;
        s.capacity = sizeof(other);
        s.max_age = -1;
        if (meshcore_http_tile_request(&base, NULL, z, x, y, &plain))
            s.outcome = transport.get(transport.context, &plain, &s, never, NULL);
        bool same = s.outcome == MESHCORE_HTTP_DONE && s.status == 200 && s.size == r.size &&
                    memcmp(s.body, r.body, r.size) == 0;
        printf("4. Même tuile sans clé : %s\n",
               s.outcome != MESHCORE_HTTP_DONE ? "pas de réponse (contrôle impossible)"
               : same ? "IDENTIQUE → CARTO ignore la clé (tuile « API KEY REQUIRED »)"
                      : "différente → la clé est bien prise en compte");
        failures += same;
    }

    /* 5. CORE5 chain: RAM cache, tile reader, ready for the renderer. */
    static meshcore_tile_memory_t memory;
    meshcore_tile_memory_init(&memory, 0);
    bool kept = meshcore_tile_memory_put(&memory, base.id, z, x, y, r.body, r.size);
    meshcore_tiles_t *tiles = meshcore_tiles_create(2, false);
    bool ready = false;
    if (tiles != NULL) {
        meshcore_tiles_set_basemap(tiles, &base);
        meshcore_tiles_set_memory(tiles, &memory);
        meshcore_tile_info_t info;
        for (int round = 0; round < 3 && !ready; ++round) {
            meshcore_tiles_begin_frame(tiles);
            ready = meshcore_tiles_get(tiles, z, x, y, &info) != NULL;
            meshcore_tiles_end_frame(tiles);
            while (meshcore_tiles_work(tiles)) {
            }
            meshcore_tiles_poll(tiles);
        }
        meshcore_tiles_destroy(tiles);
    }
    printf("5. Chaîne CORE5 (mémoire vive, lecteur de tuiles, sans microSD) : %s\n",
           kept && ready ? "tuile prête pour l’affichage" : "ÉCHEC");
    failures += !(kept && ready);
    meshcore_tile_memory_deinit(&memory);

    if (save) {
        char path[96];
        snprintf(path, sizeof(path), "/tmp/core5-probe-%s.png", argv[1]);
        FILE *f = fopen(path, "wb");
        if (f != NULL && fwrite(r.body, 1, r.size, f) == r.size)
            printf("Tuile enregistrée : %s (image seule, sans clé)\n", path);
        if (f != NULL)
            fclose(f);
    }
    meshcore_keys_wipe(key, sizeof(key));
    printf("Résultat : %s\n", failures == 0 ? "OK, ce fond doit s’afficher dans CORE5" : "PROBLÈME (voir ci-dessus)");
    return failures == 0 ? 0 : 1;
}
