#ifndef __TRACK_H__
#define __TRACK_H__

#include "common.h"
#include "config.h"

/* 点阵屏如果被配置成"用 P0/P2 送行/列"，就会把 P2 的传感器输入和
 * P0 的 LED 显示一起踩掉。当前接法（行列全走 595）必须保持
 * MATRIX_ALL_595 = 1，否则这里直接编译报错，免得跑起来读数全是乱的。 */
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
 * 转发到 LED 后表现为"灯亮 = 白 = 不在线上，灯灭 = 压在线上"。
 * 所以 ON_LINE(x) 里 LINE_LEVEL = 1。
 *
 * 控制律见 循迹映射设计.md：
 *   直道横偏 -> 平移/斜行微调（车头不转）
 *   弯道     -> 时间片弧线转向（spin + forward 按比例混）
 * ============================================================ */

#define LINE_LEVEL        1      /* 压黑线时读回的电平 */

#define TRACK_PERIOD_MS   10     /* 控制周期，和 car_update 同拍 */
#define TRACK_SPEED       100    /* 巡航速度 V —— 直接拉满。减速电机 + L9110S 压降 + USB 供电掉压，任何留白都会被吃掉 */

#define TRACK_TURN_GAIN   12     /* 偏差 -> 差速转向量：|e|=1 时 turn=12 */
#define TRACK_TURN_MAX    70     /* 转向量上限。必须 < TRACK_SPEED，否则内侧轮变 0 就被刹车刹死 */
#define TRACK_SPIN_SPEED  45     /* 已不再使用（原地转对麦轮最费力） */
#define TRACK_SEARCH_SPEED 100   /* 丢线后找线的速度，同样拉满 */

#define TRACK_COAST_MS    40     /* 丢线后先直行盲走的时长 */
#define TRACK_SEARCH_MS   300    /* 之后单向找线多久，再改成左右扫 */
#ifndef TRACK_LOST_MS
#define TRACK_LOST_MS     0      /* 0 = 永不放弃，一直找线（默认）
                                  * >0 = 找这么多毫秒还没线就停车
                                  * 调试阶段保持 0：车一直在动，一眼就能看出 MCU
                                  * 是活的，而不是悄悄停下像死机。 */
#endif
#define TRACK_SWEEP_MS    500    /* 来回扫线时每个方向转多久 */

#define W_FAR             3      /* 最外侧探头权重（左/右） */
#define W_NEAR            1      /* 靠近中线探头权重（前左/前右） */

#define TRACK_MUTE_BUZZER 1      /* 1 = 循迹时静音，不播提示音 */

#define TRACK_LED_SHOW    1      /* 1 = P0.0~P0.3 实时镜像四路状态 */
#define TRACK_LED_INVERT  0      /* 0 = 原样转发（灯亮 = 白色 = 不在线上） */
/* 上电自检：4 颗 LED 闪 3 次 -> 四轮正转 -> 四轮反转 -> 停。
 * 一上电就能确认 MCU / LED / 电机 / L9110S / 供电 到底是哪一环断了。
 * ★ 自检时车会真的动（约 0.6 秒），第一次上电请把车垫起来或拿离地面。
 * 调通以后嫌慢就把 TRACK_SELFTEST 改成 0。 */
#define TRACK_SELFTEST    1
#define TRACK_TEST_SPEED  100    /* 自检时电机转速，拉满 */

#define ON_LINE(x)        ((u8)((x) == LINE_LEVEL))

void track_init(void);
void track_update(void);         /* 每 10ms 调用一次（内部自节拍，多调无害） */
u8   track_raw(void);            /* 调试：P2 低四位原始值 */

/* 把 P2.0~P2.3 的状态原样镜像到 P0.0~P0.3 的指示灯。
 * 放在主循环里每圈都调，响应最快；不参与控制，纯显示。 */
void track_led(void);
/* 上电自检（TRACK_SELFTEST = 1 时由 main 调用） */
void track_selftest(void);

#endif
