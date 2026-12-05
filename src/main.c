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
#include "ui/meshcore_navigation.h"
#include "ui/meshcore_sim_driver.h"
#include "ui/meshcore_scanner.h"
#include "ui/meshcore_map.h"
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

int main(int argc, char **argv)
{
  (void)argc; /*Unused*/
  (void)argv; /*Unused*/

  /*Initialize LVGL*/
  lv_init();

  /*Initialize the HAL (display, input devices, tick) for LVGL*/
  lv_display_t * display = meshcore_simulator_create(MESHCORE_SIMULATOR_ZOOM);
  if(display == NULL) {
    fprintf(stderr, "Failed to initialize MeshCore T5 display\n");
    lv_deinit();
    return EXIT_FAILURE;
  }

  /* The microSD card of the Tab5 is a folder here: MESHCORE_SD, else
   * ./sdcard (run from the repository). Offline map tiles in core5/maps. */
  {
    const char * sd = getenv("MESHCORE_SD");
    char maps[256];
    snprintf(maps, sizeof(maps), "%s/core5/maps", sd != NULL && sd[0] != '\0' ? sd : "sdcard");
    meshcore_map_set_storage(maps);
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
  /* Align minute changes with the host clock. */
  if(local != NULL) meshcore_sim_advance(&sim, (uint32_t)local->tm_sec * 1000U);
  /* F2: lost acknowledgements for direct messages, to try "Renvoyer".
   * F3: a demo QR code for the scanner, the simulator having no camera. */
  meshcore_simulator_keys_attach(&sim);
  meshcore_scanner_set_source_note("Simulateur sans caméra : appuie sur F3 pour présenter un QR de démo.");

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

