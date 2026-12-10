#ifndef __CAR_H__
#define __CAR_H__

#include "common.h"

void car_init(void);
void car_update(void);

void car_stop(void);
void car_hard_stop(void);

void car_forward(u8 speed);
void car_backward(u8 speed);
void car_spin_left(u8 speed);
void car_spin_right(u8 speed);
void car_strafe_left(u8 speed);
void car_strafe_right(u8 speed);

/* 麦轮斜向蟹行：车头方向不变，整体斜着走 */
void car_diag_fl(u8 speed);
void car_diag_fr(u8 speed);
void car_diag_bl(u8 speed);
void car_diag_br(u8 speed);

/* 前进 + 差速转向：四个轮子全程都在驱动，没有任何轮子被刹车。
 *   turn > 0 -> 右转（左轮快、右轮慢）
 *   turn < 0 -> 左转
 *   |turn| <= speed 时两侧都还是前进；更大时内侧反转，变成原地偏转。
 * 相比 car_diag_*（只驱动两轮、另两轮被 STOP_BRAKE 短路拖地），
 * 这个原语不会出现"电机震、车不走"。 */
void car_arc(u8 speed, s8 turn);
void car_test_motor(u8 id, s8 speed, u16 ms);

#endif
