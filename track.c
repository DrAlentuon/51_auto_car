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
 *   error < 0 -> 线在左侧，车要往左转
 *   error > 0 -> 线在右侧，车要往右转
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
 * 赛道是闭环的，靠平移追不了弯道，所以只用两个动作：
 *
 *   正中     -> 前进       car_forward
 *   线在左边 -> 原地左转   car_turn_left   （左轮反转、右轮正转）
 *   线在右边 -> 原地右转   car_turn_right  （右轮反转、左轮正转）
 *
 * 转多少由"转多久"决定，不由速度决定：偏差一归零就立刻回到前进，
 * 所以不需要给不同大小的偏差配不同速度。
 *
 * 用的是 car_turn_left / car_turn_right，不是老名字的
 * car_spin_left / car_spin_right —— 后者的轮速模式是反的
 * （左正右反，实际转出来是右转），之前循迹跑飞就是被这个名字带偏的。
 * ---------------------------------------------------------- */
static void track_apply(s8 e)
{
    s16 turn;

    if (e == 0)
    {
        car_forward(TRACK_SPEED);
        track_mute();
        return;
    }

    /* 比例转向：偏差多大就转多大，不再非黑即白。
     *   e = -1..-4 -> turn 为负 -> 左转（左轮慢、右轮快）
     *   e = +1..+4 -> turn 为正 -> 右转（左轮快、右轮慢）
     * |turn| 超过 TRACK_SPEED 时内侧轮自动反转，等于原地转，
     * 所以小角度修正和急弯用的是同一个公式。 */
    turn = (s16)e * (s16)TRACK_TURN_GAIN;

    if (turn >  127) turn =  127;
    if (turn < -127) turn = -127;

    turn_dir = (u8)(e > 0);                      /* 找线时沿用 */

    car_drive(TRACK_SPEED, (s8)turn);
    track_mute();
}

/* ------------------------------------------------------------
 * 丢线处理：S1 前进 -> S2 倒车 -> S3 单向找线 -> S4 左右扫
 *
 *   S1 前进  40ms   可能只是过标记线/十字时的那道缝隙
 *   S2 倒车  300ms  大多是冲过了弯道，线在车后面
 *   S3 找线  300ms  原地转，沿最后一次纠偏的方向
 *   S4 左右扫        每 500ms 换一次方向，一直转下去
 *
 * TRACK_LOST_MS = 0 时不设超时，永远找下去（停下就分不清是丢线还是死机）。
 * ---------------------------------------------------------- */
static void track_lost(void)
{
    u16 t1;
    u16 t2;
    u16 t3;

    if (lost_ms < 60000)
    {
        lost_ms += TRACK_PERIOD_MS;
    }

    t1 = TRACK_COAST_MS;                      /* S1 结束时刻 */
    t2 = (u16)(t1 + TRACK_BACK_MS);           /* S2 结束时刻 */
    t3 = (u16)(t2 + TRACK_SEARCH_MS);         /* S3 结束时刻 */

#if TRACK_LOST_MS
    if (lost_ms > TRACK_LOST_MS)
    {
        car_hard_stop();
        return;
    }
#endif

    /* ---- S1：前进 ---- */
    if (lost_ms <= t1)
    {
        car_forward(TRACK_SPEED);
        track_mute();
        return;
    }

    /* ---- S2：倒车 ---- */
    if (lost_ms <= t2)
    {
        car_backward(TRACK_SPEED);
        track_mute();
        return;
    }

    /* ---- S3：沿最后一次纠偏的方向原地找 ---- */
    if (lost_ms <= t3)
    {
        if (turn_dir)
        {
            car_turn_right(TRACK_SPIN_SPEED);
        }
        else
        {
            car_turn_left(TRACK_SPIN_SPEED);
        }
        return;
    }

    /* ---- S4：左右来回扫 ---- */
    if (((lost_ms - t3) / TRACK_SWEEP_MS) & 1)
    {
        car_turn_left(TRACK_SPIN_SPEED);
    }
    else
    {
        car_turn_right(TRACK_SPIN_SPEED);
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
