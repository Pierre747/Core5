/**
 * @file main.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#ifndef _DEFAULT_SOURCE
  #define _DEFAULT_SOURCE /* needed for usleep() */
#endif

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#ifdef _MSC_VER
  #include <Windows.h>
#else
  #include <unistd.h>
  #include <pthread.h>
#endif
#include "lvgl/lvgl.h"
#include <SDL.h>

#include "hal/hal.h"
#include "simulator.h"
#include "simulator_keys.h"
#include "ui/meshcore_cjk_font.h"
#include "ui/meshcore_device_settings.h"
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_setup.h"
#include "ui/meshcore_sim_driver.h"
#include "ui/meshcore_scanner.h"
#include "ui/meshcore_map.h"
#include "ui/meshcore_connectivity.h"
#include "ui/meshcore_device.h"
#include "ui/meshcore_gps_link.h"
#include "app/meshcore_logbook.h"
#include "app/meshcore_net_probe.h"
#ifdef MESHCORE_HAVE_OPENSSL
#include "platform/posix/meshcore_http_openssl.h"
#endif
#include <time.h>

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

#if LV_USE_OS != LV_OS_FREERTOS

static meshcore_sim_t *time_sim;

/* Options > Horloge et heure in the simulator: the zone moves the host's
 * local time, a time set by hand moves the simulated clock. */
static void apply_time(bool automatic, const char *zone, int hour, int minute)
{
  if(time_sim == NULL) return;
  if(automatic) {
    setenv("TZ", zone, 1);
    tzset();
    time_t now = time(NULL);
    struct tm local;
    if(localtime_r(&now, &local) != NULL)
      meshcore_sim_set_wall_clock(time_sim, (uint16_t)(local.tm_hour * 60 + local.tm_min));
  } else if(hour >= 0 && minute >= 0) {
    meshcore_sim_set_wall_clock(time_sim, (uint16_t)(hour * 60 + minute));
  } else { /* hour < 0: the zone only (1.0.8) */
    setenv("TZ", zone, 1);
    tzset();
  }
}

/* LVGL logs on the terminal and in the logbook of Options > Journaux. */
static void log_line(lv_log_level_t level, const char * line)
{
  (void)level;
  fputs(line, stdout);
  char clean[MESHCORE_LOGBOOK_LINE_SIZE];
  snprintf(clean, sizeof(clean), "%s", line);
  size_t n = strlen(clean);
  while(n > 0 && (clean[n - 1] == '\n' || clean[n - 1] == '\r')) clean[--n] = '\0';
  meshcore_logbook_add("lvgl", clean);
}

static uint32_t uptime_ms(void) { return lv_tick_get(); }

int main(int argc, char **argv)
{
  (void)argc; /*Unused*/
  (void)argv; /*Unused*/

  /*Initialize LVGL*/
  lv_init();
  lv_log_register_print_cb(log_line);
  meshcore_logbook_set_clock(uptime_ms);

  /*Initialize the HAL (display, input devices, tick) for LVGL*/
  /* MESHCORE_SIMULATOR_SIZE=320x480 tries the compact layout and
   * MESHCORE_SIMULATOR_ZOOM=0.75 or 0.5 a smaller window, without rebuilding
   * (the CMake option of the same name sets the default zoom). */
  int32_t width = MESHCORE_SIMULATOR_WIDTH, height = MESHCORE_SIMULATOR_HEIGHT;
  float zoom = MESHCORE_SIMULATOR_ZOOM;
  {
    const char * size = getenv("MESHCORE_SIMULATOR_SIZE");
    if(size != NULL && size[0] != '\0' && !meshcore_simulator_parse_size(size, &width, &height))
      fprintf(stderr, "MESHCORE_SIMULATOR_SIZE ignoré (attendu : 1280x720 ou 320x480)\n");
    const char * scale = getenv("MESHCORE_SIMULATOR_ZOOM");
    if(scale != NULL && scale[0] != '\0' && !meshcore_simulator_parse_zoom(scale, &zoom))
      fprintf(stderr, "MESHCORE_SIMULATOR_ZOOM ignoré (attendu : 1, 0.75 ou 0.5)\n");
  }
  lv_display_t * display = meshcore_simulator_create_sized(width, height, zoom);
  if(display == NULL) {
    fprintf(stderr, "Failed to initialize MeshCore T5 display\n");
    lv_deinit();
    return EXIT_FAILURE;
  }

  /* The microSD card of the Tab5 is a folder here: MESHCORE_SD, else
   * ./sdcard (run from the repository). Maps in core5/maps and core5/cache
   * (docs/MAPS.md); removing the folder acts as removing the card. */
  {
    const char * sd = getenv("MESHCORE_SD");
    meshcore_map_set_storage(sd != NULL && sd[0] != '\0' ? sd : "sdcard");
    /* Options (core5/config/prefs.txt) and their effects on the screen:
     * night filter, backlight veil, sleep, lock screen. */
    meshcore_device_set_storage(sd != NULL && sd[0] != '\0' ? sd : "sdcard");
    meshcore_device_apply_language(); /* English, or the pack of the card */
    meshcore_device_apply_text_size(); /* 0.9.26: normal or large */
    (void)meshcore_cjk_font_load(meshcore_device_storage()); /* 1.0.9 */
    meshcore_device_apply_palette(); /* 1.0.7: the colours, before any screen */
    meshcore_device_attach(display);
  }
  /* API keys of the simulator: RAM only, never on disk nor in a log,
   * forgotten when it closes; key checks get simulated answers. The Tab5
   * gives the encrypted NVS store (src/platform/esp32/meshcore_keys_nvs.c). */
  static meshcore_keys_memory_t key_memory;
  static meshcore_keys_t keys;
  {
    /* Real tiles and key checks over the computer's connection (OpenSSL),
     * unless MESHCORE_NET=test asks for the test answers. */
    bool real = false;
#ifdef MESHCORE_HAVE_OPENSSL
    const char * net = getenv("MESHCORE_NET");
    meshcore_http_transport_t transport;
    if((net == NULL || strcmp(net, "test") != 0) && meshcore_http_openssl_transport(&transport))
      real = meshcore_map_set_transport(&transport);
    if(real)
      meshcore_update_settings_set_transport(&transport); /* Options > Mise à jour: RECHERCHER */
#endif
    meshcore_key_backend_t ram = meshcore_keys_memory_backend(&key_memory);
    meshcore_keys_init(&keys, &ram, !real);
    meshcore_map_set_keys(&keys);
    /* Wi-Fi: pretend networks; "Core5-Atelier" is remembered so the
     * simulator joins it at start. Internet is the computer's, checked for
     * real when OpenSSL is there (else assumed). Passwords in RAM only. */
    static meshcore_wifi_sim_t wifi_sim;
    static meshcore_wifi_memory_t wifi_memory;
    static meshcore_wifi_t wifi;
    meshcore_wifi_backend_t wifi_backend = meshcore_wifi_sim_backend(&wifi_sim);
    meshcore_wifi_store_t wifi_store = meshcore_wifi_memory_store(&wifi_memory);
    wifi_store.save(wifi_store.context, 0, "Core5-Atelier", MESHCORE_WIFI_SIM_PASSWORD);
#ifdef MESHCORE_HAVE_OPENSSL
    static meshcore_net_probe_t probe;
    meshcore_wifi_probe_t probe_interface;
    bool has_probe = real && meshcore_net_probe_init(&probe, &transport);
    if(has_probe) probe_interface = meshcore_net_probe_interface(&probe);
    meshcore_wifi_init(&wifi, &wifi_backend, &wifi_store, has_probe ? &probe_interface : NULL);
#else
    meshcore_wifi_init(&wifi, &wifi_backend, &wifi_store, NULL);
#endif
    meshcore_wifi_enable(&wifi, true);
    meshcore_connectivity_start(&wifi, NULL); /* the model comes below */
  }
  lv_obj_t * navigation = meshcore_navigation_create(lv_screen_active());
  if(navigation == NULL) {
    fprintf(stderr, "Failed to initialize MeshCore T5 screen\n");
    lv_deinit();
    return EXIT_FAILURE;
  }

  /* Simulated data until a real MeshCore link exists. The status bar shows
   * the host's local time; Wi-Fi and battery are simulated. */
  static meshcore_model_t model;
  static meshcore_sim_t sim;
  static meshcore_sim_driver_t driver;
  meshcore_model_init(&model);
  time_t now = time(NULL);
  const struct tm * local = localtime(&now);
  if(!meshcore_sim_start(&sim, &model, MESHCORE_SIM_NORMAL, 1) ||
     (local != NULL && !meshcore_sim_set_wall_clock(&sim, (uint16_t)(local->tm_hour * 60 + local->tm_min))) ||
     !meshcore_sim_driver_start(&driver, &sim) || !meshcore_navigation_bind_model(navigation, &model)) {
    fprintf(stderr, "Failed to start the MeshCore simulation\n");
    lv_deinit();
    return EXIT_FAILURE;
  }
  meshcore_connectivity_set_model(&model); /* status bar: the real Wi-Fi state */
  time_sim = &sim;
  meshcore_device_set_time_hook(apply_time);
  /* Align minute changes with the host clock. */
  if(local != NULL) meshcore_sim_advance(&sim, (uint32_t)local->tm_sec * 1000U);
  /* F2: lost acknowledgements for direct messages, to try "Renvoyer".
   * F3: a demo QR code for the scanner, the simulator having no camera. */
  meshcore_simulator_keys_attach(&sim);
  /* No GPS module here: Options > Système > GPS says so (the Tab5 reads one
   * on its M5-Bus, firmware/main/tab5_gps.c). */
  meshcore_gps_link_start();
  meshcore_scanner_set_source_note("Simulateur sans caméra : appuie sur F3 pour présenter un QR de démo.");
  /* 0.9.21: the set-up assistant, as at a Tab5's first start. */
  if(meshcore_setup_needed()) meshcore_setup_open(&model, false);

  while(1) {
    /* Periodically call the lv_task handler.
     * It could be done in a timer interrupt or an OS task too.*/
    uint32_t sleep_time_ms = lv_timer_handler();
    meshcore_simulator_keys_service();
    const char * title = meshcore_simulator_keys_title();
    if(title != NULL) lv_sdl_window_set_title(display, title);
    if(sleep_time_ms == LV_NO_TIMER_READY){
	sleep_time_ms =  LV_DEF_REFR_PERIOD;
    }
#ifdef _MSC_VER
    Sleep(sleep_time_ms);
#else
    usleep(sleep_time_ms * 1000);
#endif
  }

  return 0;
}


#endif

/**********************
 *   STATIC FUNCTIONS
 **********************/

