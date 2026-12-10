#include "delay.h"
#include "timer.h"

/* 基于 Timer0 的毫秒延时（必须在 timer0_init() 之后调用）。
 * 电机测试 T1~T4 会用到；不要在上电初始化之前调用，否则会死等。
 */
void delay_ms(u16 ms)
{
    u16 start;

    start = timer_millis();

    while ((u16)(timer_millis() - start) < ms)
    {
        ;
    }
}
