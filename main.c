/* ============================================================
 *  四路红外循迹小车 —— 上电等 START_DELAY_MS 后自动开始跑
 *
 *  只启用了循迹必需的模块：
 *      pwm / motor / timer0 / car / track
 *  其它全部不初始化、不参与：
 *      蓝牙串口、按键、点阵屏、蜂鸣器、演示程序、P3.2/P3.3 防摔传感器
 *
 *  P0.0~P0.3 的四颗指示灯保留：实时镜像 P2.0~P2.3 的探头状态，
 *  灯亮 = 白色 = 不在黑线上，灯灭 = 压在黑线上。
 *
 *  ★ 没有停止手段：要停就拔电（或用下载器复位）。
 *    - P3.2/P3.3 的防摔逻辑没启用：那两个脚现在大概率悬空，
 *      悬空会随机触发 car_hard_stop，反而把正常行驶打断。
 *    - 唯一的自动停止是"丢线找 1.5 秒还找不到" -> car_hard_stop()，
 *      防止车冲出去乱跑。不想要它就把 track.h 里的 TRACK_LOST_MS 调大。
 *
 *  接线见 循迹映射设计.md 第 0 节：
 *      P2.0 右 / P2.1 前右 / P2.2 前左 / P2.3 左
 *  极性：压黑线 = 读回 1（LED 亮 = 白色）
 *
 *  硬件：普中-7 / AT89C52，11.0592MHz
 * ============================================================ */

#include "common.h"
#include "config.h"
#include "pwm.h"
#include "motor.h"
#include "timer.h"
#include "car.h"
#include "track.h"

/* 上电后等多久开始动（留时间把车放到赛道上、松手） */
#define START_DELAY_MS   1000

void main(void)
{
    u16 t0;

    pwm_init();
    motor_init();
    timer0_init();          /* 必须：car_update / track_update 的节拍靠它的毫秒计数 */

    car_init();             /* 四轮目标速度清零，电机刹车停住 */
    track_init();

    EA = 1;                 /* timer0 中断开始跑 */

#if TRACK_SELFTEST
    /* 上电自检：4 灯闪 3 次 + 四轮正反转各 300ms。
     * 一上电就知道 MCU / LED / 电机 各环节通不通。
     * ★ 车会真的动一下，第一次上电请垫起来。 */
    track_selftest();
#endif

    /* 先等一会儿再动：留时间把车放到赛道上、松手。
     * 不是死等——四颗 LED 已经在实时显示探头状态，
     * 可以边等边确认是不是压在线上了。
     * 时长由上面的 START_DELAY_MS 决定（当前 1000ms）。 */
    t0 = timer_millis();
    while ((u16)(timer_millis() - t0) < START_DELAY_MS)
    {
        track_led();
    }

    while (1)
    {
        track_led();        /* P0.0~P0.3：灯亮 = 白色 = 不在线上 */
        track_update();     /* 循迹：读 P2.0~P2.3，算出该走什么动作 */
        car_update();       /* 速率斜坡 + 软件 PWM 输出，10ms 一拍 */
    }
}
