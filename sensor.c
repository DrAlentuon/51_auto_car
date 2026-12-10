#include "sensor.h"
#include "car.h"
#include "config.h"

/* P0、P2、P3.4~P3.6 都被矩阵屏占用，只剩 P3.2/P3.3：
 *   四路 OUT1 + OUT4 并到 P3.2（开漏，任一触发拉低）
 *   单路 OUT -> P3.3
 * P3.7 = K6，P3.0/P3.1 = 蓝牙。
 *
 * 模块通常是“检测到反射/黑线时 LED 亮、输出低”，
 * 如果实际相反，把 config.h 里 EDGE_ACTIVE_LOW / OBST_ACTIVE_LOW 改成 0。
 */
sbit EDGE = P3^2;
sbit OBST = P3^3;

void sensor_init(void)
{
    P3 |= 0x0C;          /* 只把 P3.2/P3.3 设为输入，不碰 P3.4~P3.6 */
}

u8 sensor_edge(void)
{
#if EDGE_ACTIVE_LOW
    return (u8)(EDGE == 0);
#else
    return (u8)(EDGE != 0);
#endif
}

u8 sensor_obstacle(void)
{
#if OBST_ACTIVE_LOW
    return (u8)(OBST == 0);
#else
    return (u8)(OBST != 0);
#endif
}

void sensor_check(void)
{
    if (sensor_edge() || sensor_obstacle())
    {
        car_hard_stop();
    }
}
