#include "demo.h"
#include "car.h"
#include "timer.h"
#include "config.h"
#include "sensor.h"

/* 等待 ms 毫秒，同时刷新 PWM；K5 按下返回 0。 */
static u8 demo_wait(u16 ms)
{
    u16 t;

    t = timer_millis();
    while ((u16)(timer_millis() - t) < ms)
    {
        car_update();

        if (sensor_edge() || sensor_obstacle())
        {
            car_hard_stop();
            return 0;
        }
    }
    return 1;
}

#define ACT_F    1
#define ACT_B    2
#define ACT_SR   3
#define ACT_SL   4
#define ACT_STL  5
#define ACT_STR  6
#define ACT_DFL  7
#define ACT_DFR  8
#define ACT_DBL  9
#define ACT_DBR  10

static u8 demo_do(u8 act, u16 ms)
{
    switch (act)
    {
        case ACT_F:   car_forward(DEMO_SPEED);          break;
        case ACT_B:   car_backward(DEMO_SPEED);         break;
        case ACT_SR:  car_spin_right(DEMO_TURN_SPEED);  break;
        case ACT_SL:  car_spin_left(DEMO_TURN_SPEED);   break;
        case ACT_STL: car_strafe_left(DEMO_SPEED);      break;
        case ACT_STR: car_strafe_right(DEMO_SPEED);     break;
        case ACT_DFL: car_diag_fl(DEMO_SPEED);          break;
        case ACT_DFR: car_diag_fr(DEMO_SPEED);          break;
        case ACT_DBL: car_diag_bl(DEMO_SPEED);          break;
        case ACT_DBR: car_diag_br(DEMO_SPEED);          break;
        default:      car_stop();                       break;
    }

    if (!demo_wait(ms))
    {
        return 0;
    }

    car_stop();
    return demo_wait(DEMO_STOP_MS);
}

/* 45 度星形 + 花式往返（定时近似）：
 *
 * 去程：前进 -> 原地右转 90 -> 原地左转 90（回头再转回）
 *       -> 前进 -> 左前斜行 -> 右前斜行（蟹行，横向抵消）
 *       -> 前进 -> 左平移 -> 右平移（抵消）
 *       -> 原地右转 180 -> 原地左转 180（远端掉头再转回）
 * 回程：把去程的位移动作倒序、反向做一遍，原路回原点。
 *
 * 净效果：沿当前 45 度方向出去，回到原点；中途有原地转、斜行、平移。
 * 8 个 45 度方向一圈，然后重复。K5 退出，或断电。
 */
void demo_run(void)
{
    u8 ray;

    car_hard_stop();

    if (!demo_wait(DEMO_START_DELAY_MS))
    {
        return;
    }

    while (1)
    {
        for (ray = 0; ray < DEMO_STAR_RAYS; ray++)
        {
            /* 转到当前 45 度方向 */
            car_spin_right(DEMO_TURN_SPEED);
            if (!demo_wait(DEMO_SPIN45_MS)) goto demo_exit;
            car_stop();
            if (!demo_wait(DEMO_STOP_MS)) goto demo_exit;

            /* 出发前原地 360 度转体，奇偶射线方向交替 */
            if (ray & 1)
            {
                car_spin_left(DEMO_TURN_SPEED);
            }
            else
            {
                car_spin_right(DEMO_TURN_SPEED);
            }
            if (!demo_wait(DEMO_SPIN360_MS)) goto demo_exit;
            car_stop();
            if (!demo_wait(DEMO_STOP_MS)) goto demo_exit;

            /* 去程 */
            if (!demo_do(ACT_F,   DEMO_LEG_MS))    goto demo_exit;

            /* 90 度回头再转回，方向按射线交替 */
            if (ray & 1)
            {
                if (!demo_do(ACT_SL, DEMO_SPIN90_MS)) goto demo_exit;
                if (!demo_do(ACT_SR, DEMO_SPIN90_MS)) goto demo_exit;
            }
            else
            {
                if (!demo_do(ACT_SR, DEMO_SPIN90_MS)) goto demo_exit;
                if (!demo_do(ACT_SL, DEMO_SPIN90_MS)) goto demo_exit;
            }

            if (!demo_do(ACT_F,   DEMO_LEG_MS))    goto demo_exit;
            if (!demo_do(ACT_DFL, DEMO_DIAG_MS))   goto demo_exit;
            if (!demo_do(ACT_DFR, DEMO_DIAG_MS))   goto demo_exit;
            if (!demo_do(ACT_F,   DEMO_LEG_MS))    goto demo_exit;

            /* 左右连续扫动 */
            if (!demo_do(ACT_STL, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_STR, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_STL, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_STR, DEMO_STRAFE_MS)) goto demo_exit;

            /* 远端小正方形：前进 -> 平移 -> 后退 -> 平移，回到同一点。
             * 奇偶射线换顺/逆时针，看起来更花。
             */
            if (ray & 1)
            {
                if (!demo_do(ACT_F,   DEMO_SQUARE_MS)) goto demo_exit;
                if (!demo_do(ACT_STL, DEMO_SQUARE_MS)) goto demo_exit;
                if (!demo_do(ACT_B,   DEMO_SQUARE_MS)) goto demo_exit;
                if (!demo_do(ACT_STR, DEMO_SQUARE_MS)) goto demo_exit;
            }
            else
            {
                if (!demo_do(ACT_F,   DEMO_SQUARE_MS)) goto demo_exit;
                if (!demo_do(ACT_STR, DEMO_SQUARE_MS)) goto demo_exit;
                if (!demo_do(ACT_B,   DEMO_SQUARE_MS)) goto demo_exit;
                if (!demo_do(ACT_STL, DEMO_SQUARE_MS)) goto demo_exit;
            }

            /* 远端 180 度掉头再转回，方向交替 */
            if (ray & 1)
            {
                if (!demo_do(ACT_SL, DEMO_SPIN180_MS)) goto demo_exit;
                if (!demo_do(ACT_SR, DEMO_SPIN180_MS)) goto demo_exit;
            }
            else
            {
                if (!demo_do(ACT_SR, DEMO_SPIN180_MS)) goto demo_exit;
                if (!demo_do(ACT_SL, DEMO_SPIN180_MS)) goto demo_exit;
            }

            /* 回程：位移动作倒序 + 反向 */
            if (!demo_do(ACT_B,   DEMO_LEG_MS))    goto demo_exit;
            if (!demo_do(ACT_STL, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_STR, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_STL, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_STR, DEMO_STRAFE_MS)) goto demo_exit;
            if (!demo_do(ACT_B,   DEMO_LEG_MS))    goto demo_exit;
            if (!demo_do(ACT_DBL, DEMO_DIAG_MS))   goto demo_exit;
            if (!demo_do(ACT_DBR, DEMO_DIAG_MS))   goto demo_exit;
            if (!demo_do(ACT_B,   DEMO_LEG_MS))    goto demo_exit;
        }
    }

demo_exit:
    car_hard_stop();
}
