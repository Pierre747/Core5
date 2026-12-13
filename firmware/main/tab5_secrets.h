#ifndef TAB5_SECRETS_H
#define TAB5_SECRETS_H
/* The key that seals CORE5's secrets on the microSD: Wi-Fi passwords
 * (core5/wifi.bin) and map API keys (core5/keys.bin), AES-256-GCM.
 *
 * Since 0.6.7 it is derived from this chip's own identity, read from its
 * eFuses (128-bit unique ID and factory MAC, SHA-256 with a label): nothing
 * is written there, and the same Tab5 finds the same key after any update,
 * the complete image (which erases the NVS) included. A card read on a
 * computer or another Tab5 shows nothing. Someone holding both this Tab5 and
 * its card can still read them, as before with the key in the NVS (not
 * encrypted until the eFuse decision of 9 December).
 *
 * Until 0.6.6 the key was 32 random bytes in the NVS ("core5"/"wifi_key"):
 * a file sealed with it is still opened (tab5_secrets_legacy_opened), then
 * sealed again with the chip key. */
#include "app/meshcore_wifi_file.h" /* meshcore_wifi_cipher_t */
#include <stdbool.h>

/* Reads the chip identity (and the old NVS key if there is one); true when
 * the chip key is ready. Once is enough; again does nothing. */
bool tab5_secrets_ready(void);
/* Seal / open with the chip key; label (4 characters: "C5WF", "C5KY") is
 * authenticated with the data, so a file cannot pass for another. Open also
 * tries the old NVS key. */
meshcore_wifi_cipher_t tab5_secrets_cipher(const char *label);
/* The last open succeeded with the old NVS key only: seal again. Cleared by
 * the call. */
bool tab5_secrets_legacy_opened(void);
#endif
