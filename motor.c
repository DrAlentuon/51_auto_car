#include "motor.h"
#include "pwm.h"
#include "config.h"

/* 物理通道：A/B/C/D 四个电机，每个 2 个输入 */
static u8 code phys_in1[4] = { MOTOR_A_IN1, MOTOR_B_IN1, MOTOR_C_IN1, MOTOR_D_IN1 };
static u8 code phys_in2[4] = { MOTOR_A_IN2, MOTOR_B_IN2, MOTOR_C_IN2, MOTOR_D_IN2 };

/* 逻辑轮位 -> 物理通道 */
static u8 code map_phys[4] = { M_LF, M_LR, M_RF, M_RR };

/* 每个逻辑轮的方向取反标志 */
static u8 code motor_inv[4] = { INV_LF, INV_LR, INV_RF, INV_RR };

void motor_init(void)
{
    motor_stop_all();
}

static u8 calc_duty(s8 speed)
{
    u16 v;

    if (speed < 0)
    {
        v = (u16)(-speed);
    }
    else
    {
        v = (u16)speed;
    }

    if (v > 100) v = 100;

    v = (v * PWM_STEPS + 50) / 100;
    if (v > PWM_STEPS) v = PWM_STEPS;

    return (u8)v;
}

/* id: 0=左前 1=左后 2=右前 3=右后，speed: -100 ~ +100 */
void motor_set(u8 id, s8 speed)
{
    u8 in1;
    u8 in2;
    u8 duty;
    u8 t;

    if (id > 3)
    {
        return;
    }

    in1 = phys_in1[map_phys[id]];
    in2 = phys_in2[map_phys[id]];

    if (motor_inv[id])
    {
        t = in1;
        in1 = in2;
        in2 = t;
    }

    if (speed > 100)  speed = 100;
    if (speed < -100) speed = -100;

    duty = calc_duty(speed);

    if (speed == 0)
    {
#if STOP_BRAKE
        /* 两个输入都为高：主动刹车，车不会滑行 */
        pwm_set(in1, PWM_STEPS);
        pwm_set(in2, PWM_STEPS);
#else
        /* 两个输入都为低：滑行停车 */
        pwm_set(in1, 0);
        pwm_set(in2, 0);
#endif
    }
    else if (speed > 0)
    {
        pwm_set(in2, 0);
        pwm_set(in1, duty);
    }
    else
    {
        pwm_set(in1, 0);
        pwm_set(in2, duty);
    }
}

void motor_stop_all(void)
{
    u8 i;

    for (i = 0; i < 4; i++)
    {
#if STOP_BRAKE
        pwm_set(phys_in1[i], PWM_STEPS);
        pwm_set(phys_in2[i], PWM_STEPS);
#else
        pwm_set(phys_in1[i], 0);
        pwm_set(phys_in2[i], 0);
#endif
    }
}


