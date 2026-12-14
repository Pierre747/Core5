#ifndef MESHCORE_VERSION_H
#define MESHCORE_VERSION_H
/* Version of the CORE5 interface, shown in Options > Update and
 * compared with the GitHub Releases of Pierre747/Core5 (tags
 * "v<major>.<minor>.<patch>"). Raise it with each release. */
#define MESHCORE_CORE5_VERSION_MAJOR 0
#define MESHCORE_CORE5_VERSION_MINOR 9
#define MESHCORE_CORE5_VERSION_PATCH 33
#define MESHCORE_CORE5_VERSION "0.9.33"
/* The last version whose texts changed (0.9.17): a language pack made for
 * an older one misses some of them; raised only when texts are added. */
#define MESHCORE_CORE5_TEXTS_VERSION "0.9.33"
#define MESHCORE_CORE5_REPOSITORY "Pierre747/Core5"
/* 0.9.26: the report page (Web Serial), shown as a QR code in Diagnostic. */
#define MESHCORE_CORE5_REPORT_URL "https://pierre747.github.io/Core5/report/"
#endif
