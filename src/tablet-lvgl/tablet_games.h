#ifndef TABLET_GAMES_H
#define TABLET_GAMES_H

#ifdef __cplusplus
extern "C" {
#endif

#define TABLET_WIDTH 1024
#define TABLET_HEIGHT 600

/* Call on the LVGL thread after lv_init() and after initializing the display. */
void tablet_games_start(void);

#ifdef __cplusplus
}
#endif
#endif