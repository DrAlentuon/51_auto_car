#ifndef __CONFIG_H__
#define __CONFIG_H__

#include "common.h"

/* ============================================================
 * 1. 系统时钟
 * 普中-7 的 51 核心板默认 11.0592MHz，和你之前的串口实验代码一致，
 * HC-05 出厂默认 9600 可以直接用，不需要改模块。
 * 如果你的板子晶振丝印是 12.000MHz，按第 2 节的 12MHz 方案修改。
 * ============================================================ */
#define FOSC 11059200UL

/* Timer0 1ms 重装值：11.0592MHz 时 = 65536 - 11059200/12000 = 64615 */
#define T0_RELOAD (65536UL - (FOSC / 12000UL))

/* ============================================================
 * 2. 串口 / 蓝牙
 * 默认：11.0592MHz + 9600，TH1=0xFD，SMOD=0，误差 0。
 * HC-05/HC-06 出厂默认就是 9600，直接配对即可。
 *
 * 如果板子实际是 12MHz（晶振丝印 12.000），12MHz 无法整除 9600，
 * 改成下面这套 4800 方案，并把 HC-05 用 AT 命令改成 4800：
 *   #define FOSC      12000000UL
 *   #define UART_BAUD 4800
 *   #define UART_SMOD 1
 *   #define UART_TH1  0xF3
 * ============================================================ */
#define UART_BAUD 9600
#define UART_SMOD 0
#define UART_TH1  0xFD

#define BT_RX_BUF_SIZE     32   /* 必须是 2 的幂 */
#define BT_CMD_TIMEOUT_MS  30   /* 单字符命令等待补数字的时间 */

/* ============================================================
 * 3. 软件 PWM
 * Timer0 每 1ms 进一次中断，PWM_STEPS=20 -> 50Hz，占空比 0~20 级
 * ============================================================ */
#define PWM_STEPS       20
/* 每 10ms 速度变化量。上电反复复位时先减小这个值。 */
#define CAR_RAMP_STEP   8

/* 上电后逐个放行电机：每 CAR_STAGGER_MS 才让下一个轮子开始转。
 * 4 个减速电机同时启动峰值可达 3~4A，供电不足会把 MCU 拉到复位。 */
#define CAR_STAGGER_MS  120

/* 停车方式：1=两个输入同时拉高，主动刹车；0=两个输入低，滑行 */
#define STOP_BRAKE      1

/* ============================================================
 * 4. 电机通道映射
 * L9110S_FOUR 控制排针（板边丝印）：
 *     A1 A2 B1 B2 C1 C2 D1 D2  +  -
 * 接普中-7：
 *     P1.0 P1.1 P1.2 P1.3 P1.4 P1.5 P1.6 P1.7
 * 每个电机两个输入，PWM 只加在其中一个，另一个保持低电平。
 * ============================================================ */
#define MOTOR_A_IN1 0
#define MOTOR_A_IN2 1
#define MOTOR_B_IN1 2
#define MOTOR_B_IN2 3
#define MOTOR_C_IN1 4
#define MOTOR_C_IN2 5
#define MOTOR_D_IN1 6
#define MOTOR_D_IN2 7

/* ★ 按实测修正过的真实对应（原值 A=左前 是错的，左右前后全错位）
 *
 * 依据：上电逐个驱动 motor_set(0..3)，实际转动顺序是
 *       右后 -> 左后 -> 右前 -> 左前
 * 无 INV 时 motor_set(id) 直接对应 A/B/C/D 通道，所以：
 *       A 通道 = 右后      B 通道 = 左后
 *       C 通道 = 右前      D 通道 = 左前
 * 逻辑轮位 id： 0=左前  1=左后  2=右前  3=右后
 * 重新接过线就按"哪个位置在转"重排这四个数。
 */
#define M_LF 3   /* 左前 = D 通道 */
#define M_LR 1   /* 左后 = B 通道 */
#define M_RF 2   /* 右前 = C 通道 */
#define M_RR 0   /* 右后 = A 通道 */

/* 单个电机方向取反：0 正常，1 取反。
 * 用 T1~T4 测试时，如果某个轮子和预期方向相反，把对应位改成 1。
 */
#define INV_LF 0
#define INV_LR 0
#define INV_RF 0
#define INV_RR 0

/* ============================================================
 * 5. 默认参数
 * ============================================================ */
#define DEFAULT_SPEED 100
#define MAX_SPEED     100

/* 板载按键控制时的速度（充电宝 5V 供电建议 40~50） */
#define KEY_SPEED     100

/* 短按/长按分界：小于该值算短按（锁定），大于算长按（松手停） */
#define KEY_LONG_MS   500

/* 传感器有效电平：模块 LED 亮时通常输出低，默认 1=低有效。
 * 实际相反就改成 0。
 */
#define EDGE_ACTIVE_LOW 1
#define OBST_ACTIVE_LOW 1

/* ============================================================
 * 6. 45 度星形 + 花式往返（定时近似，没有编码器/陀螺仪）
 * 以出发点为原点：转 45 度 -> 前进/原地转/平移 -> 原路返回，
 * 8 个方向一圈，然后重复；K5 可退出，或断电。
 * DEMO_MODE = 1：上电 3 秒后自动开始。
 * DEMO_MODE = 0：串口/按键模式；K6 进入演示。
 * ============================================================ */
#define DEMO_MODE          0      /* 0 = 蓝牙遥控为主；K6 仍可进演示 */
#define DEMO_START_DELAY_MS 3000
#define DEMO_SPEED         100
#define DEMO_TURN_SPEED    80
#define DEMO_STAR_RAYS     8
#define DEMO_SPIN45_MS     400    /* 转 45 度的时间 */
#define DEMO_SPIN360_MS    2200   /* 出发前原地 360 度转体 */
#define DEMO_LEG_MS        600    /* 每段前进/后退时间 */
#define DEMO_SPIN90_MS     550    /* 原地转 90 度 */
#define DEMO_SPIN180_MS    1100   /* 原地转 180 度（远端掉头再转回） */
#define DEMO_DIAG_MS       500    /* 斜向蟹行时间 */
#define DEMO_STRAFE_MS     350    /* 平移时间 */
#define DEMO_SQUARE_MS     400    /* 远端小正方形每一边 */
#define DEMO_STOP_MS       150

/* ============================================================
 * 7. 16x16 点阵屏（普中-7 板载：4 片 74HC595 级联 + P0/P2 行选）
 *
 * 接线（写死在 matrix.c，改线要改那边）：
 *     P0.0~P0.7、P2.7~P2.0 -> 点阵 P1~P16（16 行，经两条排线）
 *     P3.4 -> SE （595 串行数据 SER）
 *     P3.5 -> RC （595 锁存 RCLK）
 *     P3.6 -> SC （595 移位 SRCLK）
 *
 * 显示：前进先 D 再 ↑，后退先 R 再 ↓，原地左转先 L 再 ←，
 *       原地右转先 R 再 →，麦轮平移/斜行显示螃蟹，停止显示 P。
 * ============================================================ */

/* 先显示字母的时间（ms），之后换成箭头/螃蟹 */
#define MATRIX_LETTER_MS   300

/* 蜂鸣器上电自检：1 = 每次上电把 P2.5 / P2.3 各响三声（找引脚用），找到后改 0 */
#define BUZZER_TEST        0

/* 1 = 只听音乐测试（去掉小车动作） */
#define MUSIC_ONLY         0

/* 上电显示自检图的时间（ms），0 = 上电直接显示 P */
#define MATRIX_SPLASH_MS   1200

/* ★ 按这块板的实际接法：
 *   A/B 两片管 16 行、C/D 两片管 16 列（板上已连到点阵的列），
 *   16 根排线把 P0/P2 接到点阵的 16 行，
 *   所以 595 送"列"、P0/P2 送"行"。
 */
/* ★ 现在的接法：16 行改接到 74HC595(A)/(B) 的 QA/QB 输出，
 *   列仍由板上的 C/D 驱动 —— 行、列全部走 4 片 595，P0/P2 不参与。
 */
#define MATRIX_ALL_595        1   /* 1 = 行列全走 595（当前接法）；0 = 用下面的老模式 */
#define MATRIX_595_IS_ROW     0   /* 只在 MATRIX_ALL_595=0 时有用 */
#define MATRIX_CHAIN_BITS     32  /* 一条链 4 片 595 = 32 位 */
#define MATRIX_CHAIN_COL_FIRST 1  /* 列数据先送（C/D 在链尾）；显示不对改 0 */

/* 极性：整屏全亮或全黑时，把这两个各翻一次 */
#define MATRIX_ROW_ACTIVE_LOW  0  /* P0/P2 输出高 = 这一行选中（普中板行数据是 0x80 高有效） */
#define MATRIX_COL_ACTIVE_LOW  1  /* C/D 输出低 = 列点亮（共阴屏） */

/* 方向：上电看自检图，左上角应该是实心块、右下角一个点 */
#define MATRIX_VFLIP           0  /* 1 = 上下翻转 */
#define MATRIX_HFLIP           0  /* 1 = 左右镜像 */

#endif
