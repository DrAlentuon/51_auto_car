#include "pwm.h"
#include "config.h"

/* 8 路软件 PWM，直接输出到 P1.0 ~ P1.7。
 * P1 这 8 个脚全部给 L9110S，不再复用其它功能。
 */
static volatile u8 pwm_duty[8];
static u8 pwm_cnt;

void pwm_init(void)
{
    u8 i;

    for (i = 0; i < 8; i++)
    {
        pwm_duty[i] = 0;
    }
    pwm_cnt = 0;
    P1 = 0x00;
}

void pwm_set(u8 ch, u8 duty)
{
    if (ch > 7)
    {
        return;
    }
    if (duty > PWM_STEPS)
    {
        duty = PWM_STEPS;
    }
    pwm_duty[ch] = duty;
}

/* 由 Timer0 每 1ms 调用一次 */
void pwm_tick(void)
{
    u8 out;
    u8 c;

    out = 0x00;
    c = pwm_cnt;

    if (c < pwm_duty[0]) out |= 0x01;
    if (c < pwm_duty[1]) out |= 0x02;
    if (c < pwm_duty[2]) out |= 0x04;
    if (c < pwm_duty[3]) out |= 0x08;
    if (c < pwm_duty[4]) out |= 0x10;
    if (c < pwm_duty[5]) out |= 0x20;
    if (c < pwm_duty[6]) out |= 0x40;
    if (c < pwm_duty[7]) out |= 0x80;

    P1 = out;

    pwm_cnt++;
    if (pwm_cnt >= PWM_STEPS)
    {
        pwm_cnt = 0;
    }
}
