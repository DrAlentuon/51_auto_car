#ifndef __MATRIX_H__
#define __MATRIX_H__

#include "common.h"

/* ---------- 运动状态：car.c 每个动作只调一次 matrix_set_motion() ---------- */
#define MOV_STOP    0     /* 停止：显示 P */
#define MOV_FWD     1     /* 前进：先 D，再 ↑ */
#define MOV_BWD     2     /* 后退：先 R，再 ↓ */
#define MOV_SPIN_L  3     /* 原地左转：先 L，再 ← */
#define MOV_SPIN_R  4     /* 原地右转：先 R，再 → */
#define MOV_STRAFE  5     /* 斜行：螃蟹 */
#define MOV_STRAFE_L 6    /* 麦轮左平移：左钳螃蟹 */
#define MOV_STRAFE_R 7    /* 麦轮右平移：右钳螃蟹 */

void matrix_init(void);
void matrix_scan(void);
void matrix_poll(void);
void matrix_tick(void);
void matrix_set_motion(u8 m);
void matrix_test(void);

#endif
