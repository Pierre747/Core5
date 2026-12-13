#include "hal.h"


lv_display_t * sdl_hal_init(int32_t w, int32_t h)
{

  lv_group_t * group = lv_group_create();
  if(group == NULL) goto fail;
  lv_group_set_default(group);

  lv_display_t * disp = lv_sdl_window_create(w, h);
  if(disp == NULL) goto fail;

  lv_indev_t * mouse = lv_sdl_mouse_create();
  if(mouse == NULL) goto fail;
  lv_indev_set_group(mouse, lv_group_get_default());
  lv_indev_set_display(mouse, disp);
  lv_display_set_default(disp);
  /*Declare the image file.*/
  LV_IMAGE_DECLARE(mouse_cursor_icon); 
  lv_obj_t * cursor_obj;
  /*Create an image object for the cursor */
  cursor_obj = lv_image_create(lv_screen_active()); 
  if(cursor_obj == NULL) goto fail;
  /*Set the image source*/
  lv_image_set_src(cursor_obj, &mouse_cursor_icon);           
  /*Connect the image  object to the driver*/
  lv_indev_set_cursor(mouse, cursor_obj);             

  /* No LVGL wheel encoder: it moved the keyboard focus through the default
   * group (the navigation first) instead of scrolling. The simulator turns
   * the wheel into a scroll of the container under the pointer
   * (src/simulator_input.c). */

  lv_indev_t * kb = lv_sdl_keyboard_create();
  if(kb == NULL) goto fail;
  lv_indev_set_display(kb, disp);
  lv_indev_set_group(kb, lv_group_get_default());

  return disp;

fail:
  LV_LOG_ERROR("Failed to initialize SDL HAL; caller must deinitialize LVGL");
  return NULL;
}
