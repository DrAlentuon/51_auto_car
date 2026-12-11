#include "car.h"
#include "motor.h"
#include "timer.h"
#include "delay.h"
#include "matrix.h"
#include "buzzer.h"
#include "config.h"

/* 目标速度和当前速度，单位 -100 ~ +100
 * 下标：0=左前 1=左后 2=右前 3=右后
 */
static s8 target_speed[4];
static s8 current_speed[4];

static u16 last_tick;

/* 上电后逐个放行电机，避免 4 个减速电机同时启动把电源拉塌 */
static u8  wheel_gate;
static u16 gate_ms;

void car_init(void)
{
    u8 i;

    for (i = 0; i < 4; i++)
    {
        target_speed[i] = 0;
        current_speed[i] = 0;
    }

    motor_stop_all();
    last_tick = timer_millis();
}

/* 设定四个轮子的目标速度：左前、右前、左后、右后 */
static void car_set_wheels(s8 fl, s8 fr, s8 rl, s8 rr)
{
    target_speed[0] = fl;
    target_speed[1] = rl;
    target_speed[2] = fr;
    target_speed[3] = rr;
}

static s8 clamp_speed(u8 speed)
{
    if (speed > MAX_SPEED)
    {
        speed = MAX_SPEED;
    }
    return (s8)speed;
}

void car_forward(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(s, s, s, s);
    matrix_set_motion(MOV_FWD);
    buzzer_play(SONG_FWD);
}

void car_backward(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(-s, -s, -s, -s);
    matrix_set_motion(MOV_BWD);
    buzzer_play(SONG_REV);
}

/* 原地左转：左侧前进，右侧后退 */
void car_spin_left(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(s, -s, s, -s);
    matrix_set_motion(MOV_SPIN_L);
    buzzer_play(SONG_STOP);
}

/* 原地右转：左侧后退，右侧前进 */
void car_spin_right(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(-s, s, -s, s);
    matrix_set_motion(MOV_SPIN_R);
    buzzer_play(SONG_STOP);
}

/* 麦轮平移：向左 */
void car_strafe_left(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(-s, s, s, -s);
    matrix_set_motion(MOV_STRAFE_L);
    buzzer_play(SONG_STOP);
}

/* 麦轮平移：向右 */
void car_strafe_right(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(s, -s, -s, s);
    matrix_set_motion(MOV_STRAFE_R);
    buzzer_play(SONG_STOP);
}

/* 麦轮斜向蟹行：车头不转，整体斜着走
 * FL = 0, FR = s, RL = s, RR = 0  -> 左前方
 * FR = s, FL = 0, RL = 0, RR = s  -> 右前方
 * 后退方向同理取反。
 */
void car_diag_fl(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(0, s, s, 0);
    matrix_set_motion(MOV_STRAFE);
    buzzer_play(SONG_STOP);
}

void car_diag_fr(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(s, 0, 0, s);
    matrix_set_motion(MOV_STRAFE);
    buzzer_play(SONG_STOP);
}

void car_diag_bl(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(-s, 0, 0, -s);
    matrix_set_motion(MOV_STRAFE);
    buzzer_play(SONG_STOP);
}

void car_diag_br(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(0, -s, -s, 0);
    matrix_set_motion(MOV_STRAFE);
    buzzer_play(SONG_STOP);
}

void car_stop(void)
{
    car_set_wheels(0, 0, 0, 0);
    matrix_set_motion(MOV_STOP);
    buzzer_play(SONG_STOP);
}

void car_hard_stop(void)
{
    u8 i;

    for (i = 0; i < 4; i++)
    {
        target_speed[i] = 0;
        current_speed[i] = 0;
    }
    motor_stop_all();
    matrix_set_motion(MOV_STOP);
    buzzer_play(SONG_STOP);
}

/* 主循环里每 10ms 调用一次，做速度斜坡和 PWM 输出 */
void car_update(void)
{
    u8 i;
    u16 now;
    s8 t;
    s8 c;

    matrix_tick();          /* 字母显示到时间了就换成箭头/螃蟹 */

    now = timer_millis();
    if ((u16)(now - last_tick) < 10)
    {
        return;
    }
    last_tick = now;

    buzzer_tick();          /* 蜂鸣器：跟着 10ms 节拍推进一步 */

    /* ---- 逐个放行电机 ----
     * 刚上电时先只让 1 个轮子转，每 CAR_STAGGER_MS 再放行下一个。
     * 4 个同时启动的峰值电流是单个的 4 倍，供电不足时会把 MCU 拉到复位。 */
    if (wheel_gate < 4)
    {
        gate_ms += 10;
        if (gate_ms >= CAR_STAGGER_MS)
        {
            gate_ms = 0;
            wheel_gate++;
        }
    }

    for (i = 0; i < 4; i++)
    {
        if (i >= wheel_gate)
        {
            /* 还没放行的轮子保持刹车（不耗电），但目标速度不动，
             * 放行后会直接朝原目标爬升 */
            current_speed[i] = 0;
            motor_set(i, 0);
            continue;
        }

        t = target_speed[i];
        c = current_speed[i];

        if (c < t)
        {
            c += CAR_RAMP_STEP;
            if (c > t) c = t;
        }
        else if (c > t)
        {
            c -= CAR_RAMP_STEP;
            if (c < t) c = t;
        }

        current_speed[i] = c;
        motor_set(i, c);
    }
}

/* 单个电机测试：T1~T4 命令使用，阻塞执行 */
void car_test_motor(u8 id, s8 speed, u16 ms)
{
    car_hard_stop();
    delay_ms(300);

    motor_set(id, speed);
    delay_ms(ms);

    motor_set(id, 0);
    delay_ms(200);
}
/* 原地左转：左两轮反转，右两轮正转（车体逆时针）
 * car_set_wheels(fl, fr, rl, rr) */
void car_turn_left(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(-s, s, -s, s);
    matrix_set_motion(MOV_SPIN_L);
    buzzer_play(SONG_STOP);
}

/* 原地右转：右两轮反转，左两轮正转（车体顺时针） */
void car_turn_right(u8 speed)
{
    s8 s = clamp_speed(speed);
    car_set_wheels(s, -s, s, -s);
    matrix_set_motion(MOV_SPIN_R);
    buzzer_play(SONG_STOP);
}
/* 前进 + 差速转向
 *
 *   l = speed + turn   左侧两轮
 *   r = speed - turn   右侧两轮
 *
 * turn 就是左右轮的转速差：差得越多转得越急。
 * |turn| > speed 时内侧轮自然变成反转，不需要额外判断，
 * 所以小角度修正和原地转是同一个公式。
 */
void car_drive(u8 speed, s8 turn)
{
    s8  s;
    s16 l;
    s16 r;

    s = clamp_speed(speed);

    l = (s16)s + (s16)turn;
    r = (s16)s - (s16)turn;

    if (l >  100) l =  100;
    if (l < -100) l = -100;
    if (r >  100) r =  100;
    if (r < -100) r = -100;

    car_set_wheels((s8)l, (s8)r, (s8)l, (s8)r);
    matrix_set_motion(MOV_FWD);
    buzzer_play(SONG_STOP);
}