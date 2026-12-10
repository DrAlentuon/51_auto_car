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

void car_test_motor(u8 id, s8 speed, u16 ms);

#endif
