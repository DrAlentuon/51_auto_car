#ifndef __BT_H__
#define __BT_H__

#include "common.h"

/* 模式请求（bt_mode_take 的返回值） */
#define BT_MODE_NONE   0    /* 无请求 */
#define BT_MODE_TRACK  1    /* 进入循迹模式（单独发 T） */
#define BT_MODE_BASIC  2    /* 回到蓝牙遥控模式（发 F/B/L/R/Q/E/S） */

void bt_init(void);
void bt_poll(void);
u8   bt_mode_take(void);

#endif
