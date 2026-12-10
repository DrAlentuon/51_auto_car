#ifndef __PWM_H__
#define __PWM_H__

#include "common.h"

void pwm_init(void);
void pwm_set(u8 ch, u8 duty);
void pwm_tick(void);

#endif
