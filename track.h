#ifndef __TRACK_H__
#define __TRACK_H__

#include "common.h"
#include "config.h"

/* P0.0~P0.3 用于 LED 显示、P2.0~P2.3 用于循迹输入，
 * 要求点阵屏行列全走 595（MATRIX_ALL_595 = 1），否则这些脚会被点阵占用。 */
#if !MATRIX_ALL_595
#error "P0.0~P0.3 用于 LED 显示、P2.0~P2.3 用于循迹输入，要求 config.h 里 MATRIX_ALL_595 = 1"
#endif

/* ============================================================
 * 四路红外循迹
 *
 *   探头    引脚    位
 *   右      P2.0    bit0
 *   前右    P2.1    bit1
 *   前左    P2.2    bit2
 *   左      P2.3    bit3
 *
 * 极性（已确认）：白色/反光 -> 输出低；压在黑线上 -> 输出高。
 * 转发到 LED 后是"灯亮 = 白 = 不在线上，灯灭 = 压在线上"。
 *
 * 动作全部沿用本工程 demo.c 里已经实测跑通的麦轮原语：
 *   car_forward / car_spin_left / car_spin_right
 *   car_strafe_left / car_strafe_right / car_diag_fl / car_diag_fr
 * 速度也用 demo 里验证过的 100 / 80，不再自己算占空比。
 * ============================================================ */

#define LINE_LEVEL        1      /* 压黑线时读回的电平 */

#define TRACK_PERIOD_MS   10     /* 控制周期，和 car_update 同拍 */

/* 和 demo.c 保持一致：DEMO_SPEED = 100, DEMO_TURN_SPEED = 80 */
#define TRACK_SPEED       100    /* 前进 / 斜行 / 平移 */
#define TRACK_SPIN_SPEED  80     /* 丢线找线用的纯原地转 */

/* 比例增益：转向量 turn = error * TRACK_TURN_GAIN
 *   error 只有 -4..+4 九档，gain=30 时 turn = ±30 / ±60 / ±90 / ±120
 *   配合 TRACK_SPEED = 100，左右轮速度是：
 *     |e|=1 -> 100 / 70     平缓弧线（小角度修）
 *     |e|=2 -> 100 / 40
 *     |e|=3 -> 100 / 10
 *     |e|=4 -> 100 / -20    内侧轮反转，接近原地转
 *   ★ 这是唯一要调的旋钮：还扭就调小（20），急弯切不进去就调大（40）。
 *     不要再单独去改速度。 */
#define TRACK_TURN_GAIN   30

#define TRACK_COAST_MS    40     /* S1 前进：先直行盲走，赌只是过标记线的缝隙 */
#define TRACK_BACK_MS     300    /* S2 倒车：多半是冲过弯道，线在车后 */
#define TRACK_SEARCH_MS   300    /* S3 单向原地找线（沿最后一次纠偏方向） */
#define TRACK_SWEEP_MS    500    /* S4 左右来回扫，每个方向扫多久 */
#ifndef TRACK_LOST_MS
#define TRACK_LOST_MS     0      /* 0 = 永不放弃，一直找线（默认）
                                  * >0 = 找这么多毫秒还没线就停车 */
#endif

#define W_FAR             3      /* 最外侧探头权重（左/右） */
#define W_NEAR            1      /* 靠近中线探头权重（前左/前右） */

#define TRACK_MUTE_BUZZER 0      /* 0 = 循迹时放兰花草（上游 car.c 所有动作都播 SONG_FWD） */
#define TRACK_LED_SHOW    1      /* 1 = P0.0~P0.3 实时镜像四路状态 */
#define TRACK_LED_INVERT  0      /* 0 = 原样转发（灯亮 = 白色 = 不在线上） */

/* 上电自检：逐轮转一下 + 四轮同时正反转。调通以后想省掉就改成 0。 */
#define TRACK_SELFTEST    0      /* 0 = 上电自检关掉，直接开始跑 */
#define TRACK_TEST_SPEED  100

#define ON_LINE(x)        ((u8)((x) == LINE_LEVEL))

void track_init(void);
void track_update(void);         /* 每 10ms 调用一次（内部自节拍，多调无害） */
u8   track_raw(void);            /* 调试：P2 低四位原始值 */

/* P2.0~P2.3 原样镜像到 P0.0~P0.3 的指示灯，主循环里每圈调用 */
void track_led(void);

/* 上电自检（TRACK_SELFTEST = 1 时由 main 调用） */
void track_selftest(void);

#endif
