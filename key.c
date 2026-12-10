#include "key.h"
#include "demo.h"
#include "timer.h"
#include "uart.h"
#include "config.h"

/* 现在只保留 K6（P3.7）：按一下，等 3 秒进入花式自动演示。
 * K1~K5 不再使用，P3.2~P3.6 空出来。
 * 演示中由防摔/避障传感器负责停车；K6 不退出。
 */
#define KEY_K6 0x80

static u8  prev_pressed;
static u8  last_raw;
static u8  stable_cnt;
static u16 last_ms;

void key_init(void)
{
    P3 |= KEY_K6;

    prev_pressed = 0;
    last_raw = 0;
    stable_cnt = 0;
    last_ms = timer_millis();
}

u8 key_poll(void)
{
    u16 now;
    u8 raw;

    now = timer_millis();
    if ((u16)(now - last_ms) < 10)
    {
        return 0;
    }
    last_ms = now;

    raw = (u8)((P3 & KEY_K6) ? 0 : 1);   /* 低电平按下 */

    if (raw == last_raw)
    {
        if (stable_cnt < 3) stable_cnt++;
    }
    else
    {
        stable_cnt = 0;
        last_raw = raw;
    }

    if (stable_cnt < 2)
    {
        return 0;
    }

    if (raw && !prev_pressed)
    {
        prev_pressed = 1;
        demo_run();          /* 阻塞：3 秒后开始花式演示，传感器触发则退出 */
        uart_clear_rx();     /* 丢弃演示期间收到的串口数据 */
        return 0;
    }

    if (!raw)
    {
        prev_pressed = 0;
    }

    return 0;
}
