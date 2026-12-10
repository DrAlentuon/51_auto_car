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

/* ---- 明确的原地转向（按物理转向命名）----------------------------
 *
 * car_turn_left ：左两轮【反转】，右两轮【正转】 -> 车体逆时针 -> 左转
 * car_turn_right：右两轮【反转】，左两轮【正转】 -> 车体顺时针 -> 右转
 *
 * 注意：这两个和上面的 car_spin_left / car_spin_right 轮速模式正好互补 ——
 * 老的 car_spin_left(左正右反) 实际转出来是右转，名字是反的。
 * 循迹代码一律用下面这两个，避免再被老名字绕进去。
 */
void car_turn_left(u8 speed);
void car_turn_right(u8 speed);
void car_test_motor(u8 id, s8 speed, u16 ms);

#endif
