/* MeshCore companions over Bluetooth (0.9.36): advertisements, addresses,
 * the frames between the serial form and the BLE form, the requests of the
 * Options and the companion kept in the settings. */
#include "app/meshcore_ble_link.h"
#include "app/meshcore_prefs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while(0)

static void advertisements(void)
{
    /* Flags, the 128-bit service list with the Nordic UART Service, a name. */
    const uint8_t adv[] = {2, 0x01, 0x06,
                           17, 0x07, 0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0, 0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00,
                           0x40, 0x6E,
                           14, 0x09, 'M', 'e', 's', 'h', 'C', 'o', 'r', 'e', '-', 'a', '1', 'b', '2'};
    char name[32] = "";
    bool nus = false;
    CHECK(meshcore_ble_adv_parse(adv, sizeof(adv), name, sizeof(name), &nus));
    CHECK(nus && strcmp(name, "MeshCore-a1b2") == 0);
    CHECK(meshcore_ble_is_companion(nus, name));
    /* A scan answer with a shortened name only; another service; padding. */
    const uint8_t other[] = {5, 0x08, 'T', '1', '0', '0', 3, 0x03, 0x0F, 0x18, 0, 0, 0};
    name[0] = '\0';
    nus = false;
    CHECK(meshcore_ble_adv_parse(other, sizeof(other), name, sizeof(name), &nus));
    CHECK(!nus && strcmp(name, "T100") == 0 && !meshcore_ble_is_companion(nus, name));
    CHECK(meshcore_ble_is_companion(false, "MeshCore-77") && !meshcore_ble_is_companion(false, NULL));
    /* Malformed: a field longer than the data. */
    const uint8_t bad[] = {9, 0x09, 'x'};
    CHECK(!meshcore_ble_adv_parse(bad, sizeof(bad), name, sizeof(name), &nus));
    /* Control bytes in a name do not reach the screen or prefs.txt. */
    const uint8_t ctl[] = {4, 0x09, 'a', '\n', 'b'};
    CHECK(meshcore_ble_adv_parse(ctl, sizeof(ctl), name, sizeof(name), &nus) && strcmp(name, "a?b") == 0);
    /* A long name is cut to the buffer. */
    char small[5];
    CHECK(meshcore_ble_adv_parse(adv, sizeof(adv), small, sizeof(small), &nus) && strcmp(small, "Mesh") == 0);
    CHECK(!meshcore_ble_adv_parse(NULL, 4, name, sizeof(name), &nus));
}

static void addresses(void)
{
    const uint8_t v[6] = {0x66, 0x55, 0x44, 0x33, 0x22, 0x11}; /* NimBLE order */
    char text[MESHCORE_BLE_ADDRESS_SIZE];
    meshcore_ble_address_text(v, text);
    CHECK(strcmp(text, "11:22:33:44:55:66") == 0);
    uint8_t back[6];
    CHECK(meshcore_ble_address_parse(text, back) && memcmp(back, v, 6) == 0);
    CHECK(meshcore_ble_address_parse("aa:bb:cc:dd:ee:0f", back) && back[0] == 0x0F && back[5] == 0xAA);
    CHECK(!meshcore_ble_address_parse("11:22:33:44:55", back) && !meshcore_ble_address_parse("11-22-33-44-55-66", back) &&
          !meshcore_ble_address_parse("11:22:33:44:55:6G", back) && !meshcore_ble_address_parse(NULL, back));
}

static uint8_t got[4][MESHCORE_BLE_FRAME_MAX];
static size_t got_len[4], got_count;
static void take_payload(const uint8_t *p, size_t n, void *user)
{
    (void)user;
    if (got_count < 4) {
        memcpy(got[got_count], p, n);
        got_len[got_count++] = n;
    }
}

static void frames(void)
{
    meshcore_ble_unframer_t u;
    meshcore_ble_unframer_reset(&u);
    /* Two frames of the companion code, the second in pieces, garbage around. */
    const uint8_t a[] = {'x', '<', 3, 0, 22, 3, 'C', 'z', '<', 1};
    const uint8_t b[] = {0, 5, '<', 0, 0, '<', 0xFF, 0x7F};
    got_count = 0;
    CHECK(meshcore_ble_unframe(&u, a, sizeof(a), take_payload, NULL) == 1);
    CHECK(meshcore_ble_unframe(&u, b, sizeof(b), take_payload, NULL) == 1);
    CHECK(got_count == 2 && got_len[0] == 3 && got[0][0] == 22 && got[0][2] == 'C');
    CHECK(got_len[1] == 1 && got[1][0] == 5); /* CMD_GET_DEVICE_TIME */
    /* The zero and the too long lengths were skipped: the next frame comes. */
    const uint8_t c[] = {'<', 2, 0, 7, 8};
    CHECK(meshcore_ble_unframe(&u, c, sizeof(c), take_payload, NULL) == 1 && got_count == 3 && got[2][1] == 8);
    /* The longest frame, whole. */
    uint8_t big[3 + MESHCORE_BLE_FRAME_MAX];
    big[0] = '<';
    big[1] = (uint8_t)MESHCORE_BLE_FRAME_MAX;
    big[2] = 0;
    memset(big + 3, 0xAB, MESHCORE_BLE_FRAME_MAX);
    CHECK(meshcore_ble_unframe(&u, big, sizeof(big), take_payload, NULL) == 1 && got_len[3] == MESHCORE_BLE_FRAME_MAX);
    CHECK(meshcore_ble_unframe(NULL, c, sizeof(c), take_payload, NULL) == 0);
    /* Back: a notification in the serial form. */
    const uint8_t note[] = {9, 1, 2, 3, 4};
    uint8_t out[16];
    CHECK(meshcore_ble_frame(note, sizeof(note), out, sizeof(out)) == 8);
    CHECK(out[0] == '>' && out[1] == 5 && out[2] == 0 && out[3] == 9 && out[7] == 4);
    CHECK(meshcore_ble_frame(note, sizeof(note), out, 7) == 0);  /* does not fit */
    CHECK(meshcore_ble_frame(note, 0, out, sizeof(out)) == 0);   /* empty */
    CHECK(meshcore_ble_frame(big, MESHCORE_BLE_FRAME_MAX + 1, big, sizeof(big)) == 0); /* too long */
}

static void requests(void)
{
    meshcore_ble_request_t r;
    CHECK(!meshcore_ble_take_request(&r));
    meshcore_ble_request_scan();
    meshcore_ble_found_t d = {.name = "MeshCore-a1b2", .address = "11:22:33:44:55:66", .type = 1, .rssi = -60};
    meshcore_ble_request_connect(&d, 123456); /* the newest wins */
    CHECK(meshcore_ble_take_request(&r) && r.ask == MESHCORE_BLE_ASK_CONNECT && r.pin == 123456 &&
          strcmp(r.device.address, d.address) == 0 && r.device.type == 1);
    CHECK(!meshcore_ble_take_request(&r)); /* once */
    meshcore_ble_request_connect(&d, 1000000); /* not a PIN */
    meshcore_ble_found_t none = {0};
    meshcore_ble_request_connect(&none, 1);
    CHECK(!meshcore_ble_take_request(&r));
    meshcore_ble_request_forget();
    CHECK(meshcore_ble_take_request(&r) && r.ask == MESHCORE_BLE_ASK_FORGET);
    /* The status: published, read back, cleared. */
    meshcore_ble_status_t st = {.available = true, .state = MESHCORE_BLE_READY, .found_count = 99};
    meshcore_ble_publish(&st);
    CHECK(meshcore_ble_status()->available && meshcore_ble_status()->found_count == MESHCORE_BLE_FOUND_MAX);
    meshcore_ble_publish(NULL);
    CHECK(!meshcore_ble_status()->available && meshcore_ble_status()->state == MESHCORE_BLE_UNAVAILABLE);
    CHECK(meshcore_ble_fail_text(MESHCORE_BLE_FAIL_NONE)[0] == '\0' &&
          strstr(meshcore_ble_fail_text(MESHCORE_BLE_FAIL_PIN), "123456") != NULL);
}

static void settings(void)
{
    meshcore_prefs_t p;
    meshcore_prefs_defaults(&p);
    CHECK(p.ble_address[0] == '\0' && p.ble_type == 0);
    snprintf(p.ble_address, sizeof(p.ble_address), "11:22:33:44:55:66");
    snprintf(p.ble_name, sizeof(p.ble_name), "MeshCore-a1b2");
    p.ble_type = 1;
    char text[1024];
    CHECK(meshcore_prefs_write(&p, text, sizeof(text)) > 0);
    CHECK(strstr(text, "ble_address=11:22:33:44:55:66\nble_type=1\nble_name=MeshCore-a1b2\n") != NULL);
    meshcore_prefs_t q;
    meshcore_prefs_defaults(&q);
    meshcore_prefs_read(&q, text);
    meshcore_prefs_sanitize(&q);
    CHECK(strcmp(q.ble_address, p.ble_address) == 0 && strcmp(q.ble_name, p.ble_name) == 0 && q.ble_type == 1);
    /* 0.9.42: the light animations, on by default, kept off when switched off. */
    CHECK(p.animations && strstr(text, "animations=1\n") != NULL);
    p.animations = false;
    CHECK(meshcore_prefs_write(&p, text, sizeof(text)) > 0 && strstr(text, "animations=0\n") != NULL);
    meshcore_prefs_defaults(&q);
    meshcore_prefs_read(&q, text);
    CHECK(!q.animations);
    meshcore_prefs_defaults(&q);
    meshcore_prefs_read(&q, "theme=violet\n"); /* a prefs.txt from before 0.9.42 */
    CHECK(q.animations);
    /* A bad address: no companion (and no name, no type). */
    meshcore_prefs_read(&q, "ble_address=not-an-address\nble_type=1\n");
    meshcore_prefs_sanitize(&q);
    CHECK(q.ble_address[0] == '\0' && q.ble_name[0] == '\0' && q.ble_type == 0);
    /* Without the keys (settings written before 0.9.36): none. */
    meshcore_prefs_defaults(&q);
    meshcore_prefs_read(&q, "theme=violet\nradio_link=bluetooth\n");
    CHECK(q.ble_address[0] == '\0' && q.radio_link == 3);
}

/* 0.9.37: what a search keeps of each advertisement. */
static void seen(void)
{
    meshcore_ble_status_t st = {0};
    CHECK(meshcore_ble_seen(NULL, "11:22:33:44:55:66", 0, "x", true, -50) == MESHCORE_BLE_SEEN_IGNORED);
    CHECK(meshcore_ble_seen(&st, "", 0, "x", true, -50) == MESHCORE_BLE_SEEN_IGNORED);
    /* No name, no service: only counted by the firmware. */
    CHECK(meshcore_ble_seen(&st, "00:00:00:00:00:01", 1, "", false, -70) == MESHCORE_BLE_SEEN_IGNORED);
    CHECK(st.found_count == 0 && st.others_count == 0);
    /* The service in the advertisement, the name in the scan answer. */
    CHECK(meshcore_ble_seen(&st, "11:22:33:44:55:66", 1, "", true, -60) == MESHCORE_BLE_SEEN_COMPANION);
    CHECK(st.found_count == 1 && strcmp(st.found[0].name, "MeshCore") == 0 && st.found[0].type == 1);
    CHECK(meshcore_ble_seen(&st, "11:22:33:44:55:66", 1, "MeshCore-a1b2", false, -58) == MESHCORE_BLE_SEEN_KNOWN);
    CHECK(st.found_count == 1 && strcmp(st.found[0].name, "MeshCore-a1b2") == 0 && st.found[0].rssi == -58);
    CHECK(meshcore_ble_seen(&st, "11:22:33:44:55:66", 1, "Other", false, -57) == MESHCORE_BLE_SEEN_KNOWN);
    CHECK(strcmp(st.found[0].name, "MeshCore-a1b2") == 0); /* a real name stays */
    /* A name that says nothing: another device... */
    CHECK(meshcore_ble_seen(&st, "AA:BB:CC:DD:EE:01", 0, "Pierrot C6L", false, -45) == MESHCORE_BLE_SEEN_OTHER);
    CHECK(st.others_count == 1 && strcmp(st.others[0].name, "Pierrot C6L") == 0);
    CHECK(meshcore_ble_seen(&st, "AA:BB:CC:DD:EE:02", 0, "Phone", false, -80) == MESHCORE_BLE_SEEN_OTHER);
    /* ...until its scan answer lists the service: moved to the companions. */
    CHECK(meshcore_ble_seen(&st, "AA:BB:CC:DD:EE:01", 0, "", true, -44) == MESHCORE_BLE_SEEN_COMPANION);
    CHECK(st.found_count == 2 && strcmp(st.found[1].name, "Pierrot C6L") == 0 && st.found[1].rssi == -44);
    CHECK(st.others_count == 1 && strcmp(st.others[0].address, "AA:BB:CC:DD:EE:02") == 0);
    CHECK(meshcore_ble_seen(&st, "AA:BB:CC:DD:EE:02", 0, "Phone", false, -81) == MESHCORE_BLE_SEEN_KNOWN &&
          st.others[0].rssi == -81);
    /* Full lists. */
    char a[MESHCORE_BLE_ADDRESS_SIZE];
    for (int i = 0; i < 20; ++i) {
        snprintf(a, sizeof(a), "00:00:00:00:01:%02X", i);
        meshcore_ble_seen(&st, a, 0, "Watch", false, -90);
        snprintf(a, sizeof(a), "00:00:00:00:02:%02X", i);
        meshcore_ble_seen(&st, a, 0, "MeshCore-x", false, -90);
    }
    CHECK(st.found_count == MESHCORE_BLE_FOUND_MAX && st.others_count == MESHCORE_BLE_OTHERS_MAX);
    CHECK(meshcore_ble_seen(&st, "00:00:00:00:03:00", 0, "MeshCore-late", true, -40) == MESHCORE_BLE_SEEN_IGNORED);
}

/* 0.9.40: several companions paired, one used. */
static void several(void)
{
    meshcore_prefs_t p;
    meshcore_prefs_defaults(&p);
    meshcore_prefs_ble_paired(&p, "11:11:11:11:11:11", 0, "C6L");
    CHECK(strcmp(p.ble_address, "11:11:11:11:11:11") == 0 && p.ble_others[0].address[0] == '\0');
    meshcore_prefs_ble_paired(&p, "22:22:22:22:22:22", 1, "T-Deck");
    CHECK(strcmp(p.ble_address, "22:22:22:22:22:22") == 0 && p.ble_type == 1 &&
          strcmp(p.ble_others[0].address, "11:11:11:11:11:11") == 0 && strcmp(p.ble_others[0].name, "C6L") == 0);
    meshcore_prefs_ble_paired(&p, "33:33:33:33:33:33", 0, "Heltec");
    meshcore_prefs_ble_paired(&p, "44:44:44:44:44:44", 0, "RAK");
    meshcore_prefs_ble_paired(&p, "55:55:55:55:55:55", 0, "Wio"); /* the oldest (C6L) goes */
    CHECK(strcmp(p.ble_others[0].name, "RAK") == 0 && strcmp(p.ble_others[1].name, "Heltec") == 0 &&
          strcmp(p.ble_others[2].name, "T-Deck") == 0);
    meshcore_prefs_ble_paired(&p, "33:33:33:33:33:33", 0, "Heltec"); /* paired again: out of the others */
    CHECK(strcmp(p.ble_name, "Heltec") == 0 && strcmp(p.ble_others[0].name, "Wio") == 0 &&
          strcmp(p.ble_others[1].name, "RAK") == 0 && strcmp(p.ble_others[2].name, "T-Deck") == 0);
    CHECK(meshcore_prefs_ble_choose(&p, 2) && strcmp(p.ble_name, "T-Deck") == 0 && p.ble_type == 1 &&
          strcmp(p.ble_others[2].name, "Heltec") == 0);
    CHECK(!meshcore_prefs_ble_choose(&p, 3));
    /* Written and read back. */
    char text[2048];
    CHECK(meshcore_prefs_write(&p, text, sizeof(text)) > 0 && strstr(text, "ble_other1=55:55:55:55:55:55,0,Wio\n") != NULL);
    meshcore_prefs_t q;
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, text) == 40); /* 1.0.7: + palette; 1.0.9: + saver_style; 1.0.12: + night_auto, night_from, night_to */
    CHECK(strcmp(q.ble_others[2].name, "Heltec") == 0 && strcmp(q.ble_name, "T-Deck") == 0);
    /* Bad lines: ignored. */
    meshcore_prefs_defaults(&q);
    CHECK(meshcore_prefs_read(&q, "ble_other1=zz,0,x\nble_other2=11:11:11:11:11:11,7,x\nble_other4=11:11:11:11:11:11,0,x\n") == 0);
    CHECK(q.ble_others[0].address[0] == '\0');
    /* FORGET: the most recent other takes the place. */
    meshcore_prefs_ble_forget(&p);
    CHECK(strcmp(p.ble_name, "Wio") == 0 && strcmp(p.ble_others[0].name, "RAK") == 0 &&
          strcmp(p.ble_others[1].name, "Heltec") == 0 && p.ble_others[2].address[0] == '\0');
    meshcore_prefs_ble_forget(&p);
    meshcore_prefs_ble_forget(&p);
    meshcore_prefs_ble_forget(&p);
    CHECK(p.ble_address[0] == '\0' && p.ble_others[0].address[0] == '\0');
    meshcore_prefs_ble_forget(&p); /* nothing left: fine */
}

int main(void)
{
    several();
    seen();
    advertisements();
    addresses();
    frames();
    requests();
    settings();
    puts("ble link: ok");
    return 0;
}
