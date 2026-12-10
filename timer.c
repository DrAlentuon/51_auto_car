#include "timer.h"
#include "pwm.h"
#include "matrix.h"
#include "config.h"

static volatile u16 g_ms;

void timer0_init(void)
{
    TMOD = (TMOD & 0xF0) | 0x01;          /* Timer0 方式1，16位 */

    TH0 = (u8)(T0_RELOAD >> 8);
    TL0 = (u8)(T0_RELOAD & 0xFF);

    ET0 = 1;
    TR0 = 1;
}

/* Timer0 中断：1ms 一次，驱动软件 PWM、点阵扫一行、毫秒计数 */
void timer0_isr(void) interrupt 1
{
    TH0 = (u8)(T0_RELOAD >> 8);
    TL0 = (u8)(T0_RELOAD & 0xFF);

    pwm_tick();
    matrix_scan();
    g_ms++;
}

u16 timer_millis(void)
{
    u16 v;

    ET0 = 0;
    v = g_ms;
    ET0 = 1;

    return v;
}
