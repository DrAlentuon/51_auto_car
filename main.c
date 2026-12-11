/* ============================================================
 *  普中-7 麦轮智能小车 —— 蓝牙遥控 + 循迹双模式
 *
 *  两种工作模式：
 *    基础模式（上电默认）：蓝牙/串口遥控，F/B/L/R/Q/E/S 等原语式指令
 *    循迹模式：蓝牙发单个 "T" 进入，四路红外自动循迹，并播放兰花草
 *
 *  模式切换：
 *    发 "T"（不带数字）      -> 进入循迹模式
 *    发 F / B / L / R / Q / E / S -> 执行该动作并回到基础模式
 *
 *  注意 T1~T4 仍然是单电机测试，和"进循迹"不冲突：
 *    带数字 = 电机测试；不带数字 = 进循迹。
 *
 *  MUSIC_ONLY = 1 时只放音乐，不初始化遥控（上游的调试模式，保留）。
 * ============================================================ */

#include "common.h"
#include "config.h"
#include "pwm.h"
#include "motor.h"
#include "timer.h"
#include "uart.h"
#include "bt.h"
#include "car.h"
#include "key.h"
#include "demo.h"
#include "sensor.h"
#include "matrix.h"
#include "buzzer.h"
#include "delay.h"
#include "track.h"
#include <intrins.h>

#if MUSIC_ONLY
/* 没有 Timer0 时用软件延时，约 10ms */
static void delay10ms(void)
{
    u16 i;

    for (i = 0; i < 1500; i++)
    {
        _nop_();
    }
}
#endif

/* 工作模式 */
#define MODE_BASIC   0      /* 蓝牙遥控 */
#define MODE_TRACK   1      /* 四路红外循迹 */

static u8 g_mode;

void main(void)
{
#if MUSIC_ONLY
    /* 只听音乐：关掉 Timer0（点阵扫描/软件PWM）和串口，
     * 只留 Timer2 发声，方波才不会被显示中断切碎。
     */
    u16 t;

    pwm_init();
    motor_init();
    buzzer_init();

    EA = 1;

    while (1)
    {
        buzzer_play(SONG_FWD);
        for (t = 0; t < 2000; t++)      /* 20 秒 */
        {
            buzzer_tick();
            delay10ms();
        }
        buzzer_play(SONG_STOP);
        for (t = 0; t < 150; t++)       /* 停 1.5 秒 */
        {
            delay10ms();
        }
    }
#else
    u8 req;

    pwm_init();
    motor_init();

    timer0_init();
    uart_init();
    car_init();
    key_init();
    sensor_init();
    bt_init();
    matrix_init();          /* 点阵屏初始化 */
    buzzer_init();          /* 蜂鸣器（J7 -> P2.5） */

    EA = 1;

    uart_puts("\r\n[car] ready\r\n");
    uart_puts("[car] T=track  F/B/L/R/Q/E/S=manual  T1-T4=motor test  ?=help\r\n");

#if BUZZER_TEST
    buzzer_boottest();      /* 上电先放一段，确认旋律 */
#endif

#if DEMO_MODE
    demo_run();
#else
    g_mode = MODE_BASIC;

    while (1)
    {
        key_poll();         /* 只有 K6：按一下进入自动演示 */
        bt_poll();          /* 蓝牙/串口命令 */

        /* ---- 模式切换请求 ---- */
        req = bt_mode_take();

        if (req == BT_MODE_TRACK)
        {
            if (g_mode != MODE_TRACK)
            {
                track_init();       /* 清掉上一次的丢线计时等状态 */
                g_mode = MODE_TRACK;
                uart_puts("MODE TRACK\r\n");
            }
        }
        else if (req == BT_MODE_BASIC)
        {
            if (g_mode == MODE_TRACK)
            {
                g_mode = MODE_BASIC;
                uart_puts("MODE BASIC\r\n");
            }
        }

        sensor_check();     /* 桌边/障碍物触发时立即停车（两种模式都生效） */

        if (g_mode == MODE_TRACK)
        {
            track_led();    /* P0.0~P0.3：灯亮 = 白色 = 不在线上 */
            track_update(); /* 循迹：读 P2.0~P2.3，算出该走什么动作 */
        }

        car_update();       /* 点阵扫描 + 速率斜坡 + 软件 PWM，10ms 一拍 */
    }
#endif
#endif
}
