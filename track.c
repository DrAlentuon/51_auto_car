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
static u16 lost_ms;          /* 丢线已经持续了多少毫秒 */
static u8  turn_dir;         /* 最近一次转向方向：0=左 1=右 */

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

/* 关掉 car_forward 顺手播的提示音 */
static void track_mute(void)
{
#if TRACK_MUTE_BUZZER
    buzzer_play(SONG_STOP);
#endif
}

/* 偏差 -> 转向量。turn > 0 = 右转，< 0 = 左转
 *   |e| = 1 -> TRACK_TURN_GAIN     （轻微）
 *   |e| = 2 -> 2 倍                （中等）
 *   |e| = 3 -> 3 倍                （明显）
 *   |e| = 4 -> 100                 （最外侧压线，硬弯）
 * 增益越大回线越快，也越容易左右画龙；先调这个，再调速度。
 */
static s8 track_turn_of(s8 e)
{
    s16 t;
    u16 ae;

    ae = (u16)((e < 0) ? -e : e);

    if (ae >= 4)
    {
        return (s8)((e > 0) ? TRACK_TURN_MAX : -TRACK_TURN_MAX);
    }

    t = (s16)e * TRACK_TURN_GAIN;
    if (t >  TRACK_TURN_MAX) t =  TRACK_TURN_MAX;
    if (t < -TRACK_TURN_MAX) t = -TRACK_TURN_MAX;

    return (s8)t;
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

    /* 3) 找线：一律"边走边转"，绝不原地转。
     *
     * ★ 麦轮的滚子是 45 度斜装的，原地打转时滚子必须横向滑，
     *   这是所有动作里阻力最大的一个——电机只会堵转原地抖。
     *   同样是这批电机，让它一边前进一边转，轮子是滚动的，
     *   摩擦力小一个量级，就能真的走起来。
     */
    if (lost_ms <= TRACK_SEARCH_MS)
    {
        /* 先沿最近一次转向的方向找（闭环赛道通常单向绕行） */
        if (turn_dir)
        {
            car_arc(TRACK_SEARCH_SPEED, TRACK_TURN_MAX);
        }
        else
        {
            car_arc(TRACK_SEARCH_SPEED, -TRACK_TURN_MAX);
        }
        return;
    }

    /* 4) 还没找到 -> 左右来回扫，始终带前进分量。
     * 千万别在这里停车：停下就分不清是"丢线找线"还是"程序没跑"。 */
    if (((lost_ms - TRACK_SEARCH_MS) / TRACK_SWEEP_MS) & 1)
    {
        car_arc(TRACK_SEARCH_SPEED, -TRACK_TURN_MAX);
    }
    else
    {
        car_arc(TRACK_SEARCH_SPEED, TRACK_TURN_MAX);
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

    /* ---- 丢线 ---- */
    if (e == (s8)TRACK_NONE)
    {
        track_lost();
        return;
    }
    lost_ms = 0;

    /* ---- 正中：直行 ---- */
    if (e == 0)
    {
        car_forward(TRACK_SPEED);
        track_mute();
        return;
    }

    /* ---- 偏了：四轮全程驱动，靠左右差速转回来 ----
     *
     * 不用 car_diag_*：那个原语只驱动两个轮子，另外两个 speed=0，
     * 而 STOP_BRAKE=1 会把它们主动短路刹车 —— 两个轮子被拖着横滑，
     * 结果就是"电机在震、车不动"。
     *
     * 也不用时间片交替 spin/forward：速度斜坡每 10ms 才变 4，
     * 追不上 10ms 一换的目标，稳态会被平均成"直行"或"两轮刹死"。
     */
    turn_dir = (u8)(e > 0);                     /* 1 = 右，丢线找线时沿用 */
    car_arc(TRACK_SPEED, track_turn_of(e));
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

    /* ---- 0. 四灯一起短闪 2 次 ----
     * 这个图案只在上电/复位时出现一次。
     * 如果你看到它一直在重复 -> 板子在反复复位（多半是电机启动把 5V 拉塌了）。
     * 如果灯是各自乱闪、没有节奏 -> 探头输入在飘（模块没供电 / 没接 / 排线没拔干净）。
     * 这两件事的处理方式完全不同，先分清。 */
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

    /* ---- 1. 逐轮测试：一次只转一个轮子 ----
     * 单轮启动电流比四轮同时启动小得多，不会把电源拉塌。
     * 而且能直接指出是"哪个轮子 / 哪一路线"不转。
     * 顺序：0=左前 1=左后 2=右前 3=右后 */
    for (i = 0; i < 4; i++)
    {
        car_test_motor(i, (s8)TRACK_TEST_SPEED, 250);
        track_led();
    }

    /* ---- 2. 四轮同时正转 / 反转 ----
     * 这一步才真正考验电源和机械：如果逐轮都能转、这里转不动，
     * 那就是供电扛不住 4 个电机同时启动（或者地面阻力太大）。 */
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