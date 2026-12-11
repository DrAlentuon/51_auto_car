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

/* ---- 明确的原地转向（按物理转向命名）----
 * car_turn_left ：左两轮反转、右两轮正转 -> 左转
 * car_turn_right：右两轮反转、左两轮正转 -> 右转
 * 老的 car_spin_left/right 轮速模式是反的（左正右反 = 右转），循迹不要用。
 */
void car_turn_left(u8 speed);
void car_turn_right(u8 speed);

/* 前进 + 差速转向：turn>0 右转、turn<0 左转
 * |turn| <  speed 两侧都前进（平缓弧线）
 * |turn| >  speed 内侧轮反转（接近原地转） */
void car_drive(u8 speed, s8 turn);
void car_test_motor(u8 id, s8 speed, u16 ms);

#endif
