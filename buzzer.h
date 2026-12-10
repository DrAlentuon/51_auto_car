#ifndef __BUZZER_H__
#define __BUZZER_H__

#include "common.h"

#define SONG_STOP  0      /* 不响 */
#define SONG_FWD   1      /* 自检：洒水车（兰花草） */
#define SONG_REV   2      /* 倒车：嘀—嘀— */

void buzzer_init(void);
void buzzer_play(u8 song);
void buzzer_tick(void);
void buzzer_boottest(void);

#endif
