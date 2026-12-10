#include "track.h"
#include "car.h"
#include "timer.h"
#include "buzzer.h"
#include "delay.h"

/* 四路全白（没有任何探头压线） */
#define TRACK_NONE   0x7F

/* ---- 输入：四路探头 ---------------------------------------- */
sbit TRACE_1 = P2^0;        /* 右   */
sbit TRACE_2 = P2^1;        /* 前右 */
sbit TRACE_3 = P2^2;        /* 前左 */
sbit TRACE_4 = P2^3;        /* 左   */

/* ---- 输出：P0.0~P0.3 的四颗指示灯 -------------------------- */
sbit LED_1   = P0^0;        /* 对应右   */
sbit LED_2   = P0^1;        /* 对应前右 */
sbit LED_3   = P0^2;        /* 对应前左 */
sbit LED_4   = P0^3;        /* 对应左   */

static u16 last_tick;       /* 上次控制时刻 */
static u16 lost_ms;         /* 丢线已经持续了多少毫秒 */
static u8  turn_dir;        /* 最近一次转向方向：0=左 1=右 */

void track_init(void)
{
    /* P2.0~P2.3 锁存器写 1：准双向口当输入用（内部弱上拉）。
     * 读-改-写指令，只动低四位，不碰 P2.5 蜂鸣器。 */
    P2 |= 0x0F;

    last_tick = timer_millis();
    lost_ms   = 0;
    turn_dir  = 0;
}

/* P2 低四位就是四路探头 */
u8 track_raw(void)
{
    return (u8)(P2 & 0x0F);
}

/* 加权偏差：-4 ~ +4；四路全白返回 TRACK_NONE
 *   error < 0 -> 线在左侧，车要往左修
 *   error > 0 -> 线在右侧
 */
static s8 track_error(u8 raw)
{
    u8 l2 = ON_LINE((raw >> 3) & 1);     /* P2.3 左   */
    u8 l1 = ON_LINE((raw >> 2) & 1);     /* P2.2 前左 */
    u8 r1 = ON_LINE((raw >> 1) & 1);     /* P2.1 前右 */
    u8 r2 = ON_LINE((raw >> 0) & 1);     /* P2.0 右   */

    if (!(l2 | l1 | r1 | r2))
    {
        return (s8)TRACK_NONE;
    }

    return (s8)((s8)(-(s8)W_FAR)  * (s8)l2
              + (s8)(-(s8)W_NEAR) * (s8)l1
              + (s8)W_NEAR        * (s8)r1
              + (s8)W_FAR         * (s8)r2);
}

/* P0.0~P0.3 实时镜像四路探头状态
 *
 * 用 sbit 逐位赋值 -> 编译成 MOV C,P2.x / MOV P0.x,C 两条位操作指令，
 * 不会整字节读改写 P0，也不碰 P0.4~P0.7。
 *
 * P0 内部无上拉，做输出是开漏，LED 必须灌电流接法（引脚低 = 亮），
 * 所以原样转发时：灯亮 = 探头输出低 = 白色 = 不在黑线上。
 */
void track_led(void)
{
#if TRACK_LED_SHOW
#if TRACK_LED_INVERT
    LED_1 = !TRACE_1;
    LED_2 = !TRACE_2;
    LED_3 = !TRACE_3;
    LED_4 = !TRACE_4;
#else
    LED_1 = TRACE_1;
    LED_2 = TRACE_2;
    LED_3 = TRACE_3;
    LED_4 = TRACE_4;
#endif
#endif
}

/* 关掉 car_forward 顺手播的提示音 */
static void track_mute(void)
{
#if TRACK_MUTE_BUZZER
    buzzer_play(SONG_STOP);
#endif
}

/* ------------------------------------------------------------
 * 偏差 -> 动作
 *
 * 全部使用 demo.c 里已经实测跑通的麦轮原语，按偏差大小分三级：
 *
 *   |e| = 1   斜行   car_diag_fl / car_diag_fr      车头不变，斜着挪
 *   |e| = 2   平移   car_strafe_left / strafe_right 车头不变，横着挪
 *   |e| >= 3  原地转 car_spin_left / car_spin_right 左右轮反向
 *
 * 原地转（麦轮左右轮反向）在 demo 里就是用 car_spin_right(80) 转过
 * 360 度的，是这台车已验证可用的动作，这里原样照用。
 * ---------------------------------------------------------- */
static void track_apply(s8 e)
{
    u16 ae;

    ae = (u16)((e < 0) ? -e : e);

    if (ae >= 3)
    {
        turn_dir = (u8)(e > 0);                  /* 1 = 右 */

        if (e < 0)
        {
            car_spin_left(TRACK_SPIN_SPEED);
        }
        else
        {
            car_spin_right(TRACK_SPIN_SPEED);
        }
    }
    else if (ae == 2)
    {
        if (e < 0)
        {
            car_strafe_left(TRACK_SPEED);
        }
        else
        {
            car_strafe_right(TRACK_SPEED);
        }
    }
    else if (ae == 1)
    {
        if (e < 0)
        {
            car_diag_fl(TRACK_SPEED);
        }
        else
        {
            car_diag_fr(TRACK_SPEED);
        }
    }
    else
    {
        car_forward(TRACK_SPEED);
    }

    track_mute();
}

/* 丢线：先盲走一段 -> 原地找线 -> 左右来回扫 */
static void track_lost(void)
{
    if (lost_ms < 60000)
    {
        lost_ms += TRACK_PERIOD_MS;
    }

    /* 1) 可能只是过标记线的缝隙，先往前冲一小段 */
    if (lost_ms <= TRACK_COAST_MS)
    {
        car_forward(TRACK_SPEED);
        track_mute();
        return;
    }

#if TRACK_LOST_MS
    if (lost_ms > TRACK_LOST_MS)
    {
        car_hard_stop();
        return;
    }
#endif

    /* 2) 先沿最近一次转向的方向原地找（闭环赛道通常单向绕行） */
    if (lost_ms <= TRACK_SEARCH_MS)
    {
        if (turn_dir)
        {
            car_spin_right(TRACK_SPIN_SPEED);
        }
        else
        {
            car_spin_left(TRACK_SPIN_SPEED);
        }
        return;
    }

    /* 3) 还没找到 -> 左右来回扫。
     * 不停车：停下就分不清是"丢线找线"还是"程序没跑"。 */
    if (((lost_ms - TRACK_SEARCH_MS) / TRACK_SWEEP_MS) & 1)
    {
        car_spin_left(TRACK_SPIN_SPEED);
    }
    else
    {
        car_spin_right(TRACK_SPIN_SPEED);
    }
}

void track_update(void)
{
    u16 now;
    s8  e;

    /* ---- 10ms 自节拍，和 car_update 对齐 ---- */
    now = timer_millis();
    if ((u16)(now - last_tick) < TRACK_PERIOD_MS)
    {
        return;
    }
    last_tick = now;

    e = track_error(track_raw());

    if (e == (s8)TRACK_NONE)
    {
        track_lost();
        return;
    }

    lost_ms = 0;
    track_apply(e);
}

/* ------------------------------------------------------------
 * 上电自检
 *
 *   0. 四灯同步短闪 2 次   -> 这个图案只在上电/复位时出现一次，
 *                             如果一直重复说明板子在反复复位
 *   1. 逐轮转一下          -> 单轮电流小，不会把电源拉塌，
 *                             还能指出是哪个轮子/哪一路线不转
 *   2. 四轮同时正反转      -> 这一步才考验供电和机械
 * ---------------------------------------------------------- */
#if TRACK_SELFTEST

/* 边等边刷新：必须持续调 car_update()，否则速度斜坡不走、电机一直停 */
static void track_wait(u16 ms)
{
    u16 t0;

    t0 = timer_millis();
    while ((u16)(timer_millis() - t0) < ms)
    {
        track_led();
        car_update();
    }
}

void track_selftest(void)
{
    u8 i;

    for (i = 0; i < 2; i++)
    {
        LED_1 = 1;
        LED_2 = 1;
        LED_3 = 1;
        LED_4 = 1;
        delay_ms(80);

        LED_1 = 0;
        LED_2 = 0;
        LED_3 = 0;
        LED_4 = 0;
        delay_ms(80);
    }

    /* 逐轮：一次只转一个轮子（0=左前 1=左后 2=右前 3=右后） */
    for (i = 0; i < 4; i++)
    {
        car_test_motor(i, (s8)TRACK_TEST_SPEED, 250);
        track_led();
    }

    /* 四轮同时正转 / 反转 */
    car_hard_stop();
    car_forward(TRACK_TEST_SPEED);
    track_wait(500);
    car_backward(TRACK_TEST_SPEED);
    track_wait(400);
    car_hard_stop();
    track_wait(150);
}

#else

void track_selftest(void)
{
    /* 自检关掉时什么都不做 */
}

#endif
