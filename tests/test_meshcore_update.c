/* Update check against GitHub Releases (0.8.1): versions, the answer read
 * (drafts, pre-releases, cut short), the verdict, the check thread. */
#include "app/meshcore_update.h"
#include "app/meshcore_version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

/* Shaped as api.github.com writes it: author before tag_name, the body
 * last (with a quoted "prerelease" inside it, escaped). */
static const char *const LIST =
    "[{\"url\":\"https://api.github.com/repos/Pierre747/Core5/releases/3\",\"author\":{\"login\":\"Pierre747\","
    "\"type\":\"User\"},\"node_id\":\"RE_3\",\"tag_name\":\"v0.9.0\",\"target_commitish\":\"dev/core5\",\"name\":"
    "\"CORE5 0.9.0\",\"draft\":false,\"immutable\":false,\"prerelease\":true,\"created_at\":\"2026-12-20T10:00:00Z\","
    "\"published_at\":\"2026-12-20T10:05:00Z\",\"assets\":[{\"name\":\"core5-tab5-beta-0.9.0.zip\",\"uploader\":"
    "{\"login\":\"Pierre747\"}}],\"body\":\"Notes: \\\"prerelease\\\":false sans importance\"},"
    "{\"url\":\"https://api.github.com/repos/Pierre747/Core5/releases/2\",\"author\":{\"login\":\"Pierre747\"},"
    "\"tag_name\":\"v0.8.0\",\"name\":\"CORE5 0.8.0\",\"draft\":false,\"prerelease\":false,"
    "\"published_at\":\"2026-12-11T22:40:00Z\",\"assets\":[],\"body\":\"Options MeshCore\"},"
    "{\"tag_name\":\"v1.0.0\",\"draft\":true,\"prerelease\":false,\"published_at\":null,\"body\":\"brouillon\"},"
    "{\"tag_name\":\"nightly\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-12-01T00:00:00Z\"},"
    "{\"tag_name\":\"v0.7.1\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-12-11T22:00:00Z\"}]";

static const char *served = LIST;
static meshcore_update_result_t res_image;
static int status = 200;
static meshcore_http_outcome_t outcome = MESHCORE_HTTP_DONE;
static unsigned int asked, released;
static char asked_path[512], asked_host[128];

static meshcore_http_outcome_t fake_get(void *context, const meshcore_http_request_t *rq, meshcore_http_response_t *rs,
                                        meshcore_http_cancel_t cancel, void *user)
{
    (void)context, (void)cancel, (void)user;
    ++asked;
    snprintf(asked_path, sizeof(asked_path), "%s", rq->path);
    snprintf(asked_host, sizeof(asked_host), "%s", rq->host);
    usleep(20000);
    rs->status = status;
    size_t n = strlen(served);
    if (n > rs->capacity)
        n = rs->capacity;
    memcpy(rs->body, served, n);
    rs->size = n;
    return rs->outcome = outcome;
}

static void fake_release(void *context)
{
    (void)context;
    ++released;
}

static meshcore_update_result_t wait_result(meshcore_update_check_t *c)
{
    for (int i = 0; i < 500; ++i) {
        meshcore_update_result_t r = meshcore_update_check_result(c);
        if (r.state != MESHCORE_UPDATE_CHECKING)
            return r;
        usleep(10000);
    }
    CHECK(false);
    return meshcore_update_check_result(c);
}

int main(void)
{
    int v[3], w[3];
    CHECK(meshcore_update_parse_version("v0.8.0", v) && v[0] == 0 && v[1] == 8 && v[2] == 0);
    /* 0.9.44: the parts and the string say the same version (PATCH stayed
     * at 41 from 0.9.41 to 0.9.43). */
    CHECK(meshcore_update_parse_version(MESHCORE_CORE5_VERSION, v) && v[0] == MESHCORE_CORE5_VERSION_MAJOR &&
          v[1] == MESHCORE_CORE5_VERSION_MINOR && v[2] == MESHCORE_CORE5_VERSION_PATCH);
    CHECK(meshcore_update_parse_version("1.12.3-beta.2", v) && v[0] == 1 && v[1] == 12 && v[2] == 3);
    CHECK(!meshcore_update_parse_version("v0.8", v) && !meshcore_update_parse_version("nightly", v));
    CHECK(!meshcore_update_parse_version("v0.8.0x", v) && !meshcore_update_parse_version("v1.2.3456789", v));
    CHECK(!meshcore_update_parse_version(NULL, v) && !meshcore_update_parse_version("", v));
    CHECK(meshcore_update_parse_version("0.8.0", v) && meshcore_update_parse_version("0.10.0", w));
    CHECK(meshcore_update_compare(v, w) < 0 && meshcore_update_compare(w, v) > 0 && meshcore_update_compare(v, v) == 0);

    /* The answer: versioned tags only, in order, drafts kept for the verdict to skip. */
    meshcore_release_t r[8];
    size_t n = meshcore_update_releases(LIST, strlen(LIST), r, 8);
    CHECK(n == 4);
    CHECK(strcmp(r[0].tag, "v0.9.0") == 0 && r[0].prerelease && !r[0].draft && strcmp(r[0].date, "2026-12-20") == 0);
    CHECK(strcmp(r[1].tag, "v0.8.0") == 0 && !r[1].prerelease && strcmp(r[1].date, "2026-12-11") == 0);
    CHECK(strcmp(r[2].tag, "v1.0.0") == 0 && r[2].draft && r[2].date[0] == '\0');
    CHECK(strcmp(r[3].tag, "v0.7.1") == 0);
    /* Cut short in the middle of the second release: the first stays. */
    const char *cut = strstr(LIST, "\"draft\":false,\"prerelease\":false");
    CHECK(meshcore_update_releases(LIST, (size_t)(cut - LIST), r, 8) == 1);

    /* 0.9.20: the signed image attached to a release, as GitHub writes an
     * asset (name, uploader, size, digest, then the download address). */
    static const char *const WITH_IMAGE =
        "[{\"tag_name\":\"v0.9.21\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-12-14T10:00:00Z\","
        "\"assets\":[{\"name\":\"core5-tab5-0.9.21.zip\",\"size\":4400000,\"browser_download_url\":"
        "\"https://github.com/Pierre747/Core5/releases/download/v0.9.21/core5-tab5-0.9.21.zip\"},"
        "{\"url\":\"https://api.github.com/repos/Pierre747/Core5/releases/assets/9\",\"name\":\"core5_tab5.bin\","
        "\"label\":\"\",\"uploader\":{\"login\":\"Pierre747\",\"id\":1},\"content_type\":\"application/octet-stream\","
        "\"size\":4286752,\"digest\":\"sha256:00\",\"browser_download_url\":"
        "\"https://github.com/Pierre747/Core5/releases/download/v0.9.21/core5_tab5.bin\"}],\"body\":\"core5_tab5.bin\"},"
        "{\"tag_name\":\"v0.9.20\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-12-13T10:00:00Z\","
        "\"assets\":[{\"name\":\"core5_tab5.bin\",\"size\":99999999,\"browser_download_url\":"
        "\"https://github.com/Pierre747/Core5/releases/download/v0.9.20/core5_tab5.bin\"}]},"
        "{\"tag_name\":\"v0.9.19\",\"draft\":false,\"prerelease\":false,\"assets\":[{\"name\":\"core5_tab5.bin\","
        "\"size\":4000000,\"browser_download_url\":\"https://evil.example/core5_tab5.bin\"}]}]";
    n = meshcore_update_releases(WITH_IMAGE, strlen(WITH_IMAGE), r, 8);
    CHECK(n == 3 && r[0].image_size == 4286752 &&
          strcmp(r[0].image_url, "https://github.com/Pierre747/Core5/releases/download/v0.9.21/core5_tab5.bin") == 0);
    CHECK(meshcore_update_image_ok(&r[0], "Pierre747/Core5") && meshcore_update_image_ok(&r[0], "pierre747/core5"));
    CHECK(!meshcore_update_image_ok(&r[0], "Someone/Core5") && !meshcore_update_image_ok(&r[0], NULL));
    CHECK(r[1].image_size == 99999999 && !meshcore_update_image_ok(&r[1], "Pierre747/Core5")); /* larger than a slot */
    CHECK(r[2].image_url[0] != '\0' && !meshcore_update_image_ok(&r[2], "Pierre747/Core5"));  /* another site */
    n = meshcore_update_releases(LIST, strlen(LIST), r, 8);
    CHECK(r[0].image_url[0] == '\0' && r[0].image_size == 0 && !meshcore_update_image_ok(&r[0], "Pierre747/Core5"));
    /* The asset of the other tag in a release's address: refused. */
    meshcore_release_t forged = r[0];
    snprintf(forged.tag, sizeof(forged.tag), "v0.9.0");
    snprintf(forged.image_url, sizeof(forged.image_url), "https://github.com/Pierre747/Core5/releases/download/v0.1.0/core5_tab5.bin");
    forged.image_size = 4000000;
    CHECK(!meshcore_update_image_ok(&forged, "Pierre747/Core5"));
    int before21[3] = {0, 9, 20};
    memset(&res_image, 0, sizeof(res_image));
    meshcore_update_decide(WITH_IMAGE, strlen(WITH_IMAGE), before21, false, &res_image);
    CHECK(res_image.state == MESHCORE_UPDATE_NEWER && res_image.newest.image_size == 4286752);

    /* Verdicts. */
    meshcore_update_result_t res;
    int installed[3] = {0, 8, 0};
    memset(&res, 0, sizeof(res));
    meshcore_update_decide(LIST, strlen(LIST), installed, false, &res); /* no betas, no draft */
    CHECK(res.state == MESHCORE_UPDATE_UP_TO_DATE && strcmp(res.newest.tag, "v0.8.0") == 0);
    CHECK(res.betas_hidden && strcmp(res.newest_beta.tag, "v0.9.0") == 0);
    memset(&res, 0, sizeof(res));
    meshcore_update_decide(LIST, strlen(LIST), installed, true, &res);
    CHECK(res.state == MESHCORE_UPDATE_NEWER && strcmp(res.newest.tag, "v0.9.0") == 0 && res.newest.prerelease &&
          !res.betas_hidden);
    int older[3] = {0, 7, 1}, newer[3] = {0, 8, 1};
    memset(&res, 0, sizeof(res));
    meshcore_update_decide(LIST, strlen(LIST), older, false, &res);
    CHECK(res.state == MESHCORE_UPDATE_NEWER && strcmp(res.newest.tag, "v0.8.0") == 0);
    memset(&res, 0, sizeof(res));
    meshcore_update_decide(LIST, strlen(LIST), newer, false, &res);
    CHECK(res.state == MESHCORE_UPDATE_AHEAD && strcmp(res.newest.tag, "v0.8.0") == 0 && res.betas_hidden);
    memset(&res, 0, sizeof(res));
    meshcore_update_decide("[]", 2, installed, true, &res);
    CHECK(res.state == MESHCORE_UPDATE_NOTHING && !res.betas_hidden);

    /* 0.9.43: the way to 1.0. The tag has three numbers: "v1.0.0" is a
     * version, "v1.0" is not (never offered). A stable 1.0.0 is offered to a
     * 0.9.43 with or without the betas; a 1.0.0 is up to date with it, and
     * a later 0.9.x pre-release is never offered to it. */
    int one_v[3];
    CHECK(meshcore_update_parse_version("v1.0.0", one_v) && one_v[0] == 1 && one_v[1] == 0 && one_v[2] == 0);
    CHECK(!meshcore_update_parse_version("v1.0", one_v));
    static const char *const TO_ONE =
        "[{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false,\"published_at\":\"2026-12-22T10:00:00Z\"},"
        "{\"tag_name\":\"v0.9.44\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-12-21T10:00:00Z\"},"
        "{\"tag_name\":\"v0.9.43\",\"draft\":false,\"prerelease\":true,\"published_at\":\"2026-12-19T10:00:00Z\"}]";
    int rc[3] = {0, 9, 43}, one[3] = {1, 0, 0};
    for (int betas = 0; betas < 2; ++betas) {
        memset(&res, 0, sizeof(res));
        meshcore_update_decide(TO_ONE, strlen(TO_ONE), rc, betas != 0, &res);
        CHECK(res.state == MESHCORE_UPDATE_NEWER && strcmp(res.newest.tag, "v1.0.0") == 0 && !res.newest.prerelease);
        memset(&res, 0, sizeof(res));
        meshcore_update_decide(TO_ONE, strlen(TO_ONE), one, betas != 0, &res);
        CHECK(res.state == MESHCORE_UPDATE_UP_TO_DATE && strcmp(res.newest.tag, "v1.0.0") == 0);
    }

    /* The check thread: api.github.com, the repository's releases. */
    meshcore_http_transport_t t = {"test", false, fake_get, NULL, fake_release};
    static meshcore_update_check_t c;
    CHECK(!meshcore_update_check_init(&c, &t, "Pierre747/Core5", "huit"));
    CHECK(meshcore_update_check_init(&c, &t, "Pierre747/Core5", "0.8.0"));
    CHECK(meshcore_update_check_result(&c).state == MESHCORE_UPDATE_NONE_YET);
    CHECK(meshcore_update_check_start(&c, false));
    CHECK(!meshcore_update_check_start(&c, false)); /* one at a time */
    res = wait_result(&c);
    CHECK(res.state == MESHCORE_UPDATE_UP_TO_DATE && res.http_status == 200 && asked == 1 && released == 1);
    CHECK(!c.started); /* the finished thread reaped with its result (0.8.4: its stack held 24 KB) */
    CHECK(strcmp(asked_host, "api.github.com") == 0 && strcmp(asked_path, "/repos/Pierre747/Core5/releases?per_page=12") == 0);
    CHECK(meshcore_update_check_start(&c, true));
    CHECK(wait_result(&c).state == MESHCORE_UPDATE_NEWER);
    /* GitHub's answers: private or missing, the hourly limit, an error page, no network. */
    status = 404;
    CHECK(meshcore_update_check_start(&c, false) && wait_result(&c).state == MESHCORE_UPDATE_NOT_FOUND);
    status = 403;
    CHECK(meshcore_update_check_start(&c, false) && wait_result(&c).state == MESHCORE_UPDATE_LIMITED);
    status = 200;
    served = "<html>maintenance</html>";
    CHECK(meshcore_update_check_start(&c, false) && wait_result(&c).state == MESHCORE_UPDATE_FAILED);
    served = "[]";
    CHECK(meshcore_update_check_start(&c, false) && wait_result(&c).state == MESHCORE_UPDATE_NOTHING);
    outcome = MESHCORE_HTTP_ERR_DNS;
    CHECK(meshcore_update_check_start(&c, false) && wait_result(&c).state == MESHCORE_UPDATE_FAILED);
    CHECK(released == asked); /* every thread closed its connection */
    meshcore_update_check_deinit(&c);
    puts("Update check: versions, GitHub releases (drafts, betas, cut short), verdicts, thread passed");
    return EXIT_SUCCESS;
}
