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
#include "lvgl/examples/lv_examples.h"
#include "lvgl/demos/lv_demos.h"
#include <SDL.h>

#include "hal/hal.h"

#include "tablet-lvgl/tablet_games.h"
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
void event_handler(lv_event_t * event)
{
 int code = lv_event_get_code(event);
  lv_obj_t * target = lv_event_get_target(event);

  printf("target: %p\r\n", target);
   if(code == LV_EVENT_CLICKED) {
    printf("Button clicked!\r\n");
  }

}
void demo_button()
{
    //得到当前活跃的窗�?
    lv_obj_t * screen = lv_screen_active();

    //创建按钮控件
    lv_obj_t * btn = lv_button_create(screen);

    //在这个按钮上边创建标�?
    lv_obj_t * label = lv_label_create(btn);

     printf("btn: %p\r\n", btn);
      printf("label: %p\r\n", label);

      lv_obj_add_flag(btn, LV_OBJ_FLAG_CHECKABLE);

    //设置标签的文本内�?
    lv_label_set_text(label, "Hello World!");

    //设置这个按钮的位�?
    lv_obj_set_pos(btn, 150, 100);

    //点击按钮时的一个事�?
    lv_obj_add_event_cb(btn, event_handler, LV_EVENT_CLICKED, NULL);
}



#if LV_USE_OS != LV_OS_FREERTOS

int main(int argc, char **argv)
{
  (void)argc; /*Unused*/
  (void)argv; /*Unused*/

  /*Initialize LVGL*/
  lv_init();

  /*Initialize the HAL (display, input devices, tick) for LVGL*/
  // sdl_hal_init(320, 480);
  sdl_hal_init(TABLET_WIDTH, TABLET_HEIGHT);

  /* Run the default demo */
  /* To try a different demo or example, replace this with one of: */
  /* - lv_demo_benchmark(); */
  /* - lv_demo_stress(); */
  /* - lv_example_label_1(); */
  /* - etc. */
  // lv_demo_widgets();

  // lv_obj_t *label = lv_label_create(lv_screen_active());
  // lv_label_set_text(label, "Hello LVGL");
  // lv_obj_center(label);
  //  demo_button();
    tablet_games_start();

  while(1) {
    /* Periodically call the lv_task handler.
     * It could be done in a timer interrupt or an OS task too.*/
    uint32_t sleep_time_ms = lv_timer_handler();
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
