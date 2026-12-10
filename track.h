#ifndef __TRACK_H__
#define __TRACK_H__

#include "common.h"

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
#define TRACK_SPEED       50     /* 巡航速度 V（40~60） */

#define TRACK_TURN_SPEED  30     /* 弯道里"前进拍"的速度 ≈ V*0.6 */
#define TRACK_SPIN_SPEED  35     /* 弯道里"转向拍"的速度 ≈ V*0.7 */
#define TRACK_SEARCH_SPEED 20    /* 丢线后找线的转速 */

#define TRACK_TURN_MS     150    /* 同号偏差持续多久判为弯道 */
#define TRACK_COAST_MS    40     /* 丢线后先直行盲走的时长 */
#define TRACK_LOST_MS     1500   /* 找这么久还没线就停车 */
#define TRACK_SLICE       4      /* 时间片数：4 拍为一轮 */

#define W_FAR             3      /* 最外侧探头权重（左/右） */
#define W_NEAR            1      /* 靠近中线探头权重（前左/前右） */

#define TRACK_MUTE_BUZZER 1      /* 1 = 循迹时静音，不播提示音 */

#define ON_LINE(x)        ((u8)((x) == LINE_LEVEL))

void track_init(void);
void track_update(void);         /* 每 10ms 调用一次（内部自节拍，多调无害） */
u8   track_raw(void);            /* 调试：P2 低四位原始值 */

#endif
