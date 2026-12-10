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

static u16 last_tick;        /* 上次控制时刻 */
static u8  same_sign;        /* 上次偏差符号：0=零 1=正 2=负 */
static u16 same_sign_ms;     /* 同号已经持续了多少毫秒 */
static u16 lost_ms;          /* 丢线已经持续了多少毫秒 */
static u8  nz_cnt;           /* 连续读到非零偏差的拍数（防抖） */
static u8  turn_dir;         /* 最近一次转向方向：0=左 1=右 */

void track_init(void)
{
    /* P2.0~P2.3 锁存器写 1：准双向口当输入用（内部弱上拉）。
     * 读-改-写指令，只动低四位，不碰 P2.5 蜂鸣器。 */
    P2 |= 0x0F;

    last_tick    = timer_millis();
    same_sign    = 0;
    same_sign_ms = 0;
    lost_ms      = 0;
    nz_cnt       = 0;
    turn_dir     = 0;
}

/* P2 低四位就是四路探头 */
u8 track_raw(void)
{
    return (u8)(P2 & 0x0F);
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

/* 微调档：直道上的横向偏移，车头不动 */
static void track_nudge(s8 e)
{
    if (e <= -2)
    {
        car_diag_fl(TRACK_SPEED);
    }
    else if (e == -1)
    {
        car_diag_fl((u8)(TRACK_SPEED / 2));
    }
    else if (e == 1)
    {
        car_diag_fr((u8)(TRACK_SPEED / 2));
    }
    else if (e >= 2)
    {
        car_diag_fr(TRACK_SPEED);
    }
}

/* 弯道档：把 spin 和 forward 按时间片拼成弧线
 * gear 1 = 缓弯(1:3)  2 = 中弯(2:2)  3 = 急弯(3:1)  4 = 直角(纯转)
 */
static void track_turn(u8 left, u8 gear)
{
    static u8 phase;

    if (++phase >= TRACK_SLICE)
    {
        phase = 0;
    }

    if (phase < gear)
    {
        if (left)
        {
            car_spin_left(TRACK_SPIN_SPEED);
        }
        else
        {
            car_spin_right(TRACK_SPIN_SPEED);
        }
    }
    else
    {
        car_forward(TRACK_TURN_SPEED);
    }
}

/* 丢线：先盲走 -> 原地找线 -> 实在找不到就停 */
static void track_lost(void)
{
    if (lost_ms < 60000)
    {
        lost_ms += TRACK_PERIOD_MS;
    }

    /* 1) 先盲走一小段：可能只是过标记线的缝隙 */
    if (lost_ms <= TRACK_COAST_MS)
    {
        car_forward(TRACK_SPEED);
        return;
    }

#if TRACK_LOST_MS
    /* 2) 可选：找太久就停车（默认关掉） */
    if (lost_ms > TRACK_LOST_MS)
    {
        car_hard_stop();
        return;
    }
#endif

    /* 3) 先沿最近一次转向的方向找（闭环赛道通常单向绕行） */
    if (lost_ms <= TRACK_SEARCH_MS)
    {
        if (turn_dir)
        {
            car_spin_right(TRACK_SEARCH_SPEED);
        }
        else
        {
            car_spin_left(TRACK_SEARCH_SPEED);
        }
        return;
    }

    /* 4) 还没找到 -> 左右来回扫。
     * 千万别在这里停车：一旦停下，车看起来就像死机了，
     * 而且分不清是"丢线"还是"程序没跑"。一直动着才看得见状态。 */
    if (((lost_ms - TRACK_SEARCH_MS) / TRACK_SWEEP_MS) & 1)
    {
        car_spin_left(TRACK_SEARCH_SPEED);
    }
    else
    {
        car_spin_right(TRACK_SEARCH_SPEED);
    }
}

void track_update(void)
{
    u16 now;
    s8  e;
    u16 ae;
    u8  gear;
    u8  sgn;

    /* ---- 10ms 自节拍，和 car_update 对齐 ---- */
    now = timer_millis();
    if ((u16)(now - last_tick) < TRACK_PERIOD_MS)
    {
        return;
    }
    last_tick = now;

    e = track_error(track_raw());

    /* ---- 丢线 ---- */
    if (e == (s8)TRACK_NONE)
    {
        same_sign    = 0;
        same_sign_ms = 0;
        nz_cnt       = 0;
        track_lost();
        goto end;
    }
    lost_ms = 0;

    /* ---- 正中：直行 ---- */
    if (e == 0)
    {
        same_sign    = 0;
        same_sign_ms = 0;
        nz_cnt       = 0;
        car_forward(TRACK_SPEED);
        goto end;
    }

    /* ---- 同号计时：按"符号"累计，不按数值相等 ---- */
    sgn = (u8)((e > 0) ? 1 : 2);
    if (sgn == same_sign)
    {
        if (same_sign_ms < 60000)
        {
            same_sign_ms += TRACK_PERIOD_MS;
        }
    }
    else
    {
        same_sign    = sgn;
        same_sign_ms = 0;
    }

    if (nz_cnt < 9)
    {
        nz_cnt++;
    }

    ae = (u16)((e < 0) ? -e : e);

    /* ---- 弯道档：偏得厉害，或同号一直不归零 ---- */
    if (ae >= 3 || same_sign_ms >= TRACK_TURN_MS)
    {
        /* 档位只由偏差大小 + 长时间不归中决定，最多到 3（3 拍转 : 1 拍前进）。
         * 不自动升到 4（纯原地转）：缓弯上会一直转过头，而且原地转不前进，
         * 弯里就成了停着打转。纯 spin 只留给丢线找线（track_lost）。 */
        gear = 1;
        if (ae >= 4)
        {
            gear = 2;
        }
        if (same_sign_ms >= (u16)(4U * TRACK_TURN_MS))
        {
            gear = 3;                   /* 600ms 还没回中，说明弯比预估急 */
        }

        turn_dir = (u8)(e > 0);              /* 1 = 右 */
        track_turn((u8)(e < 0), gear);
    }
    /* ---- 微调档：连续 2 拍都有偏差才动，防单拍噪声 ---- */
    else if (nz_cnt >= 2)
    {
        track_nudge(e);
    }

end:
#if TRACK_MUTE_BUZZER
    /* car_forward/backward 会顺手播提示音，这里立即压掉 */
    buzzer_play(SONG_STOP);
#endif
}
/* ------------------------------------------------------------
 * 上电自检
 *
 * 目标：把"上电什么都不动"这种问题在 2 秒内定位到具体环节。
 *   1. 四颗 LED 闪 3 次   -> MCU 在跑、P0 和 LED 通路正常
 *   2. 四轮正转 300ms     -> 电机 / L9110S / 供电 正常
 *   3. 四轮反转 300ms     -> 方向线没接反的话应该能看出转动方向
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

    /* ---- 1. LED 闪 3 次 ----
     * 这里用阻塞延时，故意不调 track_led()，否则闪烁会被探头状态覆盖掉 */
    for (i = 0; i < 3; i++)
    {
        LED_1 = 1;
        LED_2 = 1;
        LED_3 = 1;
        LED_4 = 1;
        delay_ms(120);

        LED_1 = 0;
        LED_2 = 0;
        LED_3 = 0;
        LED_4 = 0;
        delay_ms(120);
    }

    /* ---- 2. 四轮正转 ----
     * ★ 这里车会真的动，第一次上电请把车垫起来 */
    car_forward(TRACK_TEST_SPEED);
    track_wait(300);
    car_hard_stop();
    track_wait(150);

    /* ---- 3. 四轮反转 ---- */
    car_backward(TRACK_TEST_SPEED);
    track_wait(300);
    car_hard_stop();
    track_wait(200);
}

#else

void track_selftest(void)
{
    /* 自检关掉时什么都不做 */
}

#endif