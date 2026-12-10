#ifndef __MOTOR_H__
#define __MOTOR_H__

#include "common.h"

void motor_init(void);
void motor_set(u8 id, s8 speed);
void motor_stop_all(void);

#endif
